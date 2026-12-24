#include "pwm_map.h"

#include <math.h>

void pwm_cal_set_defaults(PwmCalTable* table) {
  if (!table) {
    return;
  }
  table->count = 4;
  table->points[0] = {2000, 100.0f};
  table->points[1] = {2500, 72.0f};
  table->points[2] = {3000, 44.0f};
  table->points[3] = {3500, 16.0f};
  for (size_t i = 4; i < PWM_CAL_MAX_POINTS; i++) {
    table->points[i] = {0, 0.0f};
  }
}

bool pwm_cal_validate(const PwmCalTable* table) {
  if (!table || table->count < 2 || table->count > PWM_CAL_MAX_POINTS) {
    return false;
  }
  for (size_t i = 0; i < table->count; i++) {
    if (table->points[i].rpm < 1800 || table->points[i].rpm > 4000) {
      return false;
    }
    if (table->points[i].duty_pct < 1.0f || table->points[i].duty_pct > 100.0f) {
      return false;
    }
    if (i > 0) {
      if (table->points[i].rpm <= table->points[i - 1].rpm) {
        return false;
      }
      // Higher RPM must not ask for higher duty on this inverted drive.
      if (table->points[i].duty_pct > table->points[i - 1].duty_pct) {
        return false;
      }
    }
  }
  return true;
}

static float lerp(float a, float b, float t) { return a + (b - a) * t; }

float rpm_to_duty_pct(const PwmCalTable* table, uint16_t rpm, bool compressor_on) {
  if (!compressor_on || rpm == 0) {
    return 0.0f;
  }
  PwmCalTable local;
  const PwmCalTable* t = table;
  if (!pwm_cal_validate(t)) {
    pwm_cal_set_defaults(&local);
    t = &local;
  }

  if (rpm <= t->points[0].rpm) {
    return t->points[0].duty_pct;
  }
  if (rpm >= t->points[t->count - 1].rpm) {
    return t->points[t->count - 1].duty_pct;
  }
  for (size_t i = 1; i < t->count; i++) {
    if (rpm <= t->points[i].rpm) {
      const float span = (float)(t->points[i].rpm - t->points[i - 1].rpm);
      const float u = span > 0.0f ? ((float)rpm - (float)t->points[i - 1].rpm) / span : 0.0f;
      return lerp(t->points[i - 1].duty_pct, t->points[i].duty_pct, u);
    }
  }
  return t->points[t->count - 1].duty_pct;
}

uint16_t duty_pct_to_rpm(const PwmCalTable* table, float duty_pct) {
  if (duty_pct <= 0.5f) {
    return 0;
  }
  PwmCalTable local;
  const PwmCalTable* t = table;
  if (!pwm_cal_validate(t)) {
    pwm_cal_set_defaults(&local);
    t = &local;
  }
  if (duty_pct >= t->points[0].duty_pct) {
    return t->points[0].rpm;
  }
  if (duty_pct <= t->points[t->count - 1].duty_pct) {
    return t->points[t->count - 1].rpm;
  }
  for (size_t i = 1; i < t->count; i++) {
    if (duty_pct >= t->points[i].duty_pct) {
      const float span = t->points[i - 1].duty_pct - t->points[i].duty_pct;
      const float u = span > 0.0f ? (t->points[i - 1].duty_pct - duty_pct) / span : 0.0f;
      const float rpm = lerp((float)t->points[i - 1].rpm, (float)t->points[i].rpm, u);
      return (uint16_t)(rpm + 0.5f);
    }
  }
  return t->points[t->count - 1].rpm;
}

uint32_t duty_pct_to_ledc(float duty_pct, int res_bits) {
  if (res_bits < 1) {
    res_bits = 1;
  }
  if (res_bits > 16) {
    res_bits = 16;
  }
  const uint32_t max_duty = (1u << res_bits) - 1u;
  if (duty_pct <= 0.0f) {
    return 0;
  }
  if (duty_pct >= 100.0f) {
    return max_duty;
  }
  return (uint32_t)((duty_pct / 100.0f) * (float)max_duty + 0.5f);
}
