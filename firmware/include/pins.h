#pragma once

// carrier-v1 pin map
// J4 pin 8  = GPIO25 RELAY_EN  -> Q1 -> K1 coil
// J4 pin 9  = GPIO26 COMP_PWM  -> Q2 open collector T to C
// J4 pin 10 = GPIO27 button to GND, angel-ring switch on J8
// J4 pin 11 = GPIO14 LED PWM into a low-side MMBT3904 for the angel-ring LED

static const int PIN_RELAY_EN = 25;
static const int PIN_COMP_PWM = 26;
static const int PIN_BUTTON = 27;
static const int PIN_STATUS_LED = 14;

static const int PWM_FREQ_HZ = 5000;
static const int PWM_RES_BITS = 10;
static const int PWM_LEDC_CHANNEL = 0;

static const int LED_PWM_FREQ_HZ = 1000;
static const int LED_PWM_RES_BITS = 10;
static const int LED_LEDC_CHANNEL = 1;
