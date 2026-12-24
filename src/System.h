#pragma once
#include <Preferences.h>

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
// Switches the box off: WiFi standby if the user prefers that and it is available, deep-sleep otherwise.
void System_RequestSleep(void);
// Always deep-sleep. Only to protect the battery, or if the standby isn't available.
void System_RequestDeepSleep(void);
// "WiFi standby instead of deep-sleep" is enabled
bool System_IsStandbyPreferred(void);
void System_Restart(void);
// True once a restart or sleep/shutdown has been requested but not yet acted
// on (System_Cyclic() only runs the actual restart/sleep from loop() - a
// long-running blocking operation elsewhere, e.g. a MediaHub download, must
// poll this itself and bail out early so the request doesn't just sit there
// until that operation finishes on its own).
bool System_IsRestartOrSleepPending(void);
// Starts the minute-based sleep timer, also if it is already running (starts over). 0 switches it off.
void System_SetSleepTimer(uint8_t minutes);
// keepNightmode: another sleep mode takes over, so the night mode has to stay as it is
void System_DisableSleepTimer(bool keepNightmode = false);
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
