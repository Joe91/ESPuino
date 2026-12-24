#pragma once

void RotaryEncoder_Init(void);
void RotaryEncoder_Cyclic(void);
// The pulse counter keeps the chip out of light sleep while it is enabled
void RotaryEncoder_Exit(void);
