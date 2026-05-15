idf_component_register(
    SRCS "sound.c" "bluetoothBridge.c" "sound.c"
    INCLUDE_DIRS "."
    REQUIRES bt nvs_flash esp_driver_i2s esp_driver_gpio esp_driver_ledc
)
