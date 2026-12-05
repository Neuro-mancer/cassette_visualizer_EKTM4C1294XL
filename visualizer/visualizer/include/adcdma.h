#ifndef ADCDMA_H
#define ADCDMA_H

#include <stdbool.h>
#include <stdint.h>

#define ADC_SAMPLE_BUF_SIZE 256
#define AUDIO_SAMPLE_RATE 44100

enum BUFFER_STATUS
{
    EMPTY,
    FILLING,
    FULL
};

void udma_error_handler(void);
void adc_init(uint32_t ui32SysClock);
void adc_process(void);

#endif