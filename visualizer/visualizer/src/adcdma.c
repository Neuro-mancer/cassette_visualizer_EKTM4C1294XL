#include <stdbool.h>
#include <stdint.h>

#include "adcdma.h"
#include "inc/hw_ints.h"
#include "inc/hw_memmap.h"
#include "inc/hw_adc.h"
#include "driverlib/adc.h"
#include "driverlib/gpio.h"
#include "driverlib/interrupt.h"
#include "driverlib/sysctl.h"
#include "driverlib/timer.h"
#include "driverlib/udma.h"
#include "st7789.h"

#if (ADC_SAMPLE_BUF_SIZE < 1) || (ADC_SAMPLE_BUF_SIZE > 1024)
#error "ADC_SAMPLE_BUF_SIZE must be between 1 and 1024"
#endif

#if defined(ewarm)
#pragma data_alignment=1024
uint8_t pui8ControlTable[1024];
#elif defined(ccs)
#pragma DATA_ALIGN(pui8ControlTable, 1024)
uint8_t pui8ControlTable[1024];
#else
uint8_t pui8ControlTable[1024] __attribute__((aligned(1024)));
#endif

// DMA buffers (aligned to 2 bytes for 16-bit transfers)
static volatile uint16_t pui16ADCBuffer1[ADC_SAMPLE_BUF_SIZE] __attribute__((aligned(2)));
static volatile uint16_t pui16ADCBuffer2[ADC_SAMPLE_BUF_SIZE] __attribute__((aligned(2)));

// Buffer states
static volatile enum BUFFER_STATUS pui32BufferStatus[2];

// Debug / diagnostic counters
volatile uint32_t g_ui32DMAErrCount = 0;
volatile uint32_t g_ui32OverrunCount = 0;
volatile uint32_t g_ui32BufISRCount = 0;

static void rearm_primary_dma(void)
{
    uDMAChannelTransferSet(UDMA_CHANNEL_ADC3 | UDMA_PRI_SELECT,
                           UDMA_MODE_PINGPONG,
                           (void *)(ADC0_BASE + ADC_O_SSFIFO3),
                           (void *)pui16ADCBuffer1,
                           ADC_SAMPLE_BUF_SIZE);
}

static void rearm_alternate_dma(void)
{
    uDMAChannelTransferSet(UDMA_CHANNEL_ADC3 | UDMA_ALT_SELECT,
                           UDMA_MODE_PINGPONG,
                           (void *)(ADC0_BASE + ADC_O_SSFIFO3),
                           (void *)pui16ADCBuffer2,
                           ADC_SAMPLE_BUF_SIZE);
}

void udma_error_handler(void)
{
    uint32_t status = uDMAErrorStatusGet();

    if(status)
    {
        uDMAErrorStatusClear();
        g_ui32DMAErrCount++;
    }
}

void adc_seq3_handler(void)
{
    uint32_t ui32Status = ADCIntStatusEx(ADC0_BASE, true);
    ADCIntClearEx(ADC0_BASE, ui32Status);

    g_ui32BufISRCount++;

    if(uDMAChannelModeGet(UDMA_CHANNEL_ADC3 | UDMA_PRI_SELECT) == UDMA_MODE_STOP)
    {
        if(pui32BufferStatus[0] == FULL)
        {
            g_ui32OverrunCount++;
        }
        pui32BufferStatus[0] = FULL;
        rearm_primary_dma();
    }

    if(uDMAChannelModeGet(UDMA_CHANNEL_ADC3 | UDMA_ALT_SELECT) == UDMA_MODE_STOP)
    {
        if(pui32BufferStatus[1] == FULL)
        {
            g_ui32OverrunCount++;
        }
        pui32BufferStatus[1] = FULL;
        rearm_alternate_dma();
    }
}

