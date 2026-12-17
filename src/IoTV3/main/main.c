#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <inttypes.h>
#include <stdlib.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include "esp_err.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "mqtt_client.h"
#include "cJSON.h"

#include "driver/gpio.h"
#include "driver/uart.h"
#include "driver/ledc.h"

#include "bmp280.h"
#include "i2cdev.h"
#include "dht.h"
#include "oled.h"

/* ============================================================
 * CONFIGURACION GENERAL - ESP32-S3
 * ============================================================ */

/* Wi-Fi: punto de acceso creado por la Radxa */
#define WIFI_SSID              "RadxaEmbebidos"
#define WIFI_PASSWORD          "wifiembebidos"

/* MQTT: IP de la interfaz de punto de acceso de la Radxa */
#define MQTT_BROKER_URI        "mqtt://10.42.0.1:1883"
#define MQTT_USERNAME          "airmonitor"
/* Reemplazar por la misma contraseña configurada en Mosquitto */
#define MQTT_PASSWORD          "embebidos"
#define MQTT_TOPIC             "airquality/esp32s3/data"
#define DEVICE_ID              "ESP32S3_AIR_01"

/* Periodo de adquisición y publicación */
#define SAMPLE_PERIOD_MS       2000
#define PMS_TIMEOUT_MS         6000

/* ============================================================
 * PINOUT CONFIRMADO ESP32-S3
 * ============================================================ */

/* PMS3003: TX del ESP -> RX del sensor; RX del ESP <- TX sensor */
#define PMS_UART               UART_NUM_2
#define PMS_RX_PIN             GPIO_NUM_17
#define PMS_TX_PIN             GPIO_NUM_18
#define PMS_SET_PIN            GPIO_NUM_4

/* BME280 + OLED: bus I2C compartido */
#define I2C_PORT               I2C_NUM_0
#define I2C_SDA_PIN            GPIO_NUM_9
#define I2C_SCL_PIN            GPIO_NUM_13
#define BME_ADDR               BMP280_I2C_ADDRESS_0

/* DHT22 */
#define DHT_PIN                GPIO_NUM_21

/* Buzzer pasivo conectado a GPIO10, alimentado a 3.3 V */
#define BUZZER_PIN             GPIO_NUM_10
#define BUZZER_FREQUENCY_HZ    2500
#define BUZZER_DUTY            512
#define BUZZER_TIMER           LEDC_TIMER_0
#define BUZZER_CHANNEL         LEDC_CHANNEL_0

/*
 * Umbral de alarma PM2.5 en ug/m3.
 * Cero deshabilita la alarma hasta que se defina un criterio.
 * No se fija un umbral sanitario automáticamente porque la
 * medición instantánea no equivale a una media de exposición.
 */
#define PM25_ALARM_ENABLED     0
#define PM25_ALARM_THRESHOLD   35.0f

/* PMS3003 */
#define PMS_BUFFER_SIZE        256
#define PMS_FRAME_SIZE         24

/* ============================================================
 * VARIABLES GLOBALES
 * ============================================================ */

static const char *TAG = "AIR_MONITOR";

static bmp280_t bme;
static bool bme_initialized = false;
static bool oled_available = false;
static bool mqtt_started = false;
static bool mqtt_connected = false;

static esp_mqtt_client_handle_t mqtt_client = NULL;
static EventGroupHandle_t wifi_event_group;
#define WIFI_CONNECTED_BIT BIT0

static uint8_t pms_buffer[PMS_BUFFER_SIZE];
static size_t pms_buffer_len = 0;
static uint32_t message_sequence = 0;

/* ============================================================
 * PMS3003 - UART2
 * ============================================================ */

static esp_err_t pms_init(void)
{
    const uart_config_t uart_config = {
        .baud_rate = 9600,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT
    };

    esp_err_t err = uart_driver_install(PMS_UART, 1024, 0, 0, NULL, 0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }

    ESP_RETURN_ON_ERROR(uart_param_config(PMS_UART, &uart_config), TAG,
                        "Error configurando UART del PMS3003");

    ESP_RETURN_ON_ERROR(
        uart_set_pin(PMS_UART, PMS_TX_PIN, PMS_RX_PIN,
                     UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE),
        TAG, "Error asignando pines UART del PMS3003"
    );

    const gpio_config_t set_config = {
        .pin_bit_mask = 1ULL << PMS_SET_PIN,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };

    ESP_RETURN_ON_ERROR(gpio_config(&set_config), TAG,
                        "Error configurando pin SET del PMS3003");

    /* HIGH mantiene el PMS3003 en funcionamiento normal */
    ESP_RETURN_ON_ERROR(gpio_set_level(PMS_SET_PIN, 1), TAG,
                        "Error configurando SET del PMS3003");

    vTaskDelay(pdMS_TO_TICKS(1000));
    uart_flush_input(PMS_UART);
    pms_buffer_len = 0;

    ESP_LOGI(TAG, "PMS3003 listo: UART2 RX=%d TX=%d",
             PMS_RX_PIN, PMS_TX_PIN);
    return ESP_OK;
}

