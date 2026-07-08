#include <stdio.h>

#include <driver/spi_master.h>
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <esp_log.h>

#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_io.h"

#include "st7789v_spi_driver.h"

State current_state = INIT;

spi_device_handle_t spi_device;

int display_width_offset = REAL_DISPLAY_WIDTH_OFFSET_LAND;
int display_height_offset = REAL_DISPLAY_HEIGHT_OFFSET_LAND;

int display_width = 240;
int display_height = 135;

uint16_t *frame_buffer = NULL;

QueueHandle_t fb_queue;

frame* rx_frame;
// frame* fb1; // Use these in graphics file
// frame* fb2;


// Commands can be in any order except for the last 2
DRAM_ATTR static const lcd_init_cmd_t st_init_cmds[] = {
    {ST7789_MADCTL, {TFT_MAD_MX | TFT_MAD_MV}, 1},
    {ST7789_COLMOD, {0x55}, 1},
    {ST7789_PORCTRL, {0x0c, 0x0c, 0x00, 0x33, 0x33}, 5},
    {ST7789_GCTRL, {0x35}, 1},
    
    {ST7789_VCOMS, {0x28}, 1},
    {ST7789_LCMCTRL, {0x2C}, 1},

    {ST7789_VDVSET, {0x20}, 1},
    {ST7789_VDVVRHEN, {0x01, 0xff}, 2},
    {ST7789_VRHS, {0x10}, 1},

    #ifdef TTGO_S3
    {ST7789_FRCTR2, {0x0f}, 1},
    #else
    {ST7789_FRCTR2, {0x05}, 1},
    #endif

    {ST7789_PWCTRL1, {0xA4, 0xA1}, 2},
    {ST7789_PVGAMCTRL, {0xD0, 0x00, 0x05, 0x0E, 0x15, 0x0D, 0x37, 0x43, 0x47, 0x09, 0x15, 0x12, 0x16, 0x19}, 14},
    {ST7789_NVGAMCTRL, {0xD0, 0x00, 0x05, 0x0D, 0x0C, 0x06, 0x2D, 0x44, 0x40, 0x0E, 0x1C, 0x18, 0x16, 0x19}, 14},

    {ST7789_INVON, {0}, 0x80},

    #ifdef TTGO_S3
    {ST7789_RAMCTRL, {0, 0xE0}, 2},
    #else
    {ST7789_RAMCTRL, {0, 0xF8}, 2},
    #endif
    {ST7789_SLPOUT, {0}, 0X80},
    {ST7789_DISPON, {0}, 0X80},
    {0, {0}, 0xFF}
};

static spi_transaction_t tx[6] = { // Need static here, or else takes a long time to create frame everytime
    {.tx_data = {ST7789_CASET}, .length = 8, .user = U_CMD, .flags = SPI_TRANS_USE_TXDATA},
    {.length = 32, .user = U_DATA, .flags = SPI_TRANS_USE_TXDATA},
    {.tx_data = {ST7789_RASET}, .length = 8, .user = U_CMD, .flags = SPI_TRANS_USE_TXDATA},
    {.length = 32, .user = U_DATA, .flags = SPI_TRANS_USE_TXDATA},
    {.tx_data = {ST7789_RAMWR}, .length = 8, .user = U_CMD, .flags = SPI_TRANS_USE_TXDATA},
    {.length = 240 * 135 * 2 * 8, .user = U_DATA, .flags = 0}
};


static void lcd_cmd(const uint8_t cmd, const uint8_t* data, int len){
    spi_transaction_t tx[2] = {
        {.length = 8, .tx_buffer = &cmd, .user = U_CMD},
        {.length = len * 8, .tx_buffer = data, .user = U_DATA}
    };

    ESP_ERROR_CHECK(spi_device_transmit(spi_device, &tx[0]));
    if(len > 0){
        ESP_ERROR_CHECK(spi_device_transmit(spi_device, &tx[1]));
    }
}


static void lcd_spi_pre_transfer_callback(spi_transaction_t* t){
    gpio_set_level(PIN_DC, (int)t->user);
}

int cmd = 0;
lcd_init_cmd_t* lcd_init_cmd = NULL;

