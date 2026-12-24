#include <Arduino.h>
#include "settings.h"

#include "Standby.h"

#include "AudioPlayer.h"
#include "Battery.h"
#include "Button.h"
#include "Ftp.h"
#include "Led.h"
#include "Log.h"
#include "Mqtt.h"
#include "Port.h"
#include "Queues.h"
#include "Rfid.h"
#include "RotaryEncoder.h"
#include "SdCard.h"
#include "System.h"
#include "Web.h"
#include "Wlan.h"

#include <atomic>
#include <driver/gpio.h>
#include <esp_pm.h>
#include <esp_sleep.h>
#include <esp_task_wdt.h>

#if defined(CONFIG_PM_ENABLE) && defined(CONFIG_FREERTOS_USE_TICKLESS_IDLE)
	#define STANDBY_LIGHT_SLEEP // otherwise the standby just switches off the peripherals
#endif

#if (WAKEUP_BUTTON >= 0 && WAKEUP_BUTTON <= MAX_GPIO)
	#define STANDBY_WAKEUP_PIN
	#if defined(PORT_EXPANDER_ENABLE) && (PE_INTERRUPT_PIN == WAKEUP_BUTTON)
		// The pin only tells that some input of the port-expander has changed, which can also be a released button
		#define STANDBY_WAKEUP_PIN_IS_EXPANDER
	#endif
#endif

enum class StandbyState : uint8_t {
	Awake,
	Entering,
	Standby,
	Leaving
};

enum class StandbyWakeup : uint8_t {
	None,
	Network,
	Button
};

static constexpr uint32_t standbyEntryDelayMs = 300; // lets the answer to the request go out first
static constexpr uint32_t standbyIntervalMs = 1000; // for WiFi reconnect, battery and the loop supervisor
static constexpr uint32_t standbyButtonHeldIntervalMs = 100;
static constexpr uint32_t standbyWakeupTimeoutMs = 10000; // usually well below 1 s, but the SD card may need a few attempts

static std::atomic<StandbyState> Standby_State {StandbyState::Awake};
static std::atomic<bool> Standby_Requested {false};
static std::atomic<uint32_t> Standby_RequestTimestamp {0u};
static std::atomic<StandbyWakeup> Standby_WakeupReason {StandbyWakeup::None};
static SemaphoreHandle_t Standby_Signal = NULL; // ends the sleep of the loop() task
static uint32_t Standby_StartTimestamp = 0;
static uint32_t Standby_MaxDurationMs = 0; // 0 = unlimited
static uint8_t Standby_PressedButtons = 0;

// The wake-up button if it isn't connected to the port-expander; the others are bits 0-5
static constexpr uint8_t standbyWakeupPinMask = 1u << 7;

void Standby_Init(void) {
	Standby_Signal = xSemaphoreCreateBinary();
}

bool Standby_IsAvailable(void) {
	return Standby_Signal != NULL && System_GetOperationMode() == OPMODE_NORMAL && Wlan_IsConnected();
}

bool Standby_IsActive(void) {
	return Standby_State != StandbyState::Awake;
}

bool Standby_IsPending(void) {
	return Standby_Requested && !Standby_IsActive();
}

void Standby_Request(void) {
	if (!Standby_Requested) {
		Standby_RequestTimestamp = millis();
		Standby_Requested = true;
	}
}

static void Standby_Signalize(StandbyWakeup reason) {
	StandbyWakeup expected = StandbyWakeup::None;
	Standby_WakeupReason.compare_exchange_strong(expected, reason);
	xSemaphoreGive(Standby_Signal);
}

void Standby_RequestWakeUp(const char *source) {
	if (Standby_IsActive()) {
		if (Standby_WakeupReason == StandbyWakeup::None) {
			Log_Printf(LOGLEVEL_INFO, standbyWakeup, source);
		}
		Standby_Signalize(StandbyWakeup::Network);
	}
}

