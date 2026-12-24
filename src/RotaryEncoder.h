#pragma once

void RotaryEncoder_Init(void);
void RotaryEncoder_Cyclic(void);
// WiFi standby: the pulse counter keeps the chip out of light sleep while it is enabled
void RotaryEncoder_EnterStandby(void);
void RotaryEncoder_LeaveStandby(void);
