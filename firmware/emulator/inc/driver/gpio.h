#pragma once
#include <Arduino.h>
esp_err_t gpio_set_level(gpio_num_t pin, uint32_t v);
inline esp_err_t gpio_pullup_en(gpio_num_t) { return ESP_OK; }
