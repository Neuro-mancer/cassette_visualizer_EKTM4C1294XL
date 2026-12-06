#include "graphics.h"
#include "st7789.h"
#include "inc/hw_memmap.h"
#include "inc/hw_ints.h"
#include "driverlib/sysctl.h"
#include "driverlib/timer.h"
#include "driverlib/interrupt.h"

volatile bool g_drawFrameFlag = false;

void Timer1B_ISR(void)
{
    TimerIntClear(TIMER1_BASE, TIMER_TIMB_TIMEOUT);
    g_drawFrameFlag = true;
}

void InitScreenTimer(uint32_t ui32SysClock)
{
    SysCtlPeripheralEnable(SYSCTL_PERIPH_TIMER1);
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_TIMER1)) {}

    // Configure Timer 1 in split 16-bit mode using TIMER_B
    TimerConfigure(TIMER1_BASE, TIMER_CFG_SPLIT_PAIR | TIMER_CFG_B_PERIODIC);

    // Prescaler of 240 slows the clock down so 30 FPS fits within a 16-bit load value
    TimerPrescaleSet(TIMER1_BASE, TIMER_B, 239);
    TimerLoadSet(TIMER1_BASE, TIMER_B, ((ui32SysClock / 240U) / TARGET_FPS) - 1);

    // Register ISR and set lowest priority (0xE0) so ADC/Timer0A interrupts preempt it
    TimerIntRegister(TIMER1_BASE, TIMER_B, Timer1B_ISR);
    IntPrioritySet(INT_TIMER1B, 0xE0);

    IntEnable(INT_TIMER1B);
    TimerIntEnable(TIMER1_BASE, TIMER_TIMB_TIMEOUT);

    TimerEnable(TIMER1_BASE, TIMER_B);
}

void draw_spectrum_bars(const float32_t *magnitudes)
{
    // Draw 32 bars across a 320px wide ST7789 screen (10px per bar)
    // Logarithmic bin boundaries covering bins 1..127 (up to 22.05 kHz)
    static const uint8_t bin_starts[33] = {
        1, 2, 3, 4, 5, 6, 7, 8,                 // Bars 0-7:   1 bin each  (172 Hz - 1.38 kHz)
        9, 10, 12, 14, 16, 18, 20, 23,          // Bars 8-15:  1-3 bins    (1.55 kHz - 3.96 kHz)
        26, 30, 34, 39, 44, 50, 56, 63,         // Bars 16-23: 4-7 bins    (4.48 kHz - 10.8 kHz)
        70, 78, 86, 94, 102, 110, 118, 124, 128 // Bars 24-31: 4-8 bins    (12.0 kHz - 22.05 kHz)
    };

    static uint16_t prev_heights[32] = {0};

    for (uint16_t bar = 0; bar < 32; bar++)
    {
        uint16_t x0 = bar * 10u;
        uint16_t x1 = x0 + 8u;

        // Find the peak magnitude across the logarithmic bin range for this bar
        float32_t peak_mag = 0.0f;
        for (uint16_t idx = bin_starts[bar]; idx < bin_starts[bar + 1]; idx++)
        {
            if (magnitudes[idx] > peak_mag)
            {
                peak_mag = magnitudes[idx];
            }
        }

        // Scale FFT magnitude to screen height (0..220 pixels)
        uint16_t h = (uint16_t)(peak_mag * 4.0f);
        if (h > 220u)
        {
            h = 220u;
        }

        // Only erase the top portion if the bar shrank (prevents screen flicker)
        if (h < prev_heights[bar])
        {
            st7789_fill_rect(x0, 230u - prev_heights[bar],
                             x1, 230u - h,
                             ST7789_BLACK);
        }
        // Only draw the newly grown portion if the bar grew
        else if (h > prev_heights[bar])
        {
            st7789_fill_rect(x0, 230u - h,
                             x1, 230u - prev_heights[bar],
                             ST7789_AMBER);
        }

        prev_heights[bar] = h;
    }
}

