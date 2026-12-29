#pragma once

// WiFi standby: everything except WiFi, webserver and MQTT is switched off and the CPU sleeps between the
// beacons of the access point (automatic light sleep). Unlike in deep-sleep the box stays reachable and is
// woken up via network (web interface, REST-API, websocket, MQTT) or by a button. In the Bluetooth modes,
// Bluetooth is switched off meanwhile, as the ESP32 can't use light sleep with it. Only available with WiFi
// connected. A temporary loss of the connection doesn't matter, it is re-established in standby as well.

void Standby_Init(void);
// To be called at the start of each pass of loop(). Returns true while in standby: loop() has nothing else to do then.
bool Standby_Cyclic(void);

bool Standby_IsAvailable(void);
// True as soon as the first module is being switched off and until all of them are running again
bool Standby_IsActive(void);
// Requested, but not entered yet
bool Standby_IsPending(void);

// The following can be called from any task:

// Enters the standby soon (a running transfer is completed first), or deep-sleep if the standby isn't available
void Standby_Request(void);
// Wakes up the box and waits until it is ready. Returns true right away if it isn't in standby, and false if it
// didn't get ready in time. Not from the loop() task, which does the work.
bool Standby_WakeUp(const char *source);
// Same without waiting. The source only appears in the log, to find out what keeps the box awake.
void Standby_RequestWakeUp(const char *source);

// Switches everything on again, loop() task only. For the regular way out use Standby_RequestWakeUp().
void Standby_Leave(void);