static bool pms_read(float *pm1, float *pm25, float *pm10)
{
    uint8_t temp[128];
    size_t available = 0;

    if (uart_get_buffered_data_len(PMS_UART, &available) == ESP_OK &&
        available > 0) {

        size_t to_read = available > sizeof(temp) ? sizeof(temp) : available;
        int n = uart_read_bytes(PMS_UART, temp, to_read, 0);

        if (n > 0) {
            if (pms_buffer_len + (size_t)n > PMS_BUFFER_SIZE) {
                pms_buffer_len = 0;
            }

            memcpy(&pms_buffer[pms_buffer_len], temp, (size_t)n);
            pms_buffer_len += (size_t)n;
        }
    }

    while (pms_buffer_len >= 2) {
        if (pms_buffer[0] != 0x42 || pms_buffer[1] != 0x4D) {
            memmove(pms_buffer, pms_buffer + 1, --pms_buffer_len);
            continue;
        }

        if (pms_buffer_len < 4) {
            break;
        }

        uint16_t frame_length =
            ((uint16_t)pms_buffer[2] << 8) | pms_buffer[3];

        if (frame_length != 20) {
            memmove(pms_buffer, pms_buffer + 1, --pms_buffer_len);
            continue;
        }

        if (pms_buffer_len < PMS_FRAME_SIZE) {
            break;
        }

        uint16_t checksum = 0;
        for (int i = 0; i < 22; i++) {
            checksum += pms_buffer[i];
        }

        uint16_t received =
            ((uint16_t)pms_buffer[22] << 8) | pms_buffer[23];

        if (checksum != received) {
            ESP_LOGW(TAG, "Checksum PMS incorrecto: calc=%04X rx=%04X",
                     checksum, received);
            memmove(pms_buffer, pms_buffer + 1, --pms_buffer_len);
            continue;
        }

        /*
         * Concentraciones ambientales del PMS3003:
         * bytes 10-11: PM1.0
         * bytes 12-13: PM2.5
         * bytes 14-15: PM10
         *
         * Los bytes 4-9 corresponden al conjunto CF=1 y no se
         * utilizan para las lecturas ambientales del monitor.
         */
        uint16_t pm1_cf1 =
            ((uint16_t)pms_buffer[4] << 8) | pms_buffer[5];
        uint16_t pm25_cf1 =
            ((uint16_t)pms_buffer[6] << 8) | pms_buffer[7];
        uint16_t pm10_cf1 =
            ((uint16_t)pms_buffer[8] << 8) | pms_buffer[9];

        uint16_t pm1_atm =
            ((uint16_t)pms_buffer[10] << 8) | pms_buffer[11];
        uint16_t pm25_atm =
            ((uint16_t)pms_buffer[12] << 8) | pms_buffer[13];
        uint16_t pm10_atm =
            ((uint16_t)pms_buffer[14] << 8) | pms_buffer[15];

        *pm1 = (float)pm1_atm;
        *pm25 = (float)pm25_atm;
        *pm10 = (float)pm10_atm;

        ESP_LOGI(TAG,
                 "PMS raw: %02X %02X %02X %02X %02X %02X "
                 "%02X %02X %02X %02X %02X %02X "
                 "%02X %02X %02X %02X %02X %02X "
                 "%02X %02X %02X %02X %02X %02X",
                 pms_buffer[0], pms_buffer[1], pms_buffer[2], pms_buffer[3],
                 pms_buffer[4], pms_buffer[5], pms_buffer[6], pms_buffer[7],
                 pms_buffer[8], pms_buffer[9], pms_buffer[10], pms_buffer[11],
                 pms_buffer[12], pms_buffer[13], pms_buffer[14], pms_buffer[15],
                 pms_buffer[16], pms_buffer[17], pms_buffer[18], pms_buffer[19],
                 pms_buffer[20], pms_buffer[21], pms_buffer[22], pms_buffer[23]);

        ESP_LOGI(TAG,
                 "PMS CF=1: PM1=%u PM2.5=%u PM10=%u | "
                 "ATM: PM1=%u PM2.5=%u PM10=%u",
                 (unsigned)pm1_cf1, (unsigned)pm25_cf1, (unsigned)pm10_cf1,
                 (unsigned)pm1_atm, (unsigned)pm25_atm, (unsigned)pm10_atm);

        pms_buffer_len -= PMS_FRAME_SIZE;
        memmove(pms_buffer, pms_buffer + PMS_FRAME_SIZE, pms_buffer_len);
        return true;
    }

    return false;
}

