#include "driver/i2s_std.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#define MCLK_PIN 0
#define PIN_I2S_BCK   26
#define PIN_I2S_WS    25
#define PIN_I2S_DATA  22
#define PIN_I2S_MCLK  0

static int32_t read_buffer[128];
size_t bytes_read;

static const char *TAG_B = "I2S";

void setup_mclk(void);

void setup_i2s()
{    
    //setup_mclk();
    i2s_chan_handle_t rx_handle;

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
    i2s_new_channel(&chan_cfg, NULL, &rx_handle);

i2s_std_config_t std_cfg = {
    .clk_cfg = {
        .sample_rate_hz = 48000,
        .clk_src = I2S_CLK_SRC_DEFAULT,
        .mclk_multiple = I2S_MCLK_MULTIPLE_256,
    },

    .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(
        I2S_DATA_BIT_WIDTH_32BIT,
        I2S_SLOT_MODE_MONO
    ),

    .gpio_cfg = {
        .mclk = MCLK_PIN,
        .bclk = PIN_I2S_BCK,
        .ws = PIN_I2S_WS,
        .dout = I2S_GPIO_UNUSED,
        .din = PIN_I2S_DATA,
    },
};

    i2s_channel_init_std_mode(rx_handle, &std_cfg);
    i2s_channel_enable(rx_handle);

    while (1) {
        esp_err_t ret = i2s_channel_read(
            rx_handle,
            read_buffer,
            sizeof(read_buffer),
            &bytes_read,
            pdMS_TO_TICKS(1000)
        );

        if (ret == ESP_OK && bytes_read > 0) {
            int32_t s0 = read_buffer[0] >> 8;
            int32_t s1 = read_buffer[1] >> 8;

            if (s0 & 0x00800000) s0 |= 0xFF000000;
            if (s1 & 0x00800000) s1 |= 0xFF000000;

            ESP_LOGI(TAG_B, "sample[0]=%ld sample[1]=%ld", s0, s1);
        }

        vTaskDelay(pdMS_TO_TICKS(50));
    }
}