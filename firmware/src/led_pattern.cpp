#include "led_pattern.h"

#include <math.h>

static const float LED_IDLE_FRAC = 0.20f;
static const float LED_BREATHE_MIN_FRAC = 0.15f;
static const float LED_BREATHE_MAX_FRAC = 1.00f;
static const uint32_t LED_BREATHE_PERIOD_MS = 3500;
static const float LED_NIGHT_SCALE = 0.25f;

uint8_t led_clamp_brightness(int brightness_pct) {
  if (brightness_pct < 5) {
    return 5;
  }
  if (brightness_pct > 100) {
    return 100;
  }
  return (uint8_t)brightness_pct;
}

static float effective_max_pct(const LedDriveConfig& cfg) {
  float max_pct = (float)led_clamp_brightness(cfg.brightness_pct);
  if (cfg.night_dim) {
    max_pct *= LED_NIGHT_SCALE;
  }
  return max_pct;
}

LedPattern led_pattern_for(Mode mode, bool waiting_first_reading, bool sensor_stale,
                           bool compressor_on) {
  if (waiting_first_reading || mode == Mode::BootWait || mode == Mode::FailsafeBypass) {
    return LedPattern::Off;
  }
  if (sensor_stale || mode == Mode::SensorStale) {
    return LedPattern::FastFlash;
  }
  if (mode == Mode::Boost) {
    return LedPattern::DoubleBlink;
  }
  if (mode == Mode::Defrost) {
    return LedPattern::SlowBlink;
  }
  if (compressor_on) {
    return LedPattern::Breathe;
  }
  return LedPattern::IdleDim;
}

float led_duty_pct(LedPattern pattern, uint32_t now_ms, const LedDriveConfig& cfg) {
  const float max_pct = effective_max_pct(cfg);

  switch (pattern) {
    case LedPattern::Off:
      return 0.0f;

    case LedPattern::IdleDim:
      return max_pct * LED_IDLE_FRAC;

    case LedPattern::Breathe: {
      const float phase = (float)(now_ms % LED_BREATHE_PERIOD_MS) / (float)LED_BREATHE_PERIOD_MS;
      // Raised sine: 0 at the start of the cycle, 1 at mid cycle.
      const float wave = 0.5f - 0.5f * cosf(phase * 6.2831853f);
      const float frac = LED_BREATHE_MIN_FRAC + (LED_BREATHE_MAX_FRAC - LED_BREATHE_MIN_FRAC) * wave;
      return max_pct * frac;
    }

    case LedPattern::SlowBlink: {
      // 0.5 Hz: 1 s on, 1 s off
      const bool on = ((now_ms / 1000u) % 2u) == 0u;
      return on ? max_pct : 0.0f;
    }

    case LedPattern::DoubleBlink: {
      // Two 100 ms pulses, then a pause, repeating every 1.2 s
      const uint32_t t = now_ms % 1200u;
      const bool on = (t < 100u) || (t >= 200u && t < 300u);
      return on ? max_pct : 0.0f;
    }

    case LedPattern::FastFlash: {
      // 5 Hz: 100 ms on, 100 ms off
      const bool on = ((now_ms / 100u) % 2u) == 0u;
      return on ? max_pct : 0.0f;
    }
  }
  return 0.0f;
}
