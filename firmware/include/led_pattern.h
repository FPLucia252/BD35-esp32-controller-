#pragma once

#include <stdint.h>

#include "controller.h"

enum class LedPattern : uint8_t {
  Off = 0,
  Solid,
  FastBlink,
  SlowBlink,
  DoubleBlink
};

LedPattern led_pattern_for(Mode mode, bool waiting_first_reading, bool sensor_stale);
bool led_is_on(LedPattern pattern, uint32_t now_ms);