/* ============================================================
 * BME280
 * ============================================================ */

static bool bme_init_sensor(void)
{
    memset(&bme, 0, sizeof(bme));

    esp_err_t err = i2cdev_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "i2cdev_init: %s", esp_err_to_name(err));
        return false;
    }

    err = bmp280_init_desc(&bme, BME_ADDR, I2C_PORT,
                           I2C_SDA_PIN, I2C_SCL_PIN);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "No se pudo inicializar descriptor BME280: %s",
                 esp_err_to_name(err));
        return false;
    }

    bmp280_params_t params;
    bmp280_init_default_params(&params);

    params.mode = BMP280_MODE_FORCED;
    params.filter = BMP280_FILTER_OFF;
    params.oversampling_temperature = BMP280_STANDARD;
    params.oversampling_pressure = BMP280_STANDARD;
    params.oversampling_humidity = BMP280_STANDARD;

    err = bmp280_init(&bme, &params);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "bmp280_init: %s", esp_err_to_name(err));
        return false;
    }

    ESP_LOGI(TAG, "BME280 inicializado en direccion configurada");
    return true;
}

static bool bme_read_sensor(float *temperature,
                            float *humidity,
                            float *pressure_pa)
{
    esp_err_t err = bmp280_force_measurement(&bme);
    if (err != ESP_OK) {
        return false;
    }

    bool busy = true;
    for (int i = 0; i < 10 && busy; i++) {
        vTaskDelay(pdMS_TO_TICKS(50));
        err = bmp280_is_measuring(&bme, &busy);
        if (err != ESP_OK) {
            return false;
        }
    }

    if (busy) {
        return false;
    }

    err = bmp280_read_float(&bme, temperature, pressure_pa, humidity);
    return err == ESP_OK &&
           isfinite(*temperature) &&
           isfinite(*humidity) &&
           isfinite(*pressure_pa);
}

/* ============================================================
 * DHT22
 * ============================================================ */

static bool dht_read_sensor(float *temperature, float *humidity)
{
    float temp = 0.0f;
    float hum = 0.0f;

    esp_err_t err = dht_read_float_data(
        DHT_TYPE_AM2301,
        DHT_PIN,
        &hum,
        &temp
    );

    if (err != ESP_OK || !isfinite(temp) || !isfinite(hum)) {
        return false;
    }

    *temperature = temp;
    *humidity = hum;
    return true;
}

/* ============================================================
 * OLED
 * Se conserva la API del controlador oled.h del proyecto actual.
 * ============================================================ */

static void oled_update_screen(bool pms_valid, float pm1, float pm25,
                               float pm10, bool bme_valid, float bme_t,
                               float bme_h, float bme_p,
                               bool dht_valid, float dht_t, float dht_h,
                               bool wifi_ok, bool mqtt_ok)
{
    if (!oled_available) {
        return;
    }

    char line[32];

    oled_clear();

    if (pms_valid) {
        snprintf(line, sizeof(line), "PM1:%.0f PM2.5:%.0f", pm1, pm25);
        oled_print(0, line);
        snprintf(line, sizeof(line), "PM10:%.0f UG/M3", pm10);
        oled_print(1, line);
    } else {
        oled_print(0, "PMS3003: SIN DATOS");
        oled_print(1, "PM: --");
    }

    if (bme_valid) {
        snprintf(line, sizeof(line), "BME %.1fC %.1f%%", bme_t, bme_h);
        oled_print(2, line);
        snprintf(line, sizeof(line), "P: %.1f HPA", bme_p / 100.0f);
        oled_print(3, line);
    } else {
        oled_print(2, "BME280: ERROR");
        oled_print(3, "P: --");
    }

    if (dht_valid) {
        snprintf(line, sizeof(line), "DHT %.1fC %.1f%%", dht_t, dht_h);
        oled_print(4, line);
    } else {
        oled_print(4, "DHT22: SIN DATOS");
    }

    snprintf(line, sizeof(line), "WIFI:%s MQTT:%s",
             wifi_ok ? "OK" : "--",
             mqtt_ok ? "OK" : "--");
    oled_print(5, line);

    oled_update();
}

