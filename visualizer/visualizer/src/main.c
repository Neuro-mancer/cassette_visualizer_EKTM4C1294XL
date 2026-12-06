#include <stdint.h>
#include <stdbool.h>
#include "inc/hw_types.h"
#include "inc/hw_memmap.h"
#include "driverlib/sysctl.h"
#include "driverlib/rom_map.h"
#include "st7789.h"
#include "adcdma.h"
#include "graphics.h"
#include "driverlib/fpu.h"

void delayMs(uint32_t ui32SysClock, uint32_t ui32Ms) {
    // divided by 3000 because it's both / 1000 to ms and / 3 (num cycles per sysctldelay call)
    MAP_SysCtlDelay((ui32SysClock / 3000U) * ui32Ms);
}

int main(void) {
    uint32_t ui32SysClock = SysCtlClockFreqSet(
        (SYSCTL_XTAL_25MHZ | SYSCTL_OSC_MAIN | SYSCTL_USE_PLL | SYSCTL_CFG_VCO_480),
        120000000U);

    FPUEnable();
    FPULazyStackingEnable();

    // adjust width, height, x_offset, and y_offset to match screen type
    st7789_init(ui32SysClock, 12000000U, 320U, 240U, 0U, 0U);
    st7789_clear_black();

    adc_init(ui32SysClock);
    InitScreenTimer(ui32SysClock);

    while(1) {
        adc_process();

        if(g_drawFrameFlag) {
            g_drawFrameFlag = false;

            if(g_newSpectrumReady) {
                g_newSpectrumReady = false;
                draw_spectrum_bars(g_fftMagnitudes);
            }
        }
    }

    return 0;
}
