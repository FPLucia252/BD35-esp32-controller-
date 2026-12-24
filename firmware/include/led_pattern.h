#pragma once

#include <stdint.h>

#include "controller.h"

enum class LedPattern : uint8_t {
  Off = 0,
  IdleDim,
  Breathe,
  SlowBlink,
  DoubleBlink,
  FastFlash
};

struct LedDriveConfig {
  uint8_t brightness_pct;  // 5 to 100
  bool night_dim;          // scales output to 25% when true
};

LedPattern led_pattern_for(Mode mode, bool waiting_first_reading, bool sensor_stale,
                           bool compressor_on);

// Instantaneous LED drive, 0 to 100 percent of full scale, after brightness
// and night-dim scaling. Safe to call from the host tests.
float led_duty_pct(LedPattern pattern, uint32_t now_ms, const LedDriveConfig& cfg);

uint8_t led_clamp_brightness(int brightness_pct);
