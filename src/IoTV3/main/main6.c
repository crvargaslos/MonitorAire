
#include <stdio.h>
#include <string.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "esp_err.h"

#include "driver/i2c_master.h"
#include "driver/gpio.h"

// =====================================================
// CONFIGURACION OLED
// =====================================================

#define I2C_PORT       I2C_NUM_0

#define OLED_SDA       GPIO_NUM_9
#define OLED_SCL       GPIO_NUM_13

#define OLED_ADDRESS   0x3C

#define OLED_WIDTH     128
#define OLED_HEIGHT    64

#define OLED_PAGES     8

#define I2C_FREQUENCY  100000

static const char *TAG = "OLED_TEST";

// =====================================================
// VARIABLES I2C
// =====================================================

static i2c_master_bus_handle_t bus_handle;
static i2c_master_dev_handle_t oled_handle;

static uint8_t framebuffer[OLED_WIDTH * OLED_PAGES];

// =====================================================
// COMUNICACION I2C
// =====================================================

static esp_err_t oled_write_command(uint8_t command)
{
    uint8_t data[2] = {
        0x00,
        command
    };

    return i2c_master_transmit(
        oled_handle,
        data,
        sizeof(data),
        1000
    );
}

// =====================================================
// INICIALIZACION OLED SSD1306
// =====================================================

static esp_err_t oled_init(void)
{
    esp_err_t ret;

    // Configurar bus I2C
    i2c_master_bus_config_t bus_config = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = I2C_PORT,
        .sda_io_num = OLED_SDA,
        .scl_io_num = OLED_SCL,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true
    };

    ret = i2c_new_master_bus(&bus_config, &bus_handle);

    if (ret != ESP_OK) {
        return ret;
    }

    // Configurar dispositivo OLED
    i2c_device_config_t device_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = OLED_ADDRESS,
        .scl_speed_hz = I2C_FREQUENCY
    };

    ret = i2c_master_bus_add_device(
        bus_handle,
        &device_config,
        &oled_handle
    );

    if (ret != ESP_OK) {
        return ret;
    }

    // Secuencia de inicializacion SSD1306
    const uint8_t init_commands[] = {
        0xAE,       // Display OFF
        0xD5, 0x80, // Clock
        0xA8, 0x3F, // Multiplex 1/64
        0xD3, 0x00, // Offset
        0x40,       // Start line
        0x8D, 0x14, // Charge pump
        0x20, 0x00, // Horizontal addressing
        0xA1,       // Segment remap
        0xC8,       // COM scan direction
        0xDA, 0x12, // COM pins
        0x81, 0x7F, // Contrast
        0xD9, 0xF1, // Precharge
        0xDB, 0x40, // VCOMH
        0xA4,       // Display follows RAM
        0xA6,       // Normal display
        0xAF        // Display ON
    };

    for (size_t i = 0;
         i < sizeof(init_commands);
         i++) {

        ret = oled_write_command(init_commands[i]);

        if (ret != ESP_OK) {
            return ret;
        }
    }

    return ESP_OK;
}

// =====================================================
// LIMPIAR FRAMEBUFFER
// =====================================================

static void oled_clear(void)
{
    memset(framebuffer, 0, sizeof(framebuffer));
}

// =====================================================
// CONTROL DE PIXELES
// =====================================================

static void oled_pixel(int x, int y, bool color)
{
    if (x < 0 || x >= OLED_WIDTH ||
        y < 0 || y >= OLED_HEIGHT) {
        return;
    }

    int index = x + (y / 8) * OLED_WIDTH;
    uint8_t mask = 1 << (y % 8);

    if (color) {
        framebuffer[index] |= mask;
    } else {
        framebuffer[index] &= ~mask;
    }
}

// =====================================================
// FUENTE 5x7
// =====================================================

typedef struct {
    char character;
    uint8_t columns[5];
} font_t;

static const font_t font[] = {

    {'O', {0x3E, 0x41, 0x41, 0x41, 0x3E}},
    {'L', {0x7F, 0x40, 0x40, 0x40, 0x40}},
    {'E', {0x7F, 0x49, 0x49, 0x49, 0x41}},
    {'D', {0x7F, 0x41, 0x41, 0x22, 0x1C}},
    {'K', {0x7F, 0x08, 0x14, 0x22, 0x41}},
    {'S', {0x46, 0x49, 0x49, 0x49, 0x31}},
    {'P', {0x7F, 0x09, 0x09, 0x09, 0x06}},
    {'3', {0x22, 0x49, 0x49, 0x49, 0x36}},
    {'2', {0x62, 0x51, 0x49, 0x49, 0x46}},
    {'-', {0x08, 0x08, 0x08, 0x08, 0x08}},
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00}}
};

// =====================================================
// DIBUJAR CARACTER
// =====================================================

static void oled_draw_char(int x, int y, char character)
{
    const uint8_t *columns = NULL;

    for (size_t i = 0;
         i < sizeof(font) / sizeof(font[0]);
         i++) {

        if (font[i].character == character) {
            columns = font[i].columns;
            break;
        }
    }

    if (columns == NULL) {
        return;
    }

    for (int col = 0; col < 5; col++) {

        for (int row = 0; row < 7; row++) {

            if (columns[col] & (1 << row)) {
                oled_pixel(x + col, y + row, true);
            }
        }
    }
}

// =====================================================
// DIBUJAR TEXTO
// =====================================================

static void oled_draw_text(int x, int y, const char *text)
{
    while (*text) {

        oled_draw_char(x, y, *text);

        x += 6;
        text++;
    }
}

// =====================================================
// DIBUJAR MARCO
// =====================================================

static void oled_draw_border(void)
{
    for (int x = 0; x < OLED_WIDTH; x++) {
        oled_pixel(x, 0, true);
        oled_pixel(x, OLED_HEIGHT - 1, true);
    }

    for (int y = 0; y < OLED_HEIGHT; y++) {
        oled_pixel(0, y, true);
        oled_pixel(OLED_WIDTH - 1, y, true);
    }
}

// =====================================================
// ACTUALIZAR PANTALLA
// =====================================================

static esp_err_t oled_update(void)
{
    esp_err_t ret;

    uint8_t command[4];
    uint8_t data[OLED_WIDTH + 1];

    data[0] = 0x40;

    for (int page = 0; page < OLED_PAGES; page++) {

        // Seleccionar pagina
        command[0] = 0x00;
        command[1] = 0xB0 | page;
        command[2] = 0x00;
        command[3] = 0x10;

        ret = i2c_master_transmit(
            oled_handle,
            command,
            sizeof(command),
            1000
        );

        if (ret != ESP_OK) {
            return ret;
        }

        // Copiar datos de la pagina
        memcpy(
            &data[1],
            &framebuffer[page * OLED_WIDTH],
            OLED_WIDTH
        );

        ret = i2c_master_transmit(
            oled_handle,
            data,
            sizeof(data),
            1000
        );

        if (ret != ESP_OK) {
            return ret;
        }
    }

    return ESP_OK;
}

// =====================================================
// PROGRAMA PRINCIPAL
// =====================================================

void app_main(void)
{
    ESP_LOGI(TAG, "Iniciando prueba OLED ESP32-S3");

    ESP_LOGI(TAG, "SDA: GPIO%d", OLED_SDA);
    ESP_LOGI(TAG, "SCL: GPIO%d", OLED_SCL);
    ESP_LOGI(TAG, "Direccion I2C: 0x%02X", OLED_ADDRESS);

    esp_err_t ret = oled_init();

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Error inicializando OLED: %s",
                 esp_err_to_name(ret));
        return;
    }

    ESP_LOGI(TAG, "OLED inicializada correctamente");

    while (1) {

        oled_clear();

        // Dibujar marco
        oled_draw_border();

        // Mensajes de prueba
        oled_draw_text(35, 15, "OLED OK");
        oled_draw_text(32, 32, "ESP32-S3");

        ret = oled_update();

        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Error actualizando pantalla: %s",
                     esp_err_to_name(ret));
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
