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
    // Mapping bins 1..127 linearly across 32 bars (4 bins per bar)
    static uint16_t prev_heights[32] = {0};

    for (uint16_t bar = 0; bar < 32; bar++)
    {
        uint16_t x0 = bar * 10u;
        uint16_t x1 = x0 + 8u;

        // Find the peak magnitude across the 4 bins assigned to this bar
        uint16_t start_bin = (bar * 4u) + 1u;
        float32_t peak_mag = 0.0f;

        for (uint16_t b = 0; b < 4u; b++)
        {
            uint16_t idx = start_bin + b;
            if (idx < 128u && magnitudes[idx] > peak_mag)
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
                             ST7789_GREEN);
        }

        prev_heights[bar] = h;
    }
}

