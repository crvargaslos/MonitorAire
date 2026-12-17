#include "ai_model.h"
#include "model.h"

#include <cmath>
#include "esp_log.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_mutable_op_resolver.h"
#include "tensorflow/lite/micro/schema/schema_generated.h"

static const char *AI_TAG = "AI_MODEL";

// Orden exacto: BME280_T (°C), BME280_H (%), BME280_P (hPa), DHT22_T (°C), DHT22_H (%)
static constexpr int MODEL_NUM_FEATURES = 5;
static const float INPUT_MEAN[MODEL_NUM_FEATURES] = {
    22.643295f, 45.474510f, 753.386047f, 23.723057f, 45.527103f
};
static const float INPUT_STD[MODEL_NUM_FEATURES] = {
    0.208322f, 1.328135f, 0.533477f, 0.270980f, 1.691670f
};

static constexpr int kTensorArenaSize = 8 * 1024;
alignas(16) static uint8_t tensor_arena[kTensorArenaSize];

static const tflite::Model *tflite_model = nullptr;
static tflite::MicroInterpreter *interpreter = nullptr;
static TfLiteTensor *input_tensor = nullptr;
static TfLiteTensor *output_tensor = nullptr;
static bool ai_ready = false;

bool ai_model_init(void)
{
    tflite_model = tflite::GetModel(model);
    if (tflite_model->version() != TFLITE_SCHEMA_VERSION) {
        ESP_LOGE(AI_TAG, "Version de esquema TFLite incompatible");
        return false;
    }

    static tflite::MicroMutableOpResolver<5> resolver;
    resolver.AddFullyConnected();
    resolver.AddRelu();
    resolver.AddReshape();
    resolver.AddQuantize();
    resolver.AddDequantize();

    static tflite::MicroInterpreter static_interpreter(
        tflite_model, resolver, tensor_arena, kTensorArenaSize
    );
    interpreter = &static_interpreter;

    if (interpreter->AllocateTensors() != kTfLiteOk) {
        ESP_LOGE(AI_TAG, "AllocateTensors fallo");
        return false;
    }

    input_tensor = interpreter->input(0);
    output_tensor = interpreter->output(0);

    if (input_tensor == nullptr || output_tensor == nullptr) {
        ESP_LOGE(AI_TAG, "Tensores de entrada/salida nulos");
        return false;
    }

    if (input_tensor->dims->size < 2 || input_tensor->dims->data[1] != MODEL_NUM_FEATURES) {
        ESP_LOGE(AI_TAG, "model.h espera %d entradas, pero el codigo usa %d",
                 input_tensor->dims->data[1], MODEL_NUM_FEATURES);
        return false;
    }

    ai_ready = true;
    ESP_LOGI(AI_TAG, "Modelo TFLite listo (%u bytes, %d entradas)",
             (unsigned)sizeof(model), MODEL_NUM_FEATURES);
    return true;
}

bool ai_model_predict(float bme_t, float bme_h, float bme_p_hpa,
                      float dht_t, float dht_h, float *out_pm25)
{
    if (!ai_ready || out_pm25 == nullptr) {
        return false;
    }

    if (!std::isfinite(bme_t) || !std::isfinite(bme_h) || !std::isfinite(bme_p_hpa) ||
        !std::isfinite(dht_t) || !std::isfinite(dht_h)) {
        return false;
    }

    const float raw[MODEL_NUM_FEATURES] = {
        bme_t, bme_h, bme_p_hpa, dht_t, dht_h
    };

    for (int i = 0; i < MODEL_NUM_FEATURES; i++) {
        input_tensor->data.f[i] = (raw[i] - INPUT_MEAN[i]) / INPUT_STD[i];
    }

    if (interpreter->Invoke() != kTfLiteOk) {
        ESP_LOGW(AI_TAG, "Fallo en Invoke()");
        return false;
    }

    float pred = output_tensor->data.f[0];
    if (!std::isfinite(pred)) {
        return false;
    }

    *out_pm25 = pred < 0.0f ? 0.0f : pred;
    return true;
}