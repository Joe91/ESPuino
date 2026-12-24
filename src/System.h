#pragma once
#include <Preferences.h>

// Hours in WiFi standby after which the box goes to deep-sleep, to save the battery (0 = never)
constexpr uint16_t STANDBY_MAX_HOURS_DEFAULT = 24u;

extern Preferences gPrefsRfid;
extern Preferences gPrefsSettings;

void System_Init_Rfid_Prefs(void);
void System_Init(void);
void System_Cyclic(void);
// Tells the loop supervisor that the loop task is alive. System_Cyclic() does that on every pass of
// loop(); an operation that legitimately keeps the loop task busy for minutes (e.g. a MediaHub
// download) has to call it as well, or the supervisor restarts the box after two minutes.
void System_LoopHeartbeat(void);
void System_UpdateActivityTimer(void);
void System_RequestSleep(void);
// For everything that sends the box to sleep on its own (inactivity, sleep timer, end of track/playlist):
// WiFi standby if the user prefers that and it is available, deep-sleep otherwise.
void System_RequestAutomaticSleep(void);
void System_Restart(void);
// True once a restart or sleep/shutdown has been requested but not yet acted
// on (System_Cyclic() only runs the actual restart/sleep from loop() - a
// long-running blocking operation elsewhere, e.g. a MediaHub download, must
// poll this itself and bail out early so the request doesn't just sit there
// until that operation finishes on its own).
bool System_IsRestartOrSleepPending(void);
bool System_SetSleepTimer(uint8_t minutes);
void System_DisableSleepTimer();
bool System_IsSleepTimerEnabled(void);
uint32_t System_GetSleepTimerTimeStamp(void);
bool System_IsSleepPending(void);
uint8_t System_GetSleepTimer(void);
uint8_t System_GetSleepTimerRemainingMinutes(void);
// Night mode: dims the LEDs and is the hook further "it's bedtime" behaviour hangs off. Set by the
// long-press command, by every sleep trigger (timer, modification cards, MQTT) and by the
// single-random-track play mode.
void System_SetNightmode(bool enabled);
bool System_GetNightmode(void);
void System_ToggleNightmode(void);
void System_SetLockControls(bool value);
void System_ToggleLockControls(void);
bool System_AreControlsLocked(void);
void System_IndicateError(void);
void System_IndicateOk(void);
bool System_IsWebControlAllowed(void);
bool System_SetOperationMode(uint8_t opMode);
uint8_t System_GetOperationMode(void);
uint8_t System_GetOperationModeFromNvs(void);
void System_esp_print_tasks(void);
void System_ShowWakeUpReason();
void System_PauseTasksDuringUpload(bool pause);