void adc_process(uint32_t ui32SysClock)
{
    uint16_t prev_half = 0;

    pui32BufferStatus[0] = FILLING;
    pui32BufferStatus[1] = FILLING;

    // Enable peripherals
    SysCtlPeripheralEnable(SYSCTL_PERIPH_ADC0);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_UDMA);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_TIMER0);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOE);

    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_ADC0));
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_UDMA));
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_TIMER0));
    while(!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOE));

    // ADC input: PE3 / AIN0
    GPIOPinTypeADC(GPIO_PORTE_BASE, GPIO_PIN_3);

    uDMAEnable();
    uDMAControlBaseSet(pui8ControlTable);

    uDMAChannelAttributeDisable(UDMA_CHANNEL_ADC3,
                                UDMA_ATTR_ALTSELECT |
                                UDMA_ATTR_HIGH_PRIORITY |
                                UDMA_ATTR_REQMASK);

    uDMAChannelControlSet(UDMA_CHANNEL_ADC3 | UDMA_PRI_SELECT,
                          UDMA_SIZE_16 |
                          UDMA_SRC_INC_NONE |
                          UDMA_DST_INC_16 |
                          UDMA_ARB_1);

    uDMAChannelControlSet(UDMA_CHANNEL_ADC3 | UDMA_ALT_SELECT,
                          UDMA_SIZE_16 |
                          UDMA_SRC_INC_NONE |
                          UDMA_DST_INC_16 |
                          UDMA_ARB_1);

    rearm_primary_dma();
    rearm_alternate_dma();

    // ADC FIFO burst requests
    uDMAChannelAttributeEnable(UDMA_CHANNEL_ADC3, UDMA_ATTR_USEBURST);
    uDMAChannelEnable(UDMA_CHANNEL_ADC3);

    // Enable uDMA error interrupt
    IntEnable(INT_UDMAERR);

    ADCClockConfigSet(ADC0_BASE,
                      ADC_CLOCK_SRC_PIOSC |
                      ADC_CLOCK_RATE_HALF, 1);

    SysCtlDelay(10);

    IntDisable(INT_ADC0SS3);
    ADCIntDisable(ADC0_BASE, 3);
    ADCIntDisableEx(ADC0_BASE, ADC_INT_DMA_SS3);
    ADCSequenceDisable(ADC0_BASE, 3);

    ADCSequenceConfigure(ADC0_BASE, 3, ADC_TRIGGER_TIMER, 0);
    ADCSequenceStepConfigure(ADC0_BASE, 3, 0,
                             ADC_CTL_CH0 |
                             ADC_CTL_END |
                             ADC_CTL_IE);

    ADCSequenceEnable(ADC0_BASE, 3);
    ADCIntClear(ADC0_BASE, 3);
    ADCIntClearEx(ADC0_BASE, ADC_INT_DMA_SS3);
    ADCSequenceDMAEnable(ADC0_BASE, 3);

    ADCIntEnableEx(ADC0_BASE, ADC_INT_DMA_SS3);
    IntEnable(INT_ADC0SS3);

    TimerConfigure(TIMER0_BASE,
                   TIMER_CFG_SPLIT_PAIR |
                   TIMER_CFG_A_PERIODIC);

    TimerLoadSet(TIMER0_BASE, TIMER_A,
                 (ui32SysClock / AUDIO_SAMPLE_RATE) - 1);

    TimerControlTrigger(TIMER0_BASE, TIMER_A, true);

    // Start sampling
    IntMasterEnable();
    TimerEnable(TIMER0_BASE, TIMER_A);

    while(1)
    {
        const volatile uint16_t *active_buf = 0;

        if(pui32BufferStatus[0] == FULL)
        {
            active_buf = pui16ADCBuffer1;
            pui32BufferStatus[0] = FILLING;
        }
        else if(pui32BufferStatus[1] == FULL)
        {
            active_buf = pui16ADCBuffer2;
            pui32BufferStatus[1] = FILLING;
        }

        if(active_buf != 0)
        {
            uint16_t min_val = 4095u;
            uint16_t max_val = 0u;

            for(int i = 0; i < ADC_SAMPLE_BUF_SIZE; i++)
            {
                uint16_t s = active_buf[i] & 0x0FFFu;
                if(s < min_val) min_val = s;
                if(s > max_val) max_val = s;
            }

            uint16_t p2p = (max_val >= min_val) ? (uint16_t)(max_val - min_val) : 0u;
            uint16_t half_size = (uint16_t)(p2p / 36u);
            if(half_size > 115u) half_size = 115u;

            uint16_t x = 160u;
            uint16_t y = 120u;

            if(half_size < prev_half)
            {
                st7789_fill_rect((uint16_t)(x - prev_half), (uint16_t)(y - prev_half),
                                 (uint16_t)(x + prev_half), (uint16_t)(y + prev_half),
                                 ST7789_BLACK);
            }
            if(half_size > 0u)
            {
                st7789_fill_rect((uint16_t)(x - half_size), (uint16_t)(y - half_size),
                                 (uint16_t)(x + half_size), (uint16_t)(y + half_size),
                                 ST7789_GREEN);
            }
            prev_half = half_size;
        }
    }
}