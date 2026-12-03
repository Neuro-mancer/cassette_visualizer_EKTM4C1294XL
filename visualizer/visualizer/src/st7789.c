#include "st7789.h"
#include "inc/hw_types.h"
#include "inc/hw_gpio.h"
#include "driverlib/sysctl.h"
#include "driverlib/pin_map.h"
#include "driverlib/ssi.h"

#define TFT_SSI_BASE    SSI0_BASE

static uint16_t g_width = 240u;
static uint16_t g_height = 320u;
static uint16_t g_x_offset = 0u;
static uint16_t g_y_offset = 0u;

static inline void ssi_wait_done(void) {
    while (SSIBusy(TFT_SSI_BASE)) {}
}

static inline void ssi_put_u8(uint8_t byte) {
    // SSIDataPutNonBlocking returns <= 0 when TX FIFO is full
    while (SSIDataPutNonBlocking(TFT_SSI_BASE, byte) <= 0) {}
}

static inline void cs_low(void) {
    GPIOPinWrite(TFT_CS_BASE, TFT_CS_PIN, 0u);
}

static inline void cs_high(void) {
    ssi_wait_done();
    GPIOPinWrite(TFT_CS_BASE, TFT_CS_PIN, TFT_CS_PIN);
}

static inline void dc_cmd(void) {
    ssi_wait_done();
    GPIOPinWrite(TFT_CTRL_BASE, TFT_DC_PIN, 0u);
}

static inline void dc_data(void) {
    ssi_wait_done();
    GPIOPinWrite(TFT_CTRL_BASE, TFT_DC_PIN, TFT_DC_PIN);
}

static void write_cmd(uint8_t cmd) {
    cs_low();
    dc_cmd();
    ssi_put_u8(cmd);
    ssi_wait_done();
}

static void write_data8(uint8_t data) {
    dc_data();
    ssi_put_u8(data);
    ssi_wait_done();
}

static void init_hw(uint32_t sys_clk_hz, uint32_t spi_clk_hz) {
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOA);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_GPIOM);
    SysCtlPeripheralEnable(SYSCTL_PERIPH_SSI0);

    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOA)) {}
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_GPIOM)) {}
    while (!SysCtlPeripheralReady(SYSCTL_PERIPH_SSI0)) {}

    // Configure DC (PM0) and RST (PM1) as GPIO outputs
    GPIOPinTypeGPIOOutput(TFT_CTRL_BASE, TFT_DC_PIN | TFT_RST_PIN);
    GPIOPinWrite(TFT_CTRL_BASE, TFT_DC_PIN | TFT_RST_PIN, TFT_DC_PIN | TFT_RST_PIN);

    // Configure CS (PA3) as GPIO output (inactive high)
    GPIOPinTypeGPIOOutput(TFT_CS_BASE, TFT_CS_PIN);
    GPIOPinWrite(TFT_CS_BASE, TFT_CS_PIN, TFT_CS_PIN);

    // Configure PA2 = SSI0CLK and PA4 = SSI0XDAT1 (TX / MOSI)
    GPIOPinConfigure(GPIO_PA2_SSI0CLK);
    GPIOPinConfigure(GPIO_PA4_SSI0XDAT0);
    GPIOPinTypeSSI(TFT_SPI_BASE, TFT_SCLK_PIN | TFT_MOSI_PIN);

    SSIDisable(TFT_SSI_BASE);
    SSIConfigSetExpClk(TFT_SSI_BASE, sys_clk_hz, SSI_FRF_MOTO_MODE_0,
                       SSI_MODE_MASTER, spi_clk_hz, 8u);
    SSIEnable(TFT_SSI_BASE);
}