bool Standby_WakeUp(const char *source) {
	const uint32_t start = millis();
	while (Standby_IsActive()) {
		if (millis() - start >= standbyWakeupTimeoutMs) {
			return false;
		}
		// repeated, as a request that comes in while the box is just waking up has no effect
		Standby_RequestWakeUp(source);
		esp_task_wdt_reset(); // the task of the webserver is watchdog-subscribed
		vTaskDelay(pdMS_TO_TICKS(10));
	}
	return true;
}

#ifdef STANDBY_WAKEUP_PIN
static void IRAM_ATTR Standby_ButtonIsr(void) {
	gpio_intr_disable((gpio_num_t) WAKEUP_BUTTON); // level triggered; enabled again by Standby_ArmWakeupPin()
	BaseType_t taskWoken = pdFALSE;
	xSemaphoreGiveFromISR(Standby_Signal, &taskWoken);
	if (taskWoken) {
		portYIELD_FROM_ISR();
	}
}

// Returns false as long as the pin is low (button held): it can't be used then and has to be polled
static bool Standby_ArmWakeupPin(void) {
	if (digitalRead(WAKEUP_BUTTON) == LOW) {
		gpio_wakeup_disable((gpio_num_t) WAKEUP_BUTTON); // would end every light sleep at once
		return false;
	}
	gpio_wakeup_enable((gpio_num_t) WAKEUP_BUTTON, GPIO_INTR_LOW_LEVEL);
	gpio_intr_enable((gpio_num_t) WAKEUP_BUTTON);
	return true;
}
#endif

static uint8_t Standby_ReadButtons(void) {
#ifdef STANDBY_WAKEUP_PIN_IS_EXPANDER
	if (digitalRead(WAKEUP_BUTTON) == LOW) {
		Port_RefreshInputs();
	}
	return Button_GetPressedMask();
#elif defined(STANDBY_WAKEUP_PIN)
	return Button_GetPressedMask() | ((digitalRead(WAKEUP_BUTTON) == LOW) ? standbyWakeupPinMask : 0);
#else
	return Button_GetPressedMask();
#endif
}

static void Standby_SetLightSleep(bool enable) {
#ifdef STANDBY_LIGHT_SLEEP
	esp_pm_config_t config = {};
	// The maximum stays the same: 240 MHz and 80/160 MHz need different PLL frequencies on the ESP32, and
	// changing that disables the PLL the radio is running from (the WiFi connection drops).
	config.max_freq_mhz = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ;
	config.min_freq_mhz = enable ? 40 : CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ;
	config.light_sleep_enable = enable;
	const esp_err_t err = esp_pm_configure(&config);
	if (err != ESP_OK) {
		Log_Printf(LOGLEVEL_ERROR, "esp_pm_configure() failed: %s", esp_err_to_name(err));
	}
#endif
}

static void Standby_Enter(void) {
	Standby_WakeupReason = StandbyWakeup::None;
	xSemaphoreTake(Standby_Signal, 0);
	Standby_State = StandbyState::Entering;
	Log_Println(standbyEnter, LOGLEVEL_NOTICE);

	System_DisableSleepTimer();
	AudioPlayer_EnterStandby();
	Ftp_Exit();
	Led_EnterStandby();
	Rfid_EnterStandby();
	SdCard_Exit();
	Button_EnterStandby();
	RotaryEncoder_EnterStandby();
#ifdef BUTTONS_LED
	Port_Write(BUTTONS_LED, LOW, false);
#endif
	// The supply of the peripherals (POWER) stays on. Switching it on again makes the supply voltage break down
	// for a moment, as the capacitors behind it are empty. While booting that does no harm, but with WiFi running
	// the brownout detector powers down the radio and resets the ESP32 (measured with ESPuino Complete, a pulse
	// of 45 us is enough).
	Wlan_SetPowerSave(true);
#ifdef MQTT_ENABLE
	publishMqtt(topicSleep, "STANDBY", false);
#endif

	// Buttons that are still held from requesting the standby must not end it
	Standby_PressedButtons = Standby_ReadButtons();
#ifdef STANDBY_WAKEUP_PIN
	detachInterrupt(digitalPinToInterrupt(WAKEUP_BUTTON));
	attachInterrupt(digitalPinToInterrupt(WAKEUP_BUTTON), Standby_ButtonIsr, ONLOW);
	esp_sleep_enable_gpio_wakeup();
#endif

	Standby_MaxDurationMs = gPrefsSettings.getUShort("standbyMaxH", STANDBY_MAX_HOURS_DEFAULT) * 3600000u;
	Standby_StartTimestamp = millis();
	Standby_State = StandbyState::Standby;
	Serial.flush();
	Standby_SetLightSleep(true);
}