/* ============================================================
 * BUZZER PASIVO - LEDC PWM
 * ============================================================ */

static esp_err_t buzzer_init(void)
{
    const ledc_timer_config_t timer_config = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = BUZZER_TIMER,
        .freq_hz = BUZZER_FREQUENCY_HZ,
        .clk_cfg = LEDC_AUTO_CLK
    };

    esp_err_t err = ledc_timer_config(&timer_config);
    if (err != ESP_OK) {
        return err;
    }

    const ledc_channel_config_t channel_config = {
        .gpio_num = BUZZER_PIN,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = BUZZER_CHANNEL,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = BUZZER_TIMER,
        .duty = 0,
        .hpoint = 0
    };

    return ledc_channel_config(&channel_config);
}

static void buzzer_set(bool enabled)
{
    uint32_t duty = enabled ? BUZZER_DUTY : 0;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL);
}

static void buzzer_test(void)
{
    ESP_LOGI(TAG, "Iniciando prueba del buzzer");

    for (int i = 0; i < 3; i++) {
        buzzer_set(true);
        vTaskDelay(pdMS_TO_TICKS(250));

        buzzer_set(false);
        vTaskDelay(pdMS_TO_TICKS(180));
    }

    buzzer_set(false);
    ESP_LOGI(TAG, "Prueba del buzzer finalizada");
}

static void buzzer_update(bool pms_valid, float pm25)
{
#if PM25_ALARM_ENABLED
    buzzer_set(pms_valid && pm25 >= PM25_ALARM_THRESHOLD);
#else
    (void)pms_valid;
    (void)pm25;
    buzzer_set(false);
#endif
}

/* ============================================================
 * MQTT
 * ============================================================ */

static void mqtt_event_handler(void *handler_args,
                               esp_event_base_t base,
                               int32_t event_id,
                               void *event_data)
{
    (void)handler_args;
    (void)base;

    esp_mqtt_event_handle_t event = event_data;

    switch ((esp_mqtt_event_id_t)event_id) {
        case MQTT_EVENT_CONNECTED:
            mqtt_connected = true;
            ESP_LOGI(TAG, "Conectado al broker MQTT");
            break;

        case MQTT_EVENT_DISCONNECTED:
            mqtt_connected = false;
            ESP_LOGW(TAG, "Desconectado del broker MQTT");
            break;

        case MQTT_EVENT_ERROR:
            ESP_LOGE(TAG, "Error en cliente MQTT");
            break;

        default:
            break;
    }

    (void)event;
}

static void mqtt_start(void)
{
    if (mqtt_started) {
        return;
    }

    const esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = MQTT_BROKER_URI,
        .credentials.username = MQTT_USERNAME,
        .credentials.authentication.password = MQTT_PASSWORD,
        .session.keepalive = 60
    };

    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    if (mqtt_client == NULL) {
        ESP_LOGE(TAG, "No se pudo crear cliente MQTT");
        return;
    }

    esp_err_t err = esp_mqtt_client_register_event(
        mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL
    );

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "No se pudo registrar eventos MQTT: %s",
                 esp_err_to_name(err));
        return;
    }

    err = esp_mqtt_client_start(mqtt_client);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "No se pudo iniciar MQTT: %s", esp_err_to_name(err));
        return;
    }

    mqtt_started = true;
}

/* ============================================================
 * WI-FI
 * ============================================================ */

static void wifi_event_handler(void *arg,
                               esp_event_base_t event_base,
                               int32_t event_id,
                               void *event_data)
{
    (void)arg;
    (void)event_data;

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT &&
               event_id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(wifi_event_group, WIFI_CONNECTED_BIT);
        mqtt_connected = false;
        ESP_LOGW(TAG, "Wi-Fi desconectado; intentando reconectar");
        esp_wifi_connect();
    } else if (event_base == IP_EVENT &&
               event_id == IP_EVENT_STA_GOT_IP) {
        xEventGroupSetBits(wifi_event_group, WIFI_CONNECTED_BIT);
        ESP_LOGI(TAG, "Conectado a RadxaEmbebidos");
        mqtt_start();
    }
}

