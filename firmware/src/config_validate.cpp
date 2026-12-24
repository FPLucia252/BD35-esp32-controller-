#include "config_validate.h"

#include <math.h>
#include <string.h>

bool config_setpoint_valid(float setpoint_f) {
  if (!isfinite(setpoint_f)) {
    return false;
  }
  return setpoint_f >= CONFIG_SETPOINT_MIN_F && setpoint_f <= CONFIG_SETPOINT_MAX_F;
}

bool config_hysteresis_valid(float hysteresis_f) {
  if (!isfinite(hysteresis_f)) {
    return false;
  }
  return hysteresis_f >= CONFIG_HYST_MIN_F && hysteresis_f <= CONFIG_HYST_MAX_F;
}

bool config_led_brightness_valid(int led_brightness_pct) {
  return led_brightness_pct >= CONFIG_LED_BRI_MIN && led_brightness_pct <= CONFIG_LED_BRI_MAX;
}

bool api_token_authorized(const char* configured_token, const char* provided_token) {
  if (!configured_token || configured_token[0] == '\0') {
    return true;
  }
  if (!provided_token) {
    return false;
  }
  return strcmp(configured_token, provided_token) == 0;
}