void st7789_task(){
    while(1){
        switch(current_state){
            case INIT:
                current_state = INIT_SPI_BUS;
                break;

            case INIT_SPI_BUS:
                spi_bus_config_t buscfg = {
                    .mosi_io_num = PIN_TFT_MOSI,
                    .sclk_io_num = PIN_TFT_CLK,
                    .quadwp_io_num = -1,
                    .quadhd_io_num = -1,
                    .max_transfer_sz = display_height * display_width * 2 + 8 // ?
                };

                ESP_ERROR_CHECK(spi_bus_initialize(HSPI_HOST, &buscfg, 1));

                current_state = INIT_SPI_DEVICE;
                
                break;

            case INIT_SPI_DEVICE:
                spi_device_interface_config_t devcfg = {
                    .clock_speed_hz = 40 * 1000 * 1000,
                    .mode = 0,
                    .spics_io_num = PIN_TFT_CS,
                    .queue_size = 8,
                    .pre_cb = lcd_spi_pre_transfer_callback,
                    .flags = SPI_DEVICE_NO_DUMMY | SPI_DEVICE_HALFDUPLEX
                };

                ESP_ERROR_CHECK(spi_bus_add_device(HSPI_HOST, &devcfg, &spi_device));

                gpio_set_direction(PIN_DC, GPIO_MODE_OUTPUT);
                gpio_set_direction(PIN_RST, GPIO_MODE_OUTPUT);
                gpio_set_direction(PIN_BCKL, GPIO_MODE_OUTPUT);

                current_state = INIT_ST7789V_POWER_ON;
                
                break;

            case INIT_ST7789V_POWER_ON:
                lcd_init_cmd = st_init_cmds;
                gpio_set_level(PIN_RST, 0); //EDIT, there is already a pull up resistor so start the sequence high(idle)-low-high
                vTaskDelay(100 / portTICK_PERIOD_MS);
                gpio_set_level(PIN_RST, 1); //EDIT
                vTaskDelay(100 / portTICK_PERIOD_MS);

                current_state = INIT_ST7789V_CONFIG;

                break;

            case INIT_ST7789V_CONFIG:
                while(lcd_init_cmd[cmd].databytes != 0xff){
                    lcd_cmd(lcd_init_cmd[cmd].cmd, lcd_init_cmd[cmd].data, lcd_init_cmd[cmd].databytes & 0x0f); //EDIT + &0x1f
                    if(lcd_init_cmd[cmd].databytes & 0x80){ //EDIT == -> &
                        vTaskDelay(100 / portTICK_PERIOD_MS);
                    }
                    cmd++;
                }

                gpio_set_level(PIN_BCKL, 1);

                current_state = READY;

                break;

            case READY:
                //TODO add queue wait for fb address
                ESP_LOGI("Ready", "On here");
                if(xQueueReceive(fb_queue, &(rx_frame), (TickType_t)portMAX_DELAY) == pdPASS){
                    while(rx_frame->in_use)
                        vTaskDelay(1);
                    
                    frame_buffer = rx_frame->fb;
                    rx_frame->in_use = true;
                    current_state = SEND_FRAME_TX_INIT;

                    ESP_LOGI("Ready", "On here 2");

                }
                
                ESP_LOGI("Ready", "On here 3");

                break;

            case SEND_FRAME_TX_INIT:
                tx[1].tx_data[1] = display_width_offset;
                tx[1].tx_data[2] = (display_width_offset + display_width - 1) >> 8; // First byte
                tx[1].tx_data[3] = (display_width_offset + display_width - 1) & 0xff; // Second byte

                tx[3].tx_data[1] = display_height_offset;
                tx[3].tx_data[2] = (display_height_offset + display_height - 1) >> 8; // First byte
                tx[3].tx_data[3] = (display_height_offset + display_height - 1) & 0xff; // Second byte

                tx[5].tx_buffer = frame_buffer;
                frame_buffer = NULL;

                current_state = SEND_FRAME_TX_TRANSMIT;

                break;

            case SEND_FRAME_TX_TRANSMIT:
                for(int i = 0; i < NELEMS(tx); i++){
                    if(!USE_POLLING){
                        ESP_ERROR_CHECK(spi_device_queue_trans(spi_device, &tx[i], portMAX_DELAY));
                    }else{
                        ESP_ERROR_CHECK(spi_device_polling_transmit(spi_device, &tx[i]));
                    }
                }

                current_state = WAIT_FRAME;

                break;

            case WAIT_FRAME:
                spi_transaction_t *rtrans = NULL;
                esp_err_t ret;

                if(!USE_POLLING){
                    for(int x = 0; x < 6; x++){
                        ret = spi_device_get_trans_result(spi_device, &rtrans, portMAX_DELAY);
                        assert(ret == ESP_OK);
                    }

                }

                rx_frame->in_use = false;
                current_state = READY;

                break;

            default:
                break;

        }
    }
}

void app_main(void)
{
    fb_queue = xQueueCreate(4, sizeof(frame*));

    if(fb_queue == 0){
        // ERROR
        return;
    }

    xTaskCreate(st7789_task, "ST7789", 1024 * 16, NULL, 1, NULL);
    vTaskDelay(100 / portTICK_PERIOD_MS);
}
