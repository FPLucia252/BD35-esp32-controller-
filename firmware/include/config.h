#pragma once

#include <stdint.h>

// Flip these if you do not have the optional illuminated button wired up.
#ifndef ENABLE_EXT_BUTTON
#define ENABLE_EXT_BUTTON 1
#endif

#ifndef ENABLE_STATUS_LED
#define ENABLE_STATUS_LED 1
#endif

// GPIO14 high turns the low-side MMBT3904 on, which lights the angel-ring LED.
#ifndef STATUS_LED_ACTIVE_HIGH
#define STATUS_LED_ACTIVE_HIGH 1
#endif

static const uint8_t DEFAULT_LED_BRIGHTNESS_PCT = 80;
static const uint8_t LED_BRIGHTNESS_MIN_PCT = 5;
static const uint8_t LED_BRIGHTNESS_MAX_PCT = 100;

static const uint32_t BUTTON_DEBOUNCE_MS = 50;
static const uint32_t BUTTON_SHORT_MAX_MS = 1500;
static const uint32_t BUTTON_LONG_MIN_MS = 3000;
static const uint32_t BUTTON_VERY_LONG_MIN_MS = 8000;

static const float FRIDGE_SETPOINT_F = 37.0f;
static const float FRIDGE_HYST_F = 1.5f;
static const float FREEZER_SETPOINT_F = 0.0f;
static const float FREEZER_HYST_F = 2.0f;

static const uint32_t DEFAULT_MIN_OFF_S = 180;
static const uint32_t DEFAULT_MIN_ON_S = 180;
static const uint32_t DEFAULT_STALE_S = 600;
static const uint32_t BOOST_TIMEOUT_S = 3600;
static const float BOOST_EXIT_BELOW_SETPOINT_F = 1.5f;
static const uint32_t DEFROST_TIMEOUT_S = 4u * 3600u;

static const uint16_t RPM_MIN = 2000;
static const uint16_t RPM_CRUISE = 2500;
static const uint16_t RPM_MAX = 3500;

static const uint32_t WDT_TIMEOUT_S = 15;
static const uint32_t WIFI_RETRY_MS = 10000;
static const uint16_t HTTP_PORT = 80;
