idf_component_register(
    SRCS "main1.c" "oled.h" "ai_model.cpp" "model.h"
    INCLUDE_DIRS "."
    REQUIRES
        esp_driver_uart
        esp_driver_gpio
        esp_driver_i2c
        esp_driver_ledc
        esp_timer
        esp_adc
        esp_wifi
        esp_event
        esp_netif
        nvs_flash
        mqtt
        dht
        bmp280
        i2cdev
)