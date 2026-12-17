#include <stdbool.h>
#include <stdint.h>
#include <inttypes.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_err.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "driver/ledc.h"

#define BUZZER_PIN             GPIO_NUM_10
#define BUZZER_FREQUENCY_HZ    2500
#define BUZZER_DUTY            512       /* 50% en resolución de 10 bits */
#define BUZZER_TIMER           LEDC_TIMER_0
#define BUZZER_CHANNEL         LEDC_CHANNEL_0

static const char *TAG = "BUZZER_TEST";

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

static void buzzer_tone(uint32_t freq_hz, uint32_t duration_ms)
{
    ledc_set_freq(LEDC_LOW_SPEED_MODE, BUZZER_TIMER, freq_hz);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL, BUZZER_DUTY);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL);

    vTaskDelay(pdMS_TO_TICKS(duration_ms));

    ledc_set_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL, 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL);
}

void app_main(void)
{
    ESP_ERROR_CHECK(buzzer_init());
    ESP_LOGI(TAG, "Buzzer inicializado en GPIO%d", BUZZER_PIN);

    const uint32_t freqs[] = {1000, 2000, 2500, 4000};

    while (true) {
        for (int i = 0; i < 4; i++) {
            ESP_LOGI(TAG, "Pitido a %" PRIu32 " Hz", freqs[i]);
            buzzer_tone(freqs[i], 300);
            vTaskDelay(pdMS_TO_TICKS(200));
        }

        vTaskDelay(pdMS_TO_TICKS(1500));
    }
}