idf_component_register(
    SRCS "zigbee.cpp" "led.cpp" "buttons.cpp" "servomotor.cpp" "main.cpp" "pers_mem.cpp"
    INCLUDE_DIRS "."
    REQUIRES espressif__esp-zigbee-lib
    PRIV_REQUIRES nvs_flash esp_driver_gpio ieee802154
)