#include <stdbool.h>
#include <stdint.h>
#include "arm_math.h"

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

#if (ADC_SAMPLE_BUF_SIZE != 256)
#error "ADC_SAMPLE_BUF_SIZE must be 256 for arm_rfft_fast_init_256_f32"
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

// CMSIS-DSP RFFT instance and working buffers
static arm_rfft_fast_instance_f32 g_rfftInstance;
static float32_t g_fftInput[ADC_SAMPLE_BUF_SIZE];
static float32_t g_fftOutput[ADC_SAMPLE_BUF_SIZE];

// Shared spectrum output for graphics.c
float32_t g_fftMagnitudes[ADC_SAMPLE_BUF_SIZE / 2u];
volatile bool g_newSpectrumReady = false;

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

void adc_init(uint32_t ui32SysClock)
{
    pui32BufferStatus[0] = FILLING;
    pui32BufferStatus[1] = FILLING;

    // Initialize CMSIS-DSP 256-point RFFT instance once
    arm_rfft_fast_init_256_f32(&g_rfftInstance);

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

    // Highest priority (0x00) so ADC DMA always preempts Timer1B screen updates (0xE0)
    IntPrioritySet(INT_ADC0SS3, 0x00);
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
}

void adc_process(void)
{
    const volatile uint16_t *active_buf = 0;
    uint8_t buf_index = 0;

    if(pui32BufferStatus[0] == FULL)
    {
        active_buf = pui16ADCBuffer1;
        buf_index = 0;
    }
    else if(pui32BufferStatus[1] == FULL)
    {
        active_buf = pui16ADCBuffer2;
        buf_index = 1;
    }

    if(active_buf != 0)
    {
        // 1. Copy 12-bit samples into float buffer & remove ~1.65V (2048) DC bias
        for(uint32_t i = 0; i < ADC_SAMPLE_BUF_SIZE; i++)
        {
            uint16_t raw = active_buf[i] & 0x0FFFu;
            g_fftInput[i] = ((float32_t)raw - 2048.0f) / 2048.0f;
        }

        // 2. Release DMA buffer only AFTER copying is complete
        pui32BufferStatus[buf_index] = FILLING;

        // 3. Compute forward 256-point Real FFT (modifies g_fftInput in place)
        arm_rfft_fast_f32(&g_rfftInstance, g_fftInput, g_fftOutput, 0);

        // 4. Clear packed Nyquist value in g_fftOutput[1] before calculating magnitudes
        g_fftOutput[1] = 0.0f;
        arm_cmplx_mag_f32(g_fftOutput, g_fftMagnitudes, ADC_SAMPLE_BUF_SIZE / 2u);

        // 5. Notify graphics module that new spectrum bins are ready
        g_newSpectrumReady = true;
    }
}
