#pragma once

#include <stddef.h>
#include <stdint.h>

static const size_t PWM_CAL_MAX_POINTS = 8;

struct PwmCalPoint {
  uint16_t rpm;
  float duty_pct;
};

struct PwmCalTable {
  PwmCalPoint points[PWM_CAL_MAX_POINTS];
  size_t count;
};

void pwm_cal_set_defaults(PwmCalTable* table);
bool pwm_cal_validate(const PwmCalTable* table);

// Inverted 101N0212 map: compressor off is 0% duty. When running, higher RPM
// means lower duty, because 100% duty is Q2 fully on (about 0 ohm, 2000 RPM).
float rpm_to_duty_pct(const PwmCalTable* table, uint16_t rpm, bool compressor_on);

uint16_t duty_pct_to_rpm(const PwmCalTable* table, float duty_pct);

uint32_t duty_pct_to_ledc(float duty_pct, int res_bits);
