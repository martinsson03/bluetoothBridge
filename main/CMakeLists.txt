idf_component_register(
    SRCS "bluetoothBridge.c"
    INCLUDE_DIRS "."
    REQUIRES bt nvs_flash
)
