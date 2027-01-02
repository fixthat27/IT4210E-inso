set(feedback "../../arduino/Bridge/src")
idf_component_register(SRCS "bridge.c" "${feedback}/Feedback.c" "${feedback}/Display.c"
    INCLUDE_DIRS "../../../CH340/InsoLink/src" "${feedback}"
    PRIV_REQUIRES bt nvs_flash esp_timer esp_driver_uart esp_driver_i2c
                  esp_driver_i2s esp_driver_ledc esp_driver_gpio esp_partition)