static esp_err_t wifi_init_sta(void)
{
    wifi_event_group = xEventGroupCreate();
    if (wifi_event_group == NULL) {
        return ESP_ERR_NO_MEM;
    }

    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "esp_netif_init fallo");
    ESP_RETURN_ON_ERROR(esp_event_loop_create_default(), TAG,
                        "No se pudo crear event loop");

    esp_netif_create_default_wifi_sta();

    const wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_wifi_init(&cfg), TAG, "esp_wifi_init fallo");

    ESP_RETURN_ON_ERROR(
        esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                   &wifi_event_handler, NULL),
        TAG, "Registro de eventos Wi-Fi fallo"
    );

    ESP_RETURN_ON_ERROR(
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                   &wifi_event_handler, NULL),
        TAG, "Registro de evento IP fallo"
    );

    wifi_config_t wifi_config = {0};
    strlcpy((char *)wifi_config.sta.ssid, WIFI_SSID,
            sizeof(wifi_config.sta.ssid));
    strlcpy((char *)wifi_config.sta.password, WIFI_PASSWORD,
            sizeof(wifi_config.sta.password));

    wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    wifi_config.sta.pmf_cfg.capable = true;
    wifi_config.sta.pmf_cfg.required = false;

    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA), TAG,
                        "No se pudo establecer modo STA");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA, &wifi_config), TAG,
                        "No se pudo configurar Wi-Fi");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "No se pudo iniciar Wi-Fi");

    ESP_LOGI(TAG, "Conectando a SSID: %s", WIFI_SSID);
    return ESP_OK;
}

/* ============================================================
 * PUBLICACION JSON
 * ============================================================ */

static void json_add_number_or_null(cJSON *object, const char *name,
                                    bool valid, float value)
{
    if (valid && isfinite(value)) {
        cJSON_AddNumberToObject(object, name, value);
    } else {
        cJSON_AddNullToObject(object, name);
    }
}

static void mqtt_publish_measurement(
    bool pms_valid, float pm1, float pm25, float pm10,
    bool bme_valid, float bme_t, float bme_h, float bme_p,
    bool dht_valid, float dht_t, float dht_h)
{
    if (!mqtt_connected || mqtt_client == NULL) {
        return;
    }

    cJSON *root = cJSON_CreateObject();
    if (root == NULL) {
        ESP_LOGE(TAG, "No hay memoria para construir JSON");
        return;
    }

    cJSON *pms = cJSON_AddObjectToObject(root, "pms3003");
    cJSON *bme_json = cJSON_AddObjectToObject(root, "bme280");
    cJSON *dht_json = cJSON_AddObjectToObject(root, "dht22");

    if (pms == NULL || bme_json == NULL || dht_json == NULL) {
        cJSON_Delete(root);
        ESP_LOGE(TAG, "No hay memoria para construir JSON");
        return;
    }

    message_sequence++;

    cJSON_AddStringToObject(root, "device", DEVICE_ID);
    cJSON_AddNumberToObject(root, "sequence", message_sequence);

    json_add_number_or_null(pms, "pm1", pms_valid, pm1);
    json_add_number_or_null(pms, "pm25", pms_valid, pm25);
    json_add_number_or_null(pms, "pm10", pms_valid, pm10);

    json_add_number_or_null(bme_json, "temperature", bme_valid, bme_t);
    json_add_number_or_null(bme_json, "humidity", bme_valid, bme_h);
    /* El receptor CSV espera presión en hPa, no en Pa */
    json_add_number_or_null(bme_json, "pressure",
                            bme_valid, bme_p / 100.0f);

    json_add_number_or_null(dht_json, "temperature", dht_valid, dht_t);
    json_add_number_or_null(dht_json, "humidity", dht_valid, dht_h);

    char *payload = cJSON_PrintUnformatted(root);
    if (payload != NULL) {
        int msg_id = esp_mqtt_client_publish(
            mqtt_client, MQTT_TOPIC, payload, 0, 1, 0
        );

        if (msg_id >= 0) {
            ESP_LOGI(TAG, "MQTT publicado: secuencia=%" PRIu32,
                     message_sequence);
        } else {
            ESP_LOGW(TAG, "No se pudo publicar el mensaje MQTT");
        }

        free(payload);
    }

    cJSON_Delete(root);
}

/* ============================================================
 * INICIALIZACION NVS
 * ============================================================ */

static esp_err_t nvs_init_safe(void)
{
    esp_err_t err = nvs_flash_init();

    if (err == ESP_ERR_NVS_NO_FREE_PAGES ||
        err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_RETURN_ON_ERROR(nvs_flash_erase(), TAG, "Error borrando NVS");
        err = nvs_flash_init();
    }

    return err;
}

/* ============================================================
 * APLICACION PRINCIPAL
 * ============================================================ */

void app_main(void)
{
    ESP_LOGI(TAG, "Iniciando monitor de calidad del aire ESP32-S3");

    ESP_ERROR_CHECK(nvs_init_safe());

    if (pms_init() != ESP_OK) {
        ESP_LOGE(TAG, "Fallo inicializando PMS3003");
    }

    bme_initialized = bme_init_sensor();

    esp_err_t oled_err = oled_init(I2C_PORT, I2C_SDA_PIN, I2C_SCL_PIN);
    oled_available = (oled_err == ESP_OK);
    if (!oled_available) {
        ESP_LOGW(TAG, "OLED no disponible: %s", esp_err_to_name(oled_err));
    }

    esp_err_t buzzer_err = buzzer_init();

    if (buzzer_err != ESP_OK) {
        ESP_LOGW(TAG, "Buzzer PWM no disponible: %s",
                esp_err_to_name(buzzer_err));
    } else {
        buzzer_set(false);
        vTaskDelay(pdMS_TO_TICKS(100));
        buzzer_test();
    }

    ESP_ERROR_CHECK(wifi_init_sta());

    float pm1 = 0.0f, pm25 = 0.0f, pm10 = 0.0f;
    float bme_t = 0.0f, bme_h = 0.0f, bme_p = 0.0f;
    float dht_t = 0.0f, dht_h = 0.0f;

    bool pms_received = false;
    bool pms_valid = false;
    bool bme_valid = false;
    bool dht_valid = false;

    TickType_t pms_last_tick = 0;
    TickType_t last_wake = xTaskGetTickCount();

    gpio_set_pull_mode(DHT_PIN, GPIO_PULLUP_ONLY);

    printf("tiempo_s,PM1_ug_m3,PM25_ug_m3,PM10_ug_m3,"
           "BME_temp_C,BME_hum_pct,BME_pres_hPa,"
           "DHT_temp_C,DHT_hum_pct,WIFI,MQTT\n");

    while (true) {
        TickType_t now = xTaskGetTickCount();

        if (pms_read(&pm1, &pm25, &pm10)) {
            pms_received = true;
            pms_last_tick = now;
        }

        pms_valid = pms_received &&
            ((now - pms_last_tick) < pdMS_TO_TICKS(PMS_TIMEOUT_MS));

        if (bme_initialized) {
            bme_valid = bme_read_sensor(&bme_t, &bme_h, &bme_p);
        }

        dht_valid = dht_read_sensor(&dht_t, &dht_h);

        bool wifi_ok =
            (xEventGroupGetBits(wifi_event_group) & WIFI_CONNECTED_BIT) != 0;

        buzzer_update(pms_valid, pm25);

        oled_update_screen(
            pms_valid, pm1, pm25, pm10,
            bme_valid, bme_t, bme_h, bme_p,
            dht_valid, dht_t, dht_h,
            wifi_ok, mqtt_connected
        );

        mqtt_publish_measurement(
            pms_valid, pm1, pm25, pm10,
            bme_valid, bme_t, bme_h, bme_p,
            dht_valid, dht_t, dht_h
        );

        float elapsed_seconds =
            (float)(xTaskGetTickCount() * portTICK_PERIOD_MS) / 1000.0f;

        printf("%.2f", elapsed_seconds);

        if (pms_valid) {
            printf(",%.2f,%.2f,%.2f", pm1, pm25, pm10);
        } else {
            printf(",,,");
        }

        if (bme_valid) {
            printf(",%.2f,%.2f,%.2f",
                   bme_t, bme_h, bme_p / 100.0f);
        } else {
            printf(",,,");
        }

        if (dht_valid) {
            printf(",%.2f,%.2f", dht_t, dht_h);
        } else {
            printf(",,");
        }

        printf(",%d,%d\n", wifi_ok ? 1 : 0, mqtt_connected ? 1 : 0);
        fflush(stdout);

        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
    }
}
