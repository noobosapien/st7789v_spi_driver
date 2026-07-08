#ifndef ST7789V_SPI_DRIVER
#define ST7789V_SPI_DRIVER

typedef enum State{
    INIT,
    INIT_SPI_BUS,
    INIT_SPI_DEVICE,
    INIT_ST7789V_POWER_ON,
    INIT_ST7789V_CONFIG,
    READY,
    SEND_FRAME_TX_INIT,
    SEND_FRAME_TX_TRANSMIT,
    WAIT_FRAME
} State;

typedef struct {
    uint8_t cmd;
    uint8_t data[16];
    uint8_t databytes;
} lcd_init_cmd_t;

typedef struct {
    uint16_t * fb;
    bool in_use;
} frame;


#define NELEMS(x) (sizeof(x) / sizeof(x)[0])
#define U_CMD ((void*)0)
#define U_DATA ((void*)1)

#define USE_POLLING 0

#define ST7789_MADCTL 0x36
#define TFT_MAD_MX 0x36
#define TFT_MAD_MV 0x20

#define ST7789_COLMOD 0x3A
#define ST7789_PORCTRL 0xB2
#define ST7789_GCTRL 0xB7

#define ST7789_VCOMS 0xBB
#define ST7789_LCMCTRL 0xC0
#define ST7789_VDVVRHEN 0xC2
#define ST7789_VRHS 0xC3
#define ST7789_VDVSET 0xC4

#define ST7789_FRCTR2 0xC6
#define ST7789_PWCTRL1 0xD0
#define ST7789_PVGAMCTRL 0xE0
#define ST7789_NVGAMCTRL 0xE1

#define ST7789_INVON 0x21
#define ST7789_RAMCTRL 0xB0
#define ST7789_SLPOUT 0x11
#define ST7789_DISPON 0x29

#define ST7789_CASET 0x2A
#define ST7789_RASET 0x2B
#define ST7789_RAMWR 0x2C

#define PIN_DC 16

#define PIN_TFT_MOSI 19
#define PIN_TFT_CLK 18
#define PIN_TFT_CS 5

#define PIN_RST 23
#define PIN_BCKL 4

#define REAL_DISPLAY_WIDTH 240
#define REAL_DISPLAY_HEIGHT 135
#define REAL_DISPLAY_WIDTH_OFFSET_LAND 40
#define REAL_DISPLAY_HEIGHT_OFFSET_LAND 53
#define REAL_DISPLAY_WIDTH_OFFSET_PORT 40
#define REAL_DISPLAY_HEIGHT_OFFSET_PORT 52

#endif