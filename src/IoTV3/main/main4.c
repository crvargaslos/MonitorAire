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
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"

#include "bmp280.h"
#include "i2cdev.h"
#include "dht.h"
#include "oled.h"

/* ---------------- CONFIGURACION ---------------- */

#define PMS_UART          UART_NUM_2
#define PMS_RX_PIN        GPIO_NUM_16   /* RX2 <- TX del PMS3003 */
#define PMS_TX_PIN        GPIO_NUM_17   /* TX2 -> RX del PMS3003 */
#define PMS_SET_PIN       GPIO_NUM_4

#define MQ7_CHANNEL       ADC_CHANNEL_6 /* GPIO34 */
#define MQ135_CHANNEL     ADC_CHANNEL_7 /* GPIO35 */

/* ---- Calibracion MQ: ajustar con tus mediciones ---- */
#define DIV_R1            10000.0f  /* AO -> GPIO */
#define DIV_R2            20000.0f  /* GPIO -> GND */
#define MQ_VC             5.0f      /* medir en VCC del modulo */

/* Resistencia AO-GND medida en ohm, sin energia y CON el divisor puesto */
#define MQ7_RL            970.0f
#define MQ135_RL          970.0f

/* R0 en ohm. Dejar en 0 para calibrar en aire limpio */
#define MQ7_R0            0.0f
#define MQ135_R0          0.0f

#define MQ7_CLEAN_RATIO   27.5f     /* Rs/R0 en aire limpio (datasheet) */
#define MQ135_CLEAN_RATIO 0.625f    /* Rs/R0 para ~425 ppm de CO2 */
#define MQ_SAMPLES        64

#define I2C_PORT          I2C_NUM_0
#define I2C_SDA_PIN       GPIO_NUM_21
#define I2C_SCL_PIN       GPIO_NUM_22
#define BME_ADDR          BMP280_I2C_ADDRESS_0 /* 0x76 */

#define BME_REG_CTRL_MEAS 0xF4
#define BME_CTRL_EXPECTED 0x6C /* osrs_t y osrs_p en STANDARD (x4) */

#define DHT_PIN           GPIO_NUM_27
#define DHT_PERIOD_MS     2000 /* minimo del DHT22 */

#define UPDATE_MS         500
#define CSV_PERIOD_MS     2000 /* cada cuanto se guarda un dato */
#define PMS_TIMEOUT_MS    3000
#define PMS_BUFFER_SIZE   256
#define PMS_FRAME_SIZE    24

static const char *TAG = "AIR_MONITOR";

static adc_oneshot_unit_handle_t adc1_handle;
static adc_cali_handle_t adc1_cali;
static bmp280_t bme;

static uint8_t pms_buffer[PMS_BUFFER_SIZE];
static size_t pms_buffer_len = 0;

static uint32_t ticks_to_ms(TickType_t ticks)
{
    return (uint32_t)(ticks * portTICK_PERIOD_MS);
}

/* ---------------- PMS3003 ---------------- */

static void pms_init(void)
{
    uart_config_t uart_config = {
        .baud_rate = 9600,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT
    };

    ESP_ERROR_CHECK(uart_driver_install(PMS_UART, 512, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(PMS_UART, &uart_config));
    ESP_ERROR_CHECK(uart_set_pin(PMS_UART, PMS_TX_PIN, PMS_RX_PIN,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    gpio_config_t set_config = {
        .pin_bit_mask = 1ULL << PMS_SET_PIN,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    ESP_ERROR_CHECK(gpio_config(&set_config));
    ESP_ERROR_CHECK(gpio_set_level(PMS_SET_PIN, 1));

    vTaskDelay(pdMS_TO_TICKS(1000));
    uart_flush_input(PMS_UART);

    ESP_LOGI(TAG, "PMS3003 inicializado");
}

static bool pms_read(float *pm1, float *pm25, float *pm10)
{
    uint8_t temp[128];
    size_t available = 0;
    bool new_data = false;

    if (uart_get_buffered_data_len(PMS_UART, &available) == ESP_OK
        && available > 0) {

        size_t to_read = available > sizeof(temp) ? sizeof(temp) : available;
        int n = uart_read_bytes(PMS_UART, temp, to_read, 0);

        if (n > 0) {
            if (pms_buffer_len + (size_t)n > PMS_BUFFER_SIZE)
                pms_buffer_len = 0;

            memcpy(&pms_buffer[pms_buffer_len], temp, n);
            pms_buffer_len += n;
        }
    }

    while (pms_buffer_len >= 2) {

        if (pms_buffer[0] != 0x42 || pms_buffer[1] != 0x4D) {
            memmove(pms_buffer, pms_buffer + 1, --pms_buffer_len);
            continue;
        }

        if (pms_buffer_len < 4)
            break;

        uint16_t frame_length =
            ((uint16_t)pms_buffer[2] << 8) | pms_buffer[3];

        if (frame_length != 20) {
            memmove(pms_buffer, pms_buffer + 1, --pms_buffer_len);
            continue;
        }

        if (pms_buffer_len < PMS_FRAME_SIZE)
            break;

        uint16_t checksum = 0;
        for (int i = 0; i < 22; i++)
            checksum += pms_buffer[i];

        uint16_t received =
            ((uint16_t)pms_buffer[22] << 8) | pms_buffer[23];

        if (checksum != received) {
            memmove(pms_buffer, pms_buffer + 1, --pms_buffer_len);
            continue;
        }

        *pm1  = ((uint16_t)pms_buffer[4] << 8) | pms_buffer[5];
        *pm25 = ((uint16_t)pms_buffer[6] << 8) | pms_buffer[7];
        *pm10 = ((uint16_t)pms_buffer[8] << 8) | pms_buffer[9];
        new_data = true;

        pms_buffer_len -= PMS_FRAME_SIZE;
        memmove(pms_buffer, pms_buffer + PMS_FRAME_SIZE, pms_buffer_len);
    }

    return new_data;
}

/* ---------------- ADC MQ-7 Y MQ135 ---------------- */

static void adc_init(void)
{
    adc_oneshot_unit_init_cfg_t unit_config = {
        .unit_id = ADC_UNIT_1
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit_config, &adc1_handle));

    adc_oneshot_chan_cfg_t channel_config = {
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        .atten = ADC_ATTEN_DB_12
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(
        adc1_handle, MQ7_CHANNEL, &channel_config));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(
        adc1_handle, MQ135_CHANNEL, &channel_config));

    adc_cali_line_fitting_config_t cali_config = {
        .unit_id = ADC_UNIT_1,
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        .default_vref = 1100
    };
    ESP_ERROR_CHECK(adc_cali_create_scheme_line_fitting(&cali_config,
                                                        &adc1_cali));

    ESP_LOGI(TAG, "ADC1 inicializado");
}

/* Promedia y entrega el voltaje calibrado en el pin del ESP32 */
static bool adc_read_sensor(adc_channel_t channel, int *raw, float *voltage)
{
    int sum = 0, sample = 0, mv = 0;

    for (int i = 0; i < MQ_SAMPLES; i++) {
        if (adc_oneshot_read(adc1_handle, channel, &sample) != ESP_OK)
            return false;
        sum += sample;
    }

    *raw = sum / MQ_SAMPLES;

    if (adc_cali_raw_to_voltage(adc1_cali, *raw, &mv) != ESP_OK)
        return false;

    *voltage = mv / 1000.0f;
    return true;
}

/* Campo CSV: queda vacio si el dato no es valido */
static void csv_field(bool valid, float value)
{
    if (valid && !isnan(value))
        printf(",%.2f", value);
    else
        printf(",");
}

static float mq_report(char *out, size_t out_len,
                      const char *name, const char *gas, float v_pin,
                      float rl, float r0, float clean_ratio,
                      float a, float b)
{
    float v_ao = v_pin * (DIV_R1 + DIV_R2) / DIV_R2;

    snprintf(out, out_len, "%s: --", gas);

    if (v_pin < 0.15f || v_pin > 2.45f)
        printf("%-7s | Aviso: %.3f V fuera de la zona precisa del ADC\n",
               name, v_pin);

    if (v_ao <= 0.01f || v_ao >= MQ_VC) {
        printf("%-7s | Voltaje no valido\n", name);
        return NAN;
    }

    float rs = rl * (MQ_VC - v_ao) / v_ao;

    if (r0 <= 0.0f) {
        printf("%-7s | AO: %.3f V | Rs: %.0f ohm | R0 sugerido: %.0f ohm\n",
               name, v_ao, rs, rs / clean_ratio);
        snprintf(out, out_len, "%s R0: %.0f", name, rs / clean_ratio);
        return NAN;
    }

    float ratio = rs / r0;
    printf("%-7s | AO: %.3f V | Rs/R0: %.2f | %s aprox: %.1f ppm\n",
           name, v_ao, ratio, gas, a * powf(ratio, b));
    float ppm = a * powf(ratio, b);
    snprintf(out, out_len, "%s: %.1f PPM", gas, ppm);
    return ppm;
}

/* ---------------- BME280 (MODO FORZADO) ---------------- */

static bool bme_configure(void)
{
    bmp280_params_t params;
    bmp280_init_default_params(&params);

    params.mode = BMP280_MODE_FORCED;
    params.filter = BMP280_FILTER_OFF;
    params.oversampling_temperature = BMP280_STANDARD;
    params.oversampling_pressure = BMP280_STANDARD;
    params.oversampling_humidity = BMP280_STANDARD;

    esp_err_t err = bmp280_init(&bme, &params);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error inicializando BME280: %s", esp_err_to_name(err));
        return false;
    }

    ESP_LOGI(TAG, "Sensor ID: 0x%02X", bme.id);
    if (bme.id != BME280_CHIP_ID)
        ESP_LOGW(TAG, "No es un BME280: no habra humedad");

    return true;
}

static bool bme_init_sensor(void)
{
    memset(&bme, 0, sizeof(bme));

    ESP_ERROR_CHECK(i2cdev_init());

    esp_err_t err = bmp280_init_desc(&bme, BME_ADDR, I2C_PORT,
                                     I2C_SDA_PIN, I2C_SCL_PIN);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error descriptor BME280: %s", esp_err_to_name(err));
        return false;
    }

    return bme_configure();
}

static bool bme_read_sensor(float *temperature, float *humidity,
                            float *pressure)
{
    uint8_t ctrl = 0;

    /* Si el sensor se reinicio, pierde la configuracion */
    esp_err_t err = i2c_dev_read_reg(&bme.i2c_dev, BME_REG_CTRL_MEAS,
                                     &ctrl, 1);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "BME280 no responde: %s", esp_err_to_name(err));
        return false;
    }

    if ((ctrl & 0xFC) != BME_CTRL_EXPECTED) {
        ESP_LOGW(TAG, "BME280 perdio configuracion (0xF4=0x%02X). "
                      "Revisar alimentacion. Reconfigurando...", ctrl);
        if (!bme_configure())
            return false;
    }

    /* Disparar una medicion nueva */
    err = bmp280_force_measurement(&bme);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error al disparar medicion: %s", esp_err_to_name(err));
        return false;
    }

    bool busy = true;
    for (int i = 0; i < 10 && busy; i++) {
        vTaskDelay(pdMS_TO_TICKS(50));
        if (bmp280_is_measuring(&bme, &busy) != ESP_OK)
            return false;
    }

    if (busy) {
        ESP_LOGE(TAG, "Tiempo de medicion agotado");
        return false;
    }

    err = bmp280_read_float(&bme, temperature, pressure, humidity);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error leyendo BME280: %s", esp_err_to_name(err));
        return false;
    }

    return true;
}

/* ---------------- APLICACION ---------------- */

void app_main(void)
{
    ESP_LOGI(TAG, "Monitor de calidad del aire iniciado");

    pms_init();
    adc_init();

    if (!bme_init_sensor())
        ESP_LOGE(TAG, "BME280 no inicializado, se reintentara");

    float pm1 = 0, pm25 = 0, pm10 = 0;
    float mq7_v = 0, mq135_v = 0;
    float bme_t = 0, bme_h = 0, bme_p = 0;
    int mq7_raw = 0, mq135_raw = 0;

    /* Despues de bme_init_sensor(): comparten el bus I2C */
    esp_err_t oled_err = oled_init(I2C_PORT, I2C_SDA_PIN, I2C_SCL_PIN);
    bool oled_ok = (oled_err == ESP_OK);
    if (!oled_ok)
        ESP_LOGE(TAG, "Error OLED: %s", esp_err_to_name(oled_err));

    float dht_t = 0, dht_h = 0;
    bool dht_valid = false;

    gpio_set_pull_mode(DHT_PIN, GPIO_PULLUP_ONLY);
    vTaskDelay(pdMS_TO_TICKS(DHT_PERIOD_MS)); /* estabilizacion inicial */
    TickType_t dht_last = xTaskGetTickCount() - pdMS_TO_TICKS(DHT_PERIOD_MS);

    bool pms_received = false;
    TickType_t pms_last = 0;

    TickType_t previous_cycle = xTaskGetTickCount();
    TickType_t last_wake = previous_cycle;

    TickType_t csv_last = xTaskGetTickCount();

    printf("CSV,tiempo_s,pm1,pm25,pm10,mq7_v,co_ppm,mq135_v,co2eq_ppm,"
           "bme_t,bme_h,bme_hpa,dht_t,dht_h\n");

    while (1)
    {
        TickType_t cycle_start = xTaskGetTickCount();
        uint32_t interval_ms = ticks_to_ms(cycle_start - previous_cycle);
        previous_cycle = cycle_start;

        TickType_t t0;

        t0 = xTaskGetTickCount();
        if (pms_read(&pm1, &pm25, &pm10)) {
            pms_received = true;
            pms_last = xTaskGetTickCount();
        }
        uint32_t pms_time = ticks_to_ms(xTaskGetTickCount() - t0);

        t0 = xTaskGetTickCount();
        bool mq7_ok = adc_read_sensor(MQ7_CHANNEL, &mq7_raw, &mq7_v);
        uint32_t mq7_time = ticks_to_ms(xTaskGetTickCount() - t0);

        t0 = xTaskGetTickCount();
        bool mq135_ok = adc_read_sensor(MQ135_CHANNEL, &mq135_raw, &mq135_v);
        uint32_t mq135_time = ticks_to_ms(xTaskGetTickCount() - t0);

        t0 = xTaskGetTickCount();
        bool bme_valid = bme_read_sensor(&bme_t, &bme_h, &bme_p);
        uint32_t bme_time = ticks_to_ms(xTaskGetTickCount() - t0);

        /* DHT22: se lee cada 2 s; entre lecturas se conserva el dato */
        t0 = xTaskGetTickCount();
        if (t0 - dht_last >= pdMS_TO_TICKS(DHT_PERIOD_MS)) {
            dht_last = t0;
            esp_err_t err = dht_read_float_data(DHT_TYPE_AM2301, DHT_PIN,
                                                &dht_h, &dht_t);
            dht_valid = (err == ESP_OK);
            if (!dht_valid)
                ESP_LOGW(TAG, "Error DHT22: %s", esp_err_to_name(err));
        }
        uint32_t dht_time = ticks_to_ms(xTaskGetTickCount() - t0);

        uint32_t acquisition_ms =
            ticks_to_ms(xTaskGetTickCount() - cycle_start);

        bool pms_valid = pms_received &&
            ticks_to_ms(xTaskGetTickCount() - pms_last) < PMS_TIMEOUT_MS;

        printf("\n========== CALIDAD DEL AIRE ==========\n");
        printf("Ciclo anterior: %lu ms\n", (unsigned long)interval_ms);

        if (pms_valid)
            printf("PMS3003 | PM1: %.0f | PM2.5: %.0f | PM10: %.0f ug/m3\n",
                   pm1, pm25, pm10);
        else
            printf("PMS3003 | Sin tramas recientes\n");

        char mq7_text[22] = "CO: ERROR";
        char mq135_text[22] = "CO2 EQ: ERROR";

        float co_ppm = NAN, co2_ppm = NAN;

        if (mq7_ok)
            co_ppm = mq_report(mq7_text, sizeof(mq7_text), "MQ-7", "CO", mq7_v, MQ7_RL, MQ7_R0,
                      MQ7_CLEAN_RATIO, 99.042f, -1.518f);
        else
            printf("MQ-7    | ERROR ADC\n");

        if (mq135_ok)
            co2_ppm = mq_report(mq135_text, sizeof(mq135_text), "MQ135", "CO2 EQ", mq135_v, MQ135_RL, MQ135_R0,
                      MQ135_CLEAN_RATIO, 110.47f, -2.862f);
        else
            printf("MQ135   | ERROR ADC\n");

        if (bme_valid)
            printf("BME280  | T: %.2f C | H: %.2f %% | P: %.2f hPa\n",
                   bme_t, bme_h, bme_p / 100.0f);
        else
            printf("BME280  | ERROR DE LECTURA\n");

        if (dht_valid)
            printf("DHT22   | T: %.1f C | H: %.1f %%\n", dht_t, dht_h);
        else
            printf("DHT22   | Sin lectura valida\n");

        /* ---- Pantalla OLED ---- */
        if (oled_ok) {
            char line[32];
            oled_clear();

            if (pms_valid) {
                snprintf(line, sizeof(line), "PM1:%.0f PM2.5:%.0f", pm1, pm25);
                oled_print(0, line);
                snprintf(line, sizeof(line), "PM10:%.0f UG/M3", pm10);
                oled_print(1, line);
            } else {
                oled_print(0, "PMS3003: SIN DATOS");
            }

            if (bme_valid) {
                snprintf(line, sizeof(line), "BME %.1fC %.1f%%", bme_t, bme_h);
                oled_print(2, line);
                snprintf(line, sizeof(line), "P: %.1f HPA", bme_p / 100.0f);
                oled_print(3, line);
            } else {
                oled_print(2, "BME280: ERROR");
            }

            if (dht_valid) {
                snprintf(line, sizeof(line), "DHT %.1fC %.1f%%", dht_t, dht_h);
                oled_print(4, line);
            } else {
                oled_print(4, "DHT22: SIN DATOS");
            }

            oled_print(6, mq7_text);
            oled_print(7, mq135_text);

            esp_err_t err = oled_update();
            if (err != ESP_OK)
                ESP_LOGW(TAG, "Error OLED: %s", esp_err_to_name(err));
        }

        /* ---- Registro CSV por serial ---- */
        TickType_t now = xTaskGetTickCount();
        if (now - csv_last >= pdMS_TO_TICKS(CSV_PERIOD_MS)) {
            csv_last = now;
            printf("CSV,%.1f", ticks_to_ms(now) / 1000.0f);
            csv_field(pms_valid, pm1);
            csv_field(pms_valid, pm25);
            csv_field(pms_valid, pm10);
            csv_field(mq7_ok, mq7_v);
            csv_field(mq7_ok, co_ppm);
            csv_field(mq135_ok, mq135_v);
            csv_field(mq135_ok, co2_ppm);
            csv_field(bme_valid, bme_t);
            csv_field(bme_valid, bme_h);
            csv_field(bme_valid, bme_p / 100.0f);
            csv_field(dht_valid, dht_t);
            csv_field(dht_valid, dht_h);
            printf("\n");
        }

        printf("--- Tiempos (ms) | PMS: %lu | MQ7: %lu | MQ135: %lu | "
               "BME: %lu | DHT: %lu | Total: %lu\n",
               (unsigned long)pms_time, (unsigned long)mq7_time,
               (unsigned long)mq135_time, (unsigned long)bme_time,
               (unsigned long)dht_time,
               (unsigned long)acquisition_ms);

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(UPDATE_MS));
    }
}