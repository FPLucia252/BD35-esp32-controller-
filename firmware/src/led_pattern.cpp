#include "led_pattern.h"

LedPattern led_pattern_for(Mode mode, bool waiting_first_reading, bool sensor_stale) {
  if (waiting_first_reading || mode == Mode::BootWait || mode == Mode::FailsafeBypass) {
    return LedPattern::Off;
  }
  if (sensor_stale || mode == Mode::SensorStale) {
    return LedPattern::DoubleBlink;
  }
  if (mode == Mode::Boost) {
    return LedPattern::FastBlink;
  }
  if (mode == Mode::Defrost) {
    return LedPattern::SlowBlink;
  }
  return LedPattern::Solid;
}

bool led_is_on(LedPattern pattern, uint32_t now_ms) {
  switch (pattern) {
    case LedPattern::Off:
      return false;
    case LedPattern::Solid:
      return true;
    case LedPattern::FastBlink: {
      // 4 Hz: 125 ms on, 125 ms off
      return ((now_ms / 125u) % 2u) == 0u;
    }
    case LedPattern::SlowBlink: {
      // 0.5 Hz: 1 s on, 1 s off
      return ((now_ms / 1000u) % 2u) == 0u;
    }
    case LedPattern::DoubleBlink: {
      // Two 120 ms flashes, then a pause, repeating about every 1.2 s
      const uint32_t t = now_ms % 1200u;
      return (t < 120u) || (t >= 240u && t < 360u);
    }
  }
  return false;
}