static void init_panel_regs(uint32_t sys_clk_hz) {
    // Hardware reset
    GPIOPinWrite(TFT_CTRL_BASE, TFT_RST_PIN, 0u);
    delayMs(sys_clk_hz, 20u);
    GPIOPinWrite(TFT_CTRL_BASE, TFT_RST_PIN, TFT_RST_PIN);
    delayMs(sys_clk_hz, 120u);

    write_cmd(0x01u); // SWRESET
    cs_high();
    delayMs(sys_clk_hz, 150u);

    write_cmd(0x11u); // SLPOUT
    cs_high();
    delayMs(sys_clk_hz, 120u);

    write_cmd(0x3Au); // COLMOD: 16-bit/pixel (65K RGB565)
    write_data8(0x55u);
    cs_high();

    write_cmd(0x36u); // MADCTL: default top-to-bottom, left-to-right
    write_data8(0x60u);
    cs_high();

    write_cmd(0x21u); // INVON: most ST7789 IPS panels need inversion on
    cs_high();

    write_cmd(0x13u); // NORON: normal display mode
    cs_high();

    write_cmd(0x29u); // DISPON: display on
    cs_high();
    delayMs(sys_clk_hz, 20u);
}

void st7789_init(uint32_t sys_clk_hz, uint32_t spi_clk_hz,
                 uint16_t width, uint16_t height,
                 uint16_t x_offset, uint16_t y_offset) {
    g_width    = width;
    g_height   = height;
    g_x_offset = x_offset;
    g_y_offset = y_offset;

    init_hw(sys_clk_hz, spi_clk_hz);
    init_panel_regs(sys_clk_hz);
}

void st7789_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    if (x0 >= g_width || y0 >= g_height) {
        return;
    }
    if (x1 >= g_width) {
        x1 = (uint16_t)(g_width - 1u);
    }
    if (y1 >= g_height) {
        y1 = (uint16_t)(g_height - 1u);
    }
    if (x0 > x1 || y0 > y1) {
        return;
    }

    uint16_t sx0 = (uint16_t)(x0 + g_x_offset);
    uint16_t sx1 = (uint16_t)(x1 + g_x_offset);
    uint16_t sy0 = (uint16_t)(y0 + g_y_offset);
    uint16_t sy1 = (uint16_t)(y1 + g_y_offset);

    write_cmd(0x2Au); // CASET
    write_data8((uint8_t)(sx0 >> 8));
    write_data8((uint8_t)(sx0 & 0xFFu));
    write_data8((uint8_t)(sx1 >> 8));
    write_data8((uint8_t)(sx1 & 0xFFu));

    write_cmd(0x2Bu); // RASET
    write_data8((uint8_t)(sy0 >> 8));
    write_data8((uint8_t)(sy0 & 0xFFu));
    write_data8((uint8_t)(sy1 >> 8));
    write_data8((uint8_t)(sy1 & 0xFFu));

    write_cmd(0x2Cu); // RAMWR
    dc_data();
}

void st7789_fill_rect(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t rgb565) {
    if (x0 >= g_width || y0 >= g_height || x0 > x1 || y0 > y1) {
        return;
    }
    if (x1 >= g_width) {
        x1 = (uint16_t)(g_width - 1u);
    }
    if (y1 >= g_height) {
        y1 = (uint16_t)(g_height - 1u);
    }

    uint32_t w = (uint32_t)(x1 - x0 + 1u);
    uint32_t h = (uint32_t)(y1 - y0 + 1u);
    uint32_t pixel_count = w * h;

    uint8_t hi = (uint8_t)(rgb565 >> 8);
    uint8_t lo = (uint8_t)(rgb565 & 0xFFu);

    st7789_set_window(x0, y0, x1, y1);

    while (pixel_count--) {
        ssi_put_u8(hi);
        ssi_put_u8(lo);
    }

    cs_high();
}

void st7789_fill_screen(uint16_t rgb565) {
    st7789_fill_rect(0u, 0u, (uint16_t)(g_width - 1u), (uint16_t)(g_height - 1u), rgb565);
}

void st7789_clear_black(void) {
    st7789_fill_screen(ST7789_BLACK);
}