#pragma once

static const float CONFIG_SETPOINT_MIN_F = -20.0f;
static const float CONFIG_SETPOINT_MAX_F = 60.0f;
static const float CONFIG_HYST_MIN_F = 0.5f;
static const float CONFIG_HYST_MAX_F = 10.0f;
static const int CONFIG_LED_BRI_MIN = 5;
static const int CONFIG_LED_BRI_MAX = 100;

bool config_setpoint_valid(float setpoint_f);
bool config_hysteresis_valid(float hysteresis_f);
bool config_led_brightness_valid(int led_brightness_pct);

// Empty configured token means POST auth is off.
bool api_token_authorized(const char* configured_token, const char* provided_token);
