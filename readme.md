# Cassette Audio Visualizer (EK-TM4C1294XL)

Real-time audio visualizer written in **C** using the **TivaWare** API for a Texas Instruments **EK-TM4C1294XL** microcontroller. Audio comes from a **Jensen cassette player** headphone output, is conditioned for safe ADC input, sampled at **44 kHz** using ping-pong DMA, processed, and drawn onto an **Adafruit ST7789** display.

## Hardware Overview

* **MCU:** TI EK-TM4C1294XL Connected LaunchPad (written in C with TivaWare peripheral drivers)
* **Audio Source:** Jensen cassette player (headphone out)
* **Input Conditioning:** A DC biasing circuit shifts the AC audio signal into the ADC input range, paired with a coupling capacitor to block DC offsets and protect the pin and cassette player output.
* **Display:** Adafruit ST7789 TFT display

## Pins and Connections

* **PE3 (ADC Input / Audio Input):** Receives the conditioned analog audio signal from the coupling capacitor and DC bias network.
* **PA2 (SPI Clock):** Serial clock line driving the ST7789 SPI bus.
* **PA3 (SPI Chip Select):** Selects the ST7789 display on the SPI bus.
* **PA4 (SPI MOSI):** Serial data line sending commands and pixel data from the MCU to the ST7789 display.
* **PM0 (Data / Command):** Control line selecting whether transferred bytes are display commands or pixel data.
* **PM1 (Reset):** Hardware reset line for initializing or resetting the ST7789 display.
* **3v3 (3.3v):** Provides 3.3v to the biasing circuit and display.
* **Gnd (Ground):** Used in the biasing circuit and for the display. Can't have circuits without ground.

## How It Works

1. **Signal Conditioning & Sampling:** The biased audio signal enters **PE3** on the ADC configured to target a **44 kHz** sampling rate to avoid aliasing.
2. **Ping-Pong DMA:** Direct Memory Access alternates between two buffers. While one buffer is actively processed and drawn to the display, the ADC/DMA fills the second buffer, swapping roles continuously without dropping samples.
3. **Processing & Rendering:** Sample data is processed and drawn onto the ST7789 screen over SPI and control pins.

## Repository Structure

* `main.c` — Application entry point and main execution loop.
* `adcdma.c` — ADC configuration, 44 kHz sampling setup, and ping-pong DMA buffer handling/processing.
* `st7789` — Display driver for the Adafruit ST7789 screen.

## Building and Flashing (CCS Theia)

### Prerequisites

* **Code Composer Studio (CCS Theia)** with TI Arm Clang compiler tools installed
* **TivaWare** SDK for TM4C129x (for driverlib / peripheral headers)
* **EK-TM4C1294XL** connected over its onboard ICDI debug USB port

### Import and Build

1. Open **CCS Theia** and select or create a workspace.
2. Import or open the project folder containing `main.c`, `adcdma.c`, and the `st7789` driver files (configured for **TM4C1294NCPDT**).
3. Ensure include paths (including the `st7789` directory and TivaWare headers) and linker/startup files are set in the project properties.
4. Build the project using **Build** (or the build icon / shortcut in CCS Theia) and confirm the `.out` binary compiles without errors.

### Flash and Run

1. Connect the EK-TM4C1294XL debug USB port to your computer.
2. Start a debug/flash session in **CCS Theia** (such as **Run / Debug** with the EK-TM4C1294XL target configuration) to program the flash memory and run the firmware.