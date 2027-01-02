idf_component_register(SRCS "controller.c"
    INCLUDE_DIRS "../../../CH340/InsoLink/src"
    PRIV_REQUIRES bt nvs_flash esp_timer esp_driver_gpio esp_driver_i2c)
