#pragma once

typedef struct {
	bool lastState		: 1;
	bool currentState	: 1;
	bool isPressed		: 1;
	bool isReleased		: 1;
	bool usedAsModifier : 1; // A rotary gesture was performed while this button was held: swallow its normal short/long action
	unsigned long lastPressedTimestamp;
	unsigned long lastReleasedTimestamp;
	unsigned long firstPressedTimestamp;
} t_button;

extern uint8_t gShutdownButton;
extern bool gButtonInitComplete;

constexpr uint8_t BUTTON_NONE = 0xFFu;

// "Hold a button, turn the rotary encoder" gestures. Button_GetHeldModifier() returns the index of a
// button that is physically down right now AND has a rotary action configured, or BUTTON_NONE.
uint8_t Button_GetHeldModifier(void);
uint8_t Button_GetRotaryAction(uint8_t buttonIndex, bool clockwise);
uint8_t Button_GetRotaryActionDefault(uint8_t buttonIndex, bool clockwise);
void Button_MarkModifierUsed(uint8_t buttonIndex);

void Button_Init(void);
// WiFi standby: the scan timer keeps the chip out of light sleep, so it has to go for that time
void Button_EnterStandby(void);
void Button_LeaveStandby(void);
// Bitmask of all buttons that are pressed right now (bit = button number), not debounced. Only good for
// comparing: buttons that don't exist read as pressed, and those connected to the port-expander have the
// state of the last Port_RefreshInputs() / Port_Cyclic().
uint8_t Button_GetPressedMask(void);
void Button_Cyclic(void);
