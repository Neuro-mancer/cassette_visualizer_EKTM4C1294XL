# Cassette Audio Visualizer (EK-TM4C1294XL)

Real-time audio visualizer written in **C** using the **TivaWare** API and **CMSIS** (DSP library for ARM chips) for a Texas Instruments **EK-TM4C1294XL** microcontroller. Audio comes from a **Jensen cassette player** headphone output, is conditioned for safe ADC input, sampled at **44 kHz** using ping-pong **uDMA**, processed with an FFT, and drawn as bars onto an **Adafruit ST7789** display.

## Hardware Overview

- **MCU:** TI EK-TM4C1294XL Connected LaunchPad (written in C with TivaWare peripheral drivers and CMSIS DSP)
- **Audio Source:** Jensen cassette player (headphone out)
- **Input Conditioning:** A DC biasing circuit shifts the AC audio signal into the ADC input range, paired with a coupling capacitor to block DC offsets and protect the pin and cassette player output.
- **Display:** Adafruit ST7789 TFT display

## Pins and Connections

- **PE3 (ADC Input / Audio Input):** Receives the conditioned analog audio signal from the coupling capacitor and DC bias network.
- **PA2 (SPI Clock):** Serial clock line driving the ST7789 SPI bus.
- **PA3 (SPI Chip Select):** Selects the ST7789 display on the SPI bus.
- **PA4 (SPI MOSI):** Serial data line sending commands and pixel data from the MCU to the ST7789 display.
- **PM0 (Data / Command):** Control line selecting whether transferred bytes are display commands or pixel data.
- **PM1 (Reset):** Hardware reset line for initializing or resetting the ST7789 display.
- **3v3 (3.3v):** Provides 3.3v to the biasing circuit and display.
- **Gnd (Ground):** Used in the biasing circuit and for the display. Can't have circuits without ground.

## How It Works

1. **Signal Conditioning & Sampling:** The biased audio signal enters **PE3** on the ADC paced at **44 kHz** to capture audio well above typical cassette frequencies without aliasing.
2. **Ping-Pong uDMA:** Direct Memory Access alternates between two buffers so one buffer is processed while the other fills with new samples, keeping audio capture continuous.
3. **Processing & Rendering:** Samples are DC-adjusted, run through an FFT using the Arm CMSIS DSP library, and drawn as spectrum bars onto the ST7789 screen at a steady frame rate.

## Architecture

- `src/main.c` — Sets up the clock, FPU, peripherals, and main loop.
- `src/adcdma.c` — Handles ADC sampling, ping-pong uDMA transfers, and FFT processing.
- `src/graphics.c` — Runs the frame timer and draws the spectrum bars on the screen.
- `src/st7789.c` — Drives the Adafruit ST7789 display.
- `include/adcdma.h` — Declares ADC, uDMA, and FFT functions, buffers, and flags.
- `include/graphics.h` — Declares frame timer and spectrum drawing functions and flags.
- `include/st7789.h` — Declares the Adafruit ST7789 driver functions.
- `CMSIS/` — Provides CMSIS files, including the ARM DSP library used for FFTs.

## Repository Structure

Project files live inside the `visualizer/visualizer/` folder:

- `src` — C source files (`main.c`, `adcdma.c`, `graphics.c`, and `st7789.c` source files).
- `include` — Header files (`adcdma.h`, `graphics.h`, and `st7789.h` headers).
- `CMSIS` — CMSIS files, including the DSP library for ARM chips used for FFT calculations.
- Other files allowing you to import the project into CCS Theia.

## Building and Flashing (CCS Theia)

### Prerequisites

- **Code Composer Studio (CCS Theia)** with TI Arm Clang compiler tools installed
- **TivaWare** SDK for TM4C129x (for driverlib / peripheral headers) and **CMSIS** DSP support
- **EK-TM4C1294XL** connected over its onboard ICDI debug USB port

### Import and Build

1. Open **CCS Theia** and select or create a workspace.
2. Import or open the `visualizer` project folder containing `src`, `include`, `CMSIS`, and `st7789` (configured for **TM4C1294NCPDT**).
3. Ensure include paths (including `include`, `CMSIS`, `st7789`, and TivaWare headers) and linker/startup files are set in the project properties.
4. Build the project using **Build** (or the build icon / shortcut in CCS Theia) and confirm the `.out` binary compiles without errors.

### Flash and Run

1. Connect the EK-TM4C1294XL debug USB port to your computer.
2. Start a debug/flash session in **CCS Theia** (such as **Run / Debug** with the EK-TM4C1294XL target configuration) to program the flash memory and run the firmware.