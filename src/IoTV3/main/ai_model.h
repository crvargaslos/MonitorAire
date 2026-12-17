#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

bool ai_model_init(void);
bool ai_model_predict(float bme_t, float bme_h, float bme_p_hpa,
                      float dht_t, float dht_h, float *out_pm25);

#ifdef __cplusplus
}
#endif