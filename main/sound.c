#include "driver/i2s_std.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/ringbuf.h"
#include "esp_log.h"
#include "sound.h"

#define PIN_I2S_BCK   26
#define PIN_I2S_WS    25
#define PIN_I2S_DATA  22
#define PIN_I2S_MCLK  0

#define PIN_ADC_FMT   27
#define PIN_ADC_MD1   32
#define PIN_ADC_MD0   33

static int32_t read_buffer[128];
size_t bytes_read;

static const char *TAG = "I2S";

TaskHandle_t captureSamplesTaskHandler = NULL;
RingbufHandle_t samplesBufferHandler = NULL;
i2s_chan_handle_t rx_handle = NULL;


void startSampleCapture(void){
    samplesBufferHandler = xRingbufferCreate(20000, RINGBUF_TYPE_NOSPLIT);
    if (samplesBufferHandler == NULL) {
        ESP_LOGE(TAG, "Failed to create ring buffer\n");
    }

    xTaskCreatePinnedToCore(captureSamples, "captureSamples", 4096, NULL, 3, &captureSamplesTaskHandler, 1);

}

void stopSampleCapture(void){
    if (captureSamplesTaskHandler != NULL) {
        vTaskDelete(captureSamplesTaskHandler);
        captureSamplesTaskHandler = NULL;
    }
    if (samplesBufferHandler != NULL) {
        vRingbufferDelete(samplesBufferHandler);
        samplesBufferHandler = NULL;
    }
}

void captureSamples(void* arg){
    while (1){

    
        int32_t largeBuffer[256];
        int16_t smallBuffer[256];

        size_t bytes_read;

        esp_err_t ret = i2s_channel_read(rx_handle, largeBuffer, sizeof(largeBuffer), &bytes_read, pdMS_TO_TICKS(1000));

        if (ret == ESP_OK && bytes_read > 0) {
            int samples = bytes_read / sizeof(uint32_t);
            for (int i = 0; i < samples; i++){
                smallBuffer[i] = (int16_t) (largeBuffer[i] >> 16);
            }
            int bytesToSend = bytes_read / sizeof(int16_t);
            UBaseType_t res = xRingbufferSend(samplesBufferHandler, smallBuffer, bytesToSend, pdMS_TO_TICKS(1000));
            if (res != pdTRUE) {
                printf("Failed to send item\n");
            }
        }
        //vTaskDelay(pdMS_TO_TICKS(1));
    }
}

static void setup_adc_mode_pins(void){
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << PIN_ADC_FMT) | (1ULL << PIN_ADC_MD0) | (1ULL << PIN_ADC_MD1),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    gpio_set_level(PIN_ADC_FMT, 0);
    gpio_set_level(PIN_ADC_MD1, 0);
    gpio_set_level(PIN_ADC_MD0, 0);
}

void setup_i2s(){    
    setup_adc_mode_pins();

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
    i2s_new_channel(&chan_cfg, NULL, &rx_handle);

    i2s_std_config_t std_cfg = {
        .clk_cfg = {
            .sample_rate_hz = 44100,
            .clk_src = I2S_CLK_SRC_DEFAULT,
            .mclk_multiple = I2S_MCLK_MULTIPLE_256,
        },

        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(
            I2S_DATA_BIT_WIDTH_32BIT,
            I2S_SLOT_MODE_STEREO
        ),

        .gpio_cfg = {
            .mclk = PIN_I2S_MCLK,
            .bclk = PIN_I2S_BCK,
            .ws = PIN_I2S_WS,
            .dout = I2S_GPIO_UNUSED,
            .din = PIN_I2S_DATA,
        },
    };

    i2s_channel_init_std_mode(rx_handle, &std_cfg);
    i2s_channel_enable(rx_handle);
}