#ifndef GRAPHICS_H
#define GRAPHICS_H

#include <stdint.h>
#include <stdbool.h>
#include "arm_math.h"

#define TARGET_FPS     30U

// Shared flag set by Timer1B_ISR when it is time to draw a frame
extern volatile bool g_drawFrameFlag;

// Initializes Timer 1B for screen updates using the configured system clock
void InitScreenTimer(uint32_t ui32SysClock);

// Interrupt Service Routine for Timer 1B
void Timer1B_ISR(void);

// Renders 32 FFT magnitude bars to the ST7789 display
void draw_spectrum_bars(const float32_t *magnitudes);

#endif
