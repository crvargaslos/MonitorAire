
#include <stdio.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/uart.h"
#include "driver/gpio.h"

#include "esp_err.h"

#define PMS_UART UART_NUM_2
#define PMS_RX GPIO_NUM_16
#define PMS_TX GPIO_NUM_18

#define BUFFER_SIZE 256

void app_main(void)
{
    const uart_config_t config = {
        .baud_rate = 9600,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT
    };

    ESP_ERROR_CHECK(
        uart_driver_install(PMS_UART, 2048, 0, 0, NULL, 0)
    );

    ESP_ERROR_CHECK(
        uart_param_config(PMS_UART, &config)
    );

    ESP_ERROR_CHECK(
        uart_set_pin(
            PMS_UART,
            PMS_TX,
            PMS_RX,
            UART_PIN_NO_CHANGE,
            UART_PIN_NO_CHANGE
        )
    );

    uint8_t buffer[BUFFER_SIZE];

    printf("\n=== UART PMS3003 RAW ===\n");

    while (1) {

        int n = uart_read_bytes(
            PMS_UART,
            buffer,
            sizeof(buffer),
            pdMS_TO_TICKS(1500)
        );

        if (n > 0) {
            printf("\nBytes recibidos: %d\n", n);

            for (int i = 0; i < n; i++) {
                printf("%02X ", buffer[i]);
            }

            printf("\n");
        } else {
            printf("Sin datos\n");
        }
    }
}
