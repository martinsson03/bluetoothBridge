#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <inttypes.h>
#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#include "freertos/ringbuf.h"
#include "driver/gpio.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "esp_system.h"
#include "esp_log.h"

#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_bt_device.h"
#include "esp_gap_bt_api.h"
#include "esp_a2dp_api.h"
#include "esp_avrc_api.h"
#include "sound.h"

#define PIN_MD1 32
#define PIN_MD0 33
#define PIN_FMY 27


char *TAG = "Bluetooth";

static esp_bd_addr_t target_addr = {0xF8, 0x5C, 0x7E, 0x0E, 0xA7, 0xA8};

static bool s_connected = false;
static bool s_connecting = false;

static void connection_task(void *pvParameters) {
    while (1) {
        if (!s_connected && !s_connecting) {
            ESP_LOGI(TAG, "Connection task: Attempting to connect...");
            esp_a2d_source_connect(target_addr);
        }
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

// Callback for a2d events
static void a2d_event_callback(esp_a2d_cb_event_t event, esp_a2d_cb_param_t *param){
    switch (event){
        case ESP_A2D_PROF_STATE_EVT:
            if (param->a2d_prof_stat.init_state == ESP_A2D_INIT_SUCCESS){
                ESP_LOGI(TAG, "A2DP initialized");
            }
            break;

        case ESP_A2D_CONNECTION_STATE_EVT:
            if (param->conn_stat.state == ESP_A2D_CONNECTION_STATE_CONNECTED)
            {
                ESP_LOGI(TAG, "Connected to speaker");
                s_connected = true;
                s_connecting = false;
                esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_START);
            }
            else if (param->conn_stat.state == ESP_A2D_CONNECTION_STATE_DISCONNECTED)
            {
                ESP_LOGW(TAG, "Disconnected. Stopping sample capturing.");
                s_connected = false;
                s_connecting = false;
                stopSampleCapture();
            }
            else if (param->conn_stat.state == ESP_A2D_CONNECTION_STATE_CONNECTING)
            {
                s_connecting = true;
            }
            break;
            
        case ESP_A2D_AUDIO_STATE_EVT:
            if (param->audio_stat.state == ESP_A2D_AUDIO_STATE_STARTED)
            {
                ESP_LOGI(TAG, "Audio streaming started. Starting sample capturing.");
                startSampleCapture();
            }
            break;

        default:
            break;
    }
}

static int32_t a2d_data_callback(uint8_t *data, int32_t len)
{
    if (samplesBufferHandler == NULL)
    {
        memset(data, 0, len);
        return len;
    }

    size_t item_size = 0;
    void *rb_item = xRingbufferReceive(samplesBufferHandler, &item_size, 0);
    if (rb_item == NULL)
    {
        memset(data, 0, len);
        return len;
    }
    
    size_t copy_bytes = (item_size < (size_t)len) ? item_size : (size_t)len;

    memcpy(data, rb_item, copy_bytes);

    vRingbufferReturnItem(samplesBufferHandler, rb_item);

    if (copy_bytes < (size_t)len)
    {
        memset(data + copy_bytes, 0, len - copy_bytes);
    }

    return len;
}

static void avrc_ct_cb(esp_avrc_ct_cb_event_t event, esp_avrc_ct_cb_param_t *param){
    switch (event) {
        case ESP_AVRC_CT_CONNECTION_STATE_EVT:
            if (param->conn_stat.connected) {
                ESP_LOGI("AVRCP", "AVRCP connected, setting volume to maximum");
                esp_avrc_ct_send_set_absolute_volume_cmd(0, 0x3f);
            }
            break;
        default:
            ESP_LOGI("AVRCP", "event = %d", event);
            break;
    }
}

static void gap_callback(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *param){
    switch (event)
    {   
        case ESP_BT_GAP_AUTH_CMPL_EVT:
    
            if (param->auth_cmpl.stat == ESP_BT_STATUS_SUCCESS)
            {
                ESP_LOGI(TAG, "Authenticated");
            }
            else
            {
                ESP_LOGE(TAG, "Authentication failed");
            }
        
            break;
        
        case ESP_BT_GAP_CFM_REQ_EVT:
        
            ESP_LOGI(TAG, "SSP confirmation");
        
            esp_bt_gap_ssp_confirm_reply(
                param->cfm_req.bda,
                true
            );
        
            break;
        
        default:
            break;
    }
}


void init_bluetooth(void){
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_BLE));

    esp_bt_controller_config_t bt_config = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    bt_config.mode = ESP_BT_MODE_CLASSIC_BT;
    bt_config.bt_max_acl_conn = 3;
    bt_config.bt_max_sync_conn = 3;

    ret = esp_bt_controller_init(&bt_config);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "%s initialize controller failed: %s", __func__, esp_err_to_name(ret));
        return;
    }

    ESP_LOGI(TAG, "BT controller status: %d", esp_bt_controller_get_status());

    ret = esp_bt_controller_enable(ESP_BT_MODE_CLASSIC_BT);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "enable controller failed: %s (%d)", esp_err_to_name(ret), ret);
        return;
    }

    esp_bluedroid_config_t bluedroid_cfg = BT_BLUEDROID_INIT_CONFIG_DEFAULT();
    ret = esp_bluedroid_init_with_cfg(&bluedroid_cfg);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "%s initialize bluedroid failed: %s", __func__, esp_err_to_name(ret));
        return;
    }

    ret = esp_bluedroid_enable();
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "%s enable bluedroid failed: %s", __func__, esp_err_to_name(ret));
        return;
    }

    esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE, ESP_BT_GENERAL_DISCOVERABLE);

    esp_bt_io_cap_t iocap = ESP_BT_IO_CAP_NONE;
    esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE, &iocap, sizeof(uint8_t));
    
    esp_avrc_ct_init();
    esp_avrc_ct_register_callback(avrc_ct_cb);

    esp_bt_gap_register_callback(&gap_callback);

    esp_a2d_source_init();
    esp_a2d_register_callback(&a2d_event_callback);
    esp_a2d_source_register_data_callback(a2d_data_callback);
}

// Method for giving the pcm1808 correct configuration via pins. 
void setup_config_pins(void){

}

void app_main(void)
{
    ESP_LOGI("Test", "Running code...\n");
    setup_i2s();
    setup_config_pins();
    init_bluetooth();

    xTaskCreate(connection_task, "connection_task", 2048, NULL, 5, NULL);
}