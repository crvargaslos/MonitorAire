
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_err.h"
#include "esp_log.h"

#include "driver/gpio.h"
#include "driver/uart.h"

#include "bmp280.h"
#include "i2cdev.h"
#include "dht.h"
#include "oled.h"

/* =====================================================
   CONFIGURACION DE PINES
   ESP32 CLASICO - ESP32 WROOM-32
   ===================================================== */

/* PMS3003 */
#define PMS_UART          UART_NUM_2
#define PMS_RX_PIN        GPIO_NUM_16
#define PMS_TX_PIN        GPIO_NUM_18
#define PMS_SET_PIN       GPIO_NUM_4

/* BME280 y OLED */
#define I2C_PORT          I2C_NUM_0
#define I2C_SDA_PIN       GPIO_NUM_21
#define I2C_SCL_PIN       GPIO_NUM_22
#define BME_ADDR          BMP280_I2C_ADDRESS_0

/* DHT22 */
#define DHT_PIN           GPIO_NUM_26
#define DHT_PERIOD_MS     2000

/* Adquisicion */
#define CSV_PERIOD_MS     2000
#define PMS_TIMEOUT_MS    3000

#define PMS_BUFFER_SIZE   256
#define PMS_FRAME_SIZE    24

/* =====================================================
   VARIABLES GLOBALES
   ===================================================== */

static bmp280_t bme;

static uint8_t pms_buffer[PMS_BUFFER_SIZE];
static size_t pms_buffer_len = 0;

/* =====================================================
   CONVERSION DE TICKS A MILISEGUNDOS
   ===================================================== */

static uint32_t ticks_to_ms(TickType_t ticks)
{
    return (uint32_t)(ticks * portTICK_PERIOD_MS);
}

/* =====================================================
   INICIALIZACION PMS3003
   ===================================================== */

static esp_err_t pms_init(void)
{
    uart_config_t uart_config = {
        .baud_rate = 9600,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT
    };

    esp_err_t err;

    err = uart_driver_install(PMS_UART, 512, 0, 0, NULL, 0);
    if (err != ESP_OK)
        return err;

    err = uart_param_config(PMS_UART, &uart_config);
    if (err != ESP_OK)
        return err;

    err = uart_set_pin(
        PMS_UART,
        PMS_TX_PIN,
        PMS_RX_PIN,
        UART_PIN_NO_CHANGE,
        UART_PIN_NO_CHANGE
    );

    if (err != ESP_OK)
        return err;

    gpio_config_t set_config = {
        .pin_bit_mask = 1ULL << PMS_SET_PIN,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    err = gpio_config(&set_config);
    if (err != ESP_OK)
        return err;

    gpio_set_level(PMS_SET_PIN, 1);

    vTaskDelay(pdMS_TO_TICKS(1000));

    uart_flush_input(PMS_UART);

    return ESP_OK;
}

/* =====================================================
   LECTURA PMS3003
   ===================================================== */

static bool pms_read(float *pm1, float *pm25, float *pm10)
{
    uint8_t temp[128];
    size_t available = 0;
    bool new_data = false;

    if (uart_get_buffered_data_len(PMS_UART, &available) == ESP_OK
        && available > 0) {

        size_t to_read = available > sizeof(temp)
                         ? sizeof(temp)
                         : available;

        int n = uart_read_bytes(PMS_UART, temp, to_read, 0);

        if (n > 0) {

            if (pms_buffer_len + (size_t)n > PMS_BUFFER_SIZE)
                pms_buffer_len = 0;

            memcpy(&pms_buffer[pms_buffer_len], temp, n);
            pms_buffer_len += n;
        }
    }

    while (pms_buffer_len >= 2) {

        if (pms_buffer[0] != 0x42 ||
            pms_buffer[1] != 0x4D) {

            memmove(
                pms_buffer,
                pms_buffer + 1,
                --pms_buffer_len
            );

            continue;
        }

        if (pms_buffer_len < 4)
            break;

        uint16_t frame_length =
            ((uint16_t)pms_buffer[2] << 8) |
            pms_buffer[3];

        if (frame_length != 20) {

            memmove(
                pms_buffer,
                pms_buffer + 1,
                --pms_buffer_len
            );

            continue;
        }

        if (pms_buffer_len < PMS_FRAME_SIZE)
            break;

        uint16_t checksum = 0;

        for (int i = 0; i < 22; i++)
            checksum += pms_buffer[i];

        uint16_t received =
            ((uint16_t)pms_buffer[22] << 8) |
            pms_buffer[23];

        if (checksum != received) {

            memmove(
                pms_buffer,
                pms_buffer + 1,
                --pms_buffer_len
            );

            continue;
        }

        *pm1 = ((uint16_t)pms_buffer[4] << 8) |
                pms_buffer[5];

        *pm25 = ((uint16_t)pms_buffer[6] << 8) |
                 pms_buffer[7];

        *pm10 = ((uint16_t)pms_buffer[8] << 8) |
                 pms_buffer[9];

        new_data = true;

        pms_buffer_len -= PMS_FRAME_SIZE;

        memmove(
            pms_buffer,
            pms_buffer + PMS_FRAME_SIZE,
            pms_buffer_len
        );
    }

    return new_data;
}

/* =====================================================
   INICIALIZACION BME280
   ===================================================== */

static bool bme_init_sensor(void)
{
    memset(&bme, 0, sizeof(bme));

    if (i2cdev_init() != ESP_OK)
        return false;

    esp_err_t err = bmp280_init_desc(
        &bme,
        BME_ADDR,
        I2C_PORT,
        I2C_SDA_PIN,
        I2C_SCL_PIN
    );

    if (err != ESP_OK)
        return false;

    bmp280_params_t params;

    bmp280_init_default_params(&params);

    params.mode = BMP280_MODE_FORCED;
    params.filter = BMP280_FILTER_OFF;

    params.oversampling_temperature = BMP280_STANDARD;
    params.oversampling_pressure = BMP280_STANDARD;
    params.oversampling_humidity = BMP280_STANDARD;

    err = bmp280_init(&bme, &params);

    return (err == ESP_OK);
}

/* =====================================================
   LECTURA BME280
   ===================================================== */

static bool bme_read_sensor(
    float *temperature,
    float *humidity,
    float *pressure
)
{
    esp_err_t err = bmp280_force_measurement(&bme);

    if (err != ESP_OK)
        return false;

    bool busy = true;

    for (int i = 0; i < 10 && busy; i++) {

        vTaskDelay(pdMS_TO_TICKS(50));

        err = bmp280_is_measuring(&bme, &busy);

        if (err != ESP_OK)
            return false;
    }

    if (busy)
        return false;

    err = bmp280_read_float(
        &bme,
        temperature,
        pressure,
        humidity
    );

    return (err == ESP_OK);
}

/* =====================================================
   LECTURA DHT22
   ===================================================== */

static bool dht_read_sensor(float *temperature, float *humidity)
{
    float temp = 0;
    float hum = 0;

    esp_err_t err = dht_read_float_data(
        DHT_TYPE_AM2301,
        DHT_PIN,
        &hum,
        &temp
    );

    if (err != ESP_OK)
        return false;

    if (!isfinite(temp) || !isfinite(hum))
        return false;

    *temperature = temp;
    *humidity = hum;

    return true;
}

/* =====================================================
   FORMATO CSV
   ===================================================== */

static void csv_field(bool valid, float value)
{
    if (valid && isfinite(value))
        printf(",%.2f", value);
    else
        printf(",");
}

/* =====================================================
   APLICACION PRINCIPAL
   ===================================================== */

void app_main(void)
{
    /* Desactivar mensajes de registro de la aplicacion */
    esp_log_level_set("*", ESP_LOG_NONE);

    /* Inicializacion */
    if (pms_init() != ESP_OK)
        return;

    bool bme_available = bme_init_sensor();

    esp_err_t oled_err = oled_init(
        I2C_PORT,
        I2C_SDA_PIN,
        I2C_SCL_PIN
    );

    bool oled_available = (oled_err == ESP_OK);

    /* Variables PMS3003 */
    float pm1 = 0;
    float pm25 = 0;
    float pm10 = 0;

    bool pms_received = false;
    TickType_t pms_last = 0;

    /* Variables BME280 */
    float bme_t = 0;
    float bme_h = 0;
    float bme_p = 0;

    bool bme_valid = false;

    /* Variables DHT22 */
    float dht_t = 0;
    float dht_h = 0;

    bool dht_valid = false;

    /* Temporizadores */
    TickType_t start_time = xTaskGetTickCount();

    TickType_t dht_last =
        start_time - pdMS_TO_TICKS(DHT_PERIOD_MS);

    TickType_t last_wake = start_time;

    /* Configuracion del pin DHT22 */
    gpio_set_pull_mode(DHT_PIN, GPIO_PULLUP_ONLY);

    /* Esperar estabilizacion inicial */
    vTaskDelay(pdMS_TO_TICKS(DHT_PERIOD_MS));

    /*
       ENCABEZADO CSV
       Solo se imprime una vez.
    */

    printf(
        "tiempo_s,PM1_ug_m3,PM25_ug_m3,PM10_ug_m3,"
        "BME_temp_C,BME_hum_pct,BME_pres_hPa,"
        "DHT_temp_C,DHT_hum_pct\n"
    );

    fflush(stdout);

    while (1) {

        TickType_t now = xTaskGetTickCount();

        /* ---------------------------------------------
           PMS3003
           --------------------------------------------- */

        if (pms_read(&pm1, &pm25, &pm10)) {

            pms_received = true;
            pms_last = xTaskGetTickCount();
        }

        bool pms_valid = pms_received &&
            ticks_to_ms(
                xTaskGetTickCount() - pms_last
            ) < PMS_TIMEOUT_MS;

        /* ---------------------------------------------
           BME280
           --------------------------------------------- */

        if (bme_available) {

            bme_valid = bme_read_sensor(
                &bme_t,
                &bme_h,
                &bme_p
            );
        }

        /* ---------------------------------------------
           DHT22
           --------------------------------------------- */

        now = xTaskGetTickCount();

        if (
            now - dht_last >=
            pdMS_TO_TICKS(DHT_PERIOD_MS)
        ) {

            dht_last = now;

            dht_valid = dht_read_sensor(
                &dht_t,
                &dht_h
            );
        }

        /* ---------------------------------------------
           TIEMPO DE ADQUISICION
           --------------------------------------------- */

        now = xTaskGetTickCount();

        float elapsed_seconds =
            ticks_to_ms(now - start_time) / 1000.0f;

        /* ---------------------------------------------
           ACTUALIZACION OLED
           --------------------------------------------- */

        if (oled_available) {

            char line[32];

            oled_clear();

            if (pms_valid) {

                snprintf(
                    line,
                    sizeof(line),
                    "PM1:%.0f PM2.5:%.0f",
                    pm1,
                    pm25
                );

                oled_print(0, line);

                snprintf(
                    line,
                    sizeof(line),
                    "PM10:%.0f UG/M3",
                    pm10
                );

                oled_print(1, line);

            } else {

                oled_print(0, "PMS3003: SIN DATOS");
            }

            if (bme_valid) {

                snprintf(
                    line,
                    sizeof(line),
                    "BME %.1fC %.1f%%",
                    bme_t,
                    bme_h
                );

                oled_print(2, line);

                snprintf(
                    line,
                    sizeof(line),
                    "P: %.1f HPA",
                    bme_p / 100.0f
                );

                oled_print(3, line);

            } else {

                oled_print(2, "BME280: ERROR");
            }

            if (dht_valid) {

                snprintf(
                    line,
                    sizeof(line),
                    "DHT %.1fC %.1f%%",
                    dht_t,
                    dht_h
                );

                oled_print(4, line);

            } else {

                oled_print(4, "DHT22: SIN DATOS");
            }

            oled_update();
        }

        /* ---------------------------------------------
           ENVIO DE DATOS CSV
           --------------------------------------------- */

        printf("%.2f", elapsed_seconds);

        /* PMS3003 */
        csv_field(pms_valid, pm1);
        csv_field(pms_valid, pm25);
        csv_field(pms_valid, pm10);

        /* BME280 */
        csv_field(bme_valid, bme_t);
        csv_field(bme_valid, bme_h);
        csv_field(bme_valid, bme_p / 100.0f);

        /* DHT22 */
        csv_field(dht_valid, dht_t);
        csv_field(dht_valid, dht_h);

        printf("\n");

        fflush(stdout);

        /* ---------------------------------------------
           PERIODO DE ADQUISICION
           --------------------------------------------- */

        vTaskDelayUntil(
            &last_wake,
            pdMS_TO_TICKS(CSV_PERIOD_MS)
        );
    }
}
