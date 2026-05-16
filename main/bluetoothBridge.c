#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <inttypes.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"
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

char *TAG = "Bluetooth";
static esp_bd_addr_t target_addr = {0xAA, 0xBB, 0xCC, 0x11, 0x22, 0x33};

// Callback for a2d events
static void a2d_event_callback(esp_a2d_cb_event_t event, esp_a2d_cb_param_t *param)
{
    switch (event)
    {

        case ESP_A2D_CONNECTION_STATE_EVT:

            if (param->conn_stat.state == ESP_A2D_CONNECTION_STATE_DISCONNECTED)
            {
                ESP_LOGW(TAG, "Reconnecting...");
                vTaskDelay(pdMS_TO_TICKS(2000));
                esp_a2d_source_connect(target_addr);
            }
            break;

        default:
            break;
    }
}

static int32_t a2d_data_callback(uint8_t *data, int32_t len)
{
    return 0;
}

static void gap_callback(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *param)
{
    ESP_LOGI(TAG, "Gap callback called...\n");
}

void init_bluetooth(void)
{
    //setup_i2s();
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

    esp_bt_gap_register_callback(&gap_callback);

    esp_a2d_source_init();
    esp_a2d_register_callback(&a2d_event_callback);
    esp_a2d_source_register_data_callback(a2d_data_callback);
}

void app_main(void)
{
    ESP_LOGI("Test", "Running code...\n");
    init_bluetooth();
}