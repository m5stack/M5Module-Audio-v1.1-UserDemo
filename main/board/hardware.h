#pragma once

#include "driver/gpio.h"
#include "driver/i2c_types.h"
#include "driver/i2s_types.h"
#include "driver/sdspi_host.h"

// BASIC v2.7 with Module Audio v1.1. I2S directions are relative to the ESP32.
namespace board::hardware {
inline constexpr gpio_num_t keys[] = {GPIO_NUM_39, GPIO_NUM_38, GPIO_NUM_37};  // Active-low A, B, C.
inline constexpr auto speaker      = GPIO_NUM_25;
inline constexpr auto tf_host      = SPI3_HOST;  // Shared with the M5GFX panel.
inline constexpr auto tf_cs        = GPIO_NUM_4;

inline constexpr auto i2c_port              = I2C_NUM_0;
inline constexpr auto sda                   = GPIO_NUM_21;
inline constexpr auto scl                   = GPIO_NUM_22;
inline constexpr uint8_t codec_address      = 0x10;
inline constexpr uint8_t controller_address = 0x33;
inline constexpr uint32_t codec_bus_hz      = 100000;
inline constexpr uint32_t controller_bus_hz = 400000;

inline constexpr auto i2s_port = I2S_NUM_0;
inline constexpr auto mclk     = GPIO_NUM_0;
inline constexpr auto bclk     = GPIO_NUM_13;
inline constexpr auto ws       = GPIO_NUM_12;
inline constexpr auto dout     = GPIO_NUM_15;
inline constexpr auto din      = GPIO_NUM_34;
}  // namespace board::hardware
