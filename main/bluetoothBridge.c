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

char* TAG = "Bluetooth";

// Callback for a2d
static void a2d_callback(esp_a2d_cb_event_t event, esp_a2d_cb_param_t *param)
{
    switch (event) {

        case ESP_A2D_CONNECTION_STATE_EVT:
            ESP_LOGI(TAG, "Connection state changed");
            break;

        case ESP_A2D_AUDIO_STATE_EVT:
            ESP_LOGI(TAG, "Audio state changed");
            break;

        case ESP_A2D_PROF_STATE_EVT:
            ESP_LOGI(TAG, "A2DP profile state changed");
            break;

        default:
            ESP_LOGI(TAG, "Other A2DP event: %d", event);
            break;
    }
}

// Callback for param
static void gap_callback(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *param){

}
void init_bluetooth(void){
  esp_err_t ret = nvs_flash_init();
  if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
      ESP_ERROR_CHECK(nvs_flash_erase());
      ret = nvs_flash_init();
  }
  ESP_ERROR_CHECK(ret);

  ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_BLE));

  esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
  if (esp_bt_controller_init(&bt_cfg) != ESP_OK) {
      ESP_LOGE(TAG, "%s initialize controller failed", __func__);
      return;
  }
  if (esp_bt_controller_enable(ESP_BT_MODE_CLASSIC_BT) != ESP_OK) {
      ESP_LOGE(TAG, "%s enable controller failed", __func__);
      return;
  }

  esp_bluedroid_config_t bluedroid_cfg = BT_BLUEDROID_INIT_CONFIG_DEFAULT();
  if ((ret = esp_bluedroid_init_with_cfg(&bluedroid_cfg)) != ESP_OK) {
      ESP_LOGE(TAG, "%s initialize bluedroid failed: %s", __func__, esp_err_to_name(ret));
      return;
  }

  if (esp_bluedroid_enable() != ESP_OK) {
      ESP_LOGE(TAG, "%s enable bluedroid failed", __func__);
      return;
  }

  esp_bt_pin_type_t pin_type = ESP_BT_PIN_TYPE_VARIABLE;
  esp_bt_pin_code_t pin_code = {0};

  esp_bluedroid_enable();
  
  esp_bt_gap_set_pin(pin_type, 0, pin_code);
  esp_bt_gap_register_callback(&gap_callback);
  esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE, ESP_BT_GENERAL_DISCOVERABLE);

  esp_a2d_source_init();
  esp_a2d_register_callback(&a2d_callback);
}

void app_main(void)
{
  ESP_LOGI("Test", "Running code...\n");
}