void Standby_Leave(void) {
	if (!Standby_IsActive()) {
		return;
	}
	const uint32_t start = millis();
	Standby_State = StandbyState::Leaving;
	Standby_SetLightSleep(false);
	Log_Printf(LOGLEVEL_NOTICE, standbyLeave, (unsigned) ((start - Standby_StartTimestamp) / 1000u));

#ifdef STANDBY_WAKEUP_PIN
	detachInterrupt(digitalPinToInterrupt(WAKEUP_BUTTON));
	esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
#endif

	// same order as in setup()
	Button_LeaveStandby();
	RotaryEncoder_LeaveStandby();
	AudioPlayer_LeaveStandby();
#ifdef BUTTONS_LED
	Port_Write(BUTTONS_LED, HIGH, false);
#endif
	Led_LeaveStandby();
	SdCard_Init();
	Rfid_LeaveStandby(Standby_WakeupReason == StandbyWakeup::Network);

	System_UpdateActivityTimer();
	Standby_Requested = false;
	Standby_State = StandbyState::Awake;
	Log_Printf(LOGLEVEL_DEBUG, "Standby left within %u ms", (unsigned) (millis() - start));
#ifdef MQTT_ENABLE
	publishMqtt(topicSleep, "ON", false);
	publishMqtt(topicLoudness, static_cast<uint32_t>(AudioPlayer_GetCurrentVolume()), false);
#endif
	Web_SendWebsocketData(0, WebsocketCodeType::Volume);
}

// Sleeps until there is something to do. Returns true if the box has to wake up.
static bool Standby_Sleep(void) {
	uint32_t timeoutMs = standbyIntervalMs;
#ifdef STANDBY_WAKEUP_PIN
	if (!Standby_ArmWakeupPin()) {
		timeoutMs = standbyButtonHeldIntervalMs;
	}
#endif
	xSemaphoreTake(Standby_Signal, pdMS_TO_TICKS(timeoutMs));

	const uint8_t pressedButtons = Standby_ReadButtons();
	if (pressedButtons & ~Standby_PressedButtons) {
		Log_Printf(LOGLEVEL_INFO, standbyWakeup, "button");
		Standby_Signalize(StandbyWakeup::Button);
	}
	Standby_PressedButtons = pressedButtons;

	// A request may have been accepted right before the standby began
	if (AudioPlayer_IsPlaylistRequested() || uxQueueMessagesWaiting(gRfidCardQueue) > 0) {
		Standby_Signalize(StandbyWakeup::Network);
	}
	return Standby_WakeupReason != StandbyWakeup::None;
}

bool Standby_Cyclic(void) {
	if (!Standby_IsActive()) {
		if (!Standby_Requested || System_IsRestartOrSleepPending() || Web_IsTransferActive() || (millis() - Standby_RequestTimestamp < standbyEntryDelayMs)) {
			return false;
		}
		if (!Standby_IsAvailable()) {
			Log_Println(standbyNotAvailable, LOGLEVEL_NOTICE);
			Standby_Requested = false;
			System_RequestSleep();
			return false;
		}
		Standby_Enter();
	}

	Wlan_Cyclic();
	Web_Cyclic();
	Battery_Cyclic();
	if (Standby_MaxDurationMs > 0 && (millis() - Standby_StartTimestamp) >= Standby_MaxDurationMs) {
		Log_Println(standbyExpired, LOGLEVEL_NOTICE);
		System_RequestSleep();
	}
	System_Cyclic(); // heartbeat, restart and deep-sleep

	if (Standby_Sleep()) {
		Standby_Leave();
	}
	return Standby_IsActive();
}
