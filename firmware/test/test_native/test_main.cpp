#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "button.h"
#include "config.h"
#include "config_validate.h"
#include "controller.h"
#include "led_pattern.h"
#include "pwm_map.h"
#include "ruuvi_mac.h"
#include "ruuvi_rawv2.h"

void setUp(void) {}
void tearDown(void) {}

static void hex_to_bytes(const char* hex, uint8_t* out, size_t* len) {
  size_t n = 0;
  while (hex[0] && hex[1]) {
    unsigned int v = 0;
    sscanf(hex, "%2x", &v);
    out[n++] = (uint8_t)v;
    hex += 2;
  }
  *len = n;
}

void test_ruuvi_positive_fridge_temp(void) {
  uint8_t buf[32];
  size_t len = 0;
  hex_to_bytes("0512FC5394C37C0004FFFC040CAC364200CDCBB8334C884F", buf, &len);
  RuuviRawV2 d;
  TEST_ASSERT_TRUE(ruuvi_decode_rawv2(buf, len, &d));
  TEST_ASSERT_TRUE(d.temp_valid);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 24.3f, d.temp_c);
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 75.74f, c_to_f(d.temp_c));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.977f, d.battery_v);
  TEST_ASSERT_EQUAL_INT(4, d.tx_power_dbm);
  TEST_ASSERT_EQUAL_UINT16(205, d.sequence);
}

void test_ruuvi_with_company_id(void) {
  uint8_t buf[40];
  size_t len = 0;
  hex_to_bytes("99040512FC5394C37C0004FFFC040CAC364200CDCBB8334C884F", buf, &len);
  RuuviRawV2 d;
  TEST_ASSERT_TRUE(ruuvi_decode_rawv2(buf, len, &d));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 24.3f, d.temp_c);
}

void test_ruuvi_negative_freezer_temp(void) {
  // -18.000 C = -3600 counts = 0xF1F0
  uint8_t buf[32];
  size_t len = 0;
  hex_to_bytes("05F1F05394C37C0004FFFC040CAC364200CDCBB8334C884F", buf, &len);
  RuuviRawV2 d;
  TEST_ASSERT_TRUE(ruuvi_decode_rawv2(buf, len, &d));
  TEST_ASSERT_TRUE(d.temp_valid);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, -18.0f, d.temp_c);
  TEST_ASSERT_FLOAT_WITHIN(0.05f, -0.4f, c_to_f(d.temp_c));
}

void test_ruuvi_invalid_and_short(void) {
  uint8_t buf[32];
  size_t len = 0;
  hex_to_bytes("058000FFFFFFFF800080008000FFFFFFFFFFFFFFFFFFFFFF", buf, &len);
  RuuviRawV2 d;
  TEST_ASSERT_FALSE(ruuvi_decode_rawv2(buf, len, &d));

  uint8_t shortpkt[8] = {0x05, 0x12, 0xFC, 0x00, 0x00, 0x00, 0x00, 0x00};
  TEST_ASSERT_FALSE(ruuvi_decode_rawv2(shortpkt, sizeof(shortpkt), &d));

  uint8_t wrong_fmt[24];
  memset(wrong_fmt, 0, sizeof(wrong_fmt));
  wrong_fmt[0] = 0x03;
  TEST_ASSERT_FALSE(ruuvi_decode_rawv2(wrong_fmt, sizeof(wrong_fmt), &d));
}

void test_pwm_inverted_mapping(void) {
  PwmCalTable t;
  pwm_cal_set_defaults(&t);
  TEST_ASSERT_TRUE(pwm_cal_validate(&t));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, rpm_to_duty_pct(&t, 0, false));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, rpm_to_duty_pct(&t, 2000, false));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 100.0f, rpm_to_duty_pct(&t, 2000, true));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 72.0f, rpm_to_duty_pct(&t, 2500, true));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 44.0f, rpm_to_duty_pct(&t, 3000, true));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 16.0f, rpm_to_duty_pct(&t, 3500, true));
  TEST_ASSERT_FLOAT_WITHIN(0.6f, 86.0f, rpm_to_duty_pct(&t, 2250, true));
  TEST_ASSERT_EQUAL_UINT16(2000, duty_pct_to_rpm(&t, 100.0f));
  TEST_ASSERT_EQUAL_UINT16(3500, duty_pct_to_rpm(&t, 16.0f));
  TEST_ASSERT_EQUAL_UINT16(0, duty_pct_to_rpm(&t, 0.0f));
  TEST_ASSERT_EQUAL_UINT32(1023, duty_pct_to_ledc(100.0f, 10));
  TEST_ASSERT_EQUAL_UINT32(0, duty_pct_to_ledc(0.0f, 10));
}

static ControllerInputs make_in(uint32_t now, float temp_f, uint32_t last, bool ever, Command cmd) {
  ControllerInputs in;
  memset(&in, 0, sizeof(in));
  in.now_ms = now;
  in.reading_valid = ever;
  in.temp_f = temp_f;
  in.last_reading_ms = last;
  in.ever_had_reading = ever;
  in.command = cmd;
  return in;
}

void test_boot_stays_failsafe_until_first_reading(void) {
  Controller c;
  ControllerOutputs o = c.update(make_in(0, 0, 0, false, Command::None));
  TEST_ASSERT_EQUAL(Mode::BootWait, o.mode);
  TEST_ASSERT_FALSE(o.relay_on);
  TEST_ASSERT_FALSE(o.compressor_on);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, o.pwm_duty_pct);
}

void test_hysteresis_and_short_cycle(void) {
  Controller c;
  ControllerConfig cfg;
  controller_default_config(&cfg, Profile::Fridge);
  cfg.min_on_s = 180;
  cfg.min_off_s = 180;
  c.set_config(cfg);

  // First reading warm: start cooling right away after boot.
  ControllerOutputs o = c.update(make_in(1000, 40.0f, 1000, true, Command::None));
  TEST_ASSERT_EQUAL(Mode::Normal, o.mode);
  TEST_ASSERT_TRUE(o.relay_on);
  TEST_ASSERT_TRUE(o.compressor_on);

  // Drop below low band, but min ON is 180 s so it must keep running.
  o = c.update(make_in(1000 + 30000, 35.0f, 1000 + 30000, true, Command::None));
  TEST_ASSERT_TRUE(o.compressor_on);

  // After min ON, satisfied temp turns compressor off, relay stays in control.
  o = c.update(make_in(1000 + 181000, 35.0f, 1000 + 181000, true, Command::None));
  TEST_ASSERT_FALSE(o.compressor_on);
  TEST_ASSERT_TRUE(o.relay_on);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, o.pwm_duty_pct);

  // Warm again before min OFF expires: stay off.
  o = c.update(make_in(1000 + 181000 + 30000, 40.0f, 1000 + 181000 + 30000, true, Command::None));
  TEST_ASSERT_FALSE(o.compressor_on);

  // After min OFF, start again.
  o = c.update(make_in(1000 + 181000 + 181000, 40.0f, 1000 + 181000 + 181000, true, Command::None));
  TEST_ASSERT_TRUE(o.compressor_on);
}

void test_freezer_hysteresis_band(void) {
  Controller c;
  ControllerConfig cfg;
  controller_default_config(&cfg, Profile::Freezer);
  cfg.min_on_s = 0;
  cfg.min_off_s = 0;
  c.set_config(cfg);

  ControllerOutputs o = c.update(make_in(10, 3.0f, 10, true, Command::None));
  TEST_ASSERT_TRUE(o.compressor_on);

  o = c.update(make_in(20, 1.0f, 20, true, Command::None));
  TEST_ASSERT_TRUE(o.compressor_on);  // still inside +/- 2 F hold band

  o = c.update(make_in(30, -2.1f, 30, true, Command::None));
  TEST_ASSERT_FALSE(o.compressor_on);
}

void test_boost_auto_exit_on_temp_and_timeout(void) {
  Controller c;
  ControllerConfig cfg;
  controller_default_config(&cfg, Profile::Fridge);
  cfg.min_on_s = 0;
  cfg.min_off_s = 0;
  cfg.boost_timeout_s = 3600;
  c.set_config(cfg);

  ControllerOutputs o = c.update(make_in(1000, 40.0f, 1000, true, Command::None));
  TEST_ASSERT_TRUE(o.compressor_on);

  o = c.update(make_in(2000, 40.0f, 2000, true, Command::EnterBoost));
  TEST_ASSERT_EQUAL(Mode::Boost, o.mode);
  TEST_ASSERT_EQUAL_UINT16(3500, o.target_rpm);
  TEST_ASSERT_FLOAT_WITHIN(0.2f, 16.0f, o.pwm_duty_pct);

  // Exit when temp reaches setpoint - 1.5 F = 35.5 F
  o = c.update(make_in(3000, 35.5f, 3000, true, Command::None));
  TEST_ASSERT_EQUAL(Mode::Normal, o.mode);

  o = c.update(make_in(4000, 40.0f, 4000, true, Command::EnterBoost));
  TEST_ASSERT_EQUAL(Mode::Boost, o.mode);
  o = c.update(make_in(4000 + 3600u * 1000u, 39.0f, 4000 + 3600u * 1000u, true, Command::None));
  TEST_ASSERT_EQUAL(Mode::Normal, o.mode);
}

void test_defrost_timeout(void) {
  Controller c;
  ControllerConfig cfg;
  controller_default_config(&cfg, Profile::Fridge);
  cfg.min_on_s = 0;
  cfg.min_off_s = 0;
  cfg.defrost_timeout_s = 4u * 3600u;
  c.set_config(cfg);

  c.update(make_in(1000, 38.0f, 1000, true, Command::None));
  ControllerOutputs o = c.update(make_in(2000, 38.0f, 2000, true, Command::EnterDefrost));
  TEST_ASSERT_EQUAL(Mode::Defrost, o.mode);
  TEST_ASSERT_TRUE(o.relay_on);
  TEST_ASSERT_FALSE(o.compressor_on);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, o.pwm_duty_pct);

  o = c.update(make_in(2000 + 4u * 3600u * 1000u, 38.0f, 2000 + 4u * 3600u * 1000u, true, Command::None));
  TEST_ASSERT_EQUAL(Mode::Normal, o.mode);
}

void test_sensor_dropout_failsafe(void) {
  Controller c;
  ControllerConfig cfg;
  controller_default_config(&cfg, Profile::Fridge);
  cfg.min_on_s = 0;
  cfg.min_off_s = 0;
  cfg.stale_s = 600;
  c.set_config(cfg);

  ControllerOutputs o = c.update(make_in(1000, 40.0f, 1000, true, Command::None));
  TEST_ASSERT_TRUE(o.relay_on);
  TEST_ASSERT_TRUE(o.compressor_on);

  o = c.update(make_in(1000 + 601000, 40.0f, 1000, true, Command::None));
  TEST_ASSERT_EQUAL(Mode::SensorStale, o.mode);
  TEST_ASSERT_FALSE(o.relay_on);
  TEST_ASSERT_FALSE(o.compressor_on);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, o.pwm_duty_pct);
  TEST_ASSERT_TRUE(o.sensor_stale);
}

void test_failsafe_bypass_releases_relay(void) {
  Controller c;
  ControllerConfig cfg;
  controller_default_config(&cfg, Profile::Fridge);
  cfg.min_on_s = 0;
  cfg.min_off_s = 0;
  c.set_config(cfg);
  c.update(make_in(1000, 40.0f, 1000, true, Command::None));
  ControllerOutputs o = c.update(make_in(2000, 40.0f, 2000, true, Command::EnterFailsafe));
  TEST_ASSERT_EQUAL(Mode::FailsafeBypass, o.mode);
  TEST_ASSERT_FALSE(o.relay_on);
}

void test_button_press_timing(void) {
  ButtonDecoder b;

  // Idle high (not pressed)
  TEST_ASSERT_EQUAL(ButtonEvent::None, b.update(false, 0));

  // Short press: 400 ms
  TEST_ASSERT_EQUAL(ButtonEvent::None, b.update(true, 100));
  TEST_ASSERT_EQUAL(ButtonEvent::None, b.update(true, 160));  // debounce done, press starts
  TEST_ASSERT_EQUAL(ButtonEvent::None, b.update(false, 560));
  TEST_ASSERT_EQUAL(ButtonEvent::Short, b.update(false, 620));
  TEST_ASSERT_EQUAL(Command::ToggleBoost, b.event_to_command(ButtonEvent::Short));

  // Bounce shorter than 50 ms is ignored
  TEST_ASSERT_EQUAL(ButtonEvent::None, b.update(true, 700));
  TEST_ASSERT_EQUAL(ButtonEvent::None, b.update(false, 720));
  TEST_ASSERT_EQUAL(ButtonEvent::None, b.update(false, 780));

  // Long press: 3.2 s
  TEST_ASSERT_EQUAL(ButtonEvent::None, b.update(true, 1000));
  TEST_ASSERT_EQUAL(ButtonEvent::None, b.update(true, 1060));
  TEST_ASSERT_EQUAL(ButtonEvent::None, b.update(false, 4260));
  TEST_ASSERT_EQUAL(ButtonEvent::Long, b.update(false, 4320));
  TEST_ASSERT_EQUAL(Command::ToggleDefrost, b.event_to_command(ButtonEvent::Long));

  // Very long press: 8.2 s
  TEST_ASSERT_EQUAL(ButtonEvent::None, b.update(true, 5000));
  TEST_ASSERT_EQUAL(ButtonEvent::None, b.update(true, 5060));
  TEST_ASSERT_EQUAL(ButtonEvent::None, b.update(false, 13260));
  TEST_ASSERT_EQUAL(ButtonEvent::VeryLong, b.update(false, 13320));
  TEST_ASSERT_EQUAL(Command::ToggleFailsafe, b.event_to_command(ButtonEvent::VeryLong));

  // Dead zone 1.5 s to 3.0 s does nothing
  TEST_ASSERT_EQUAL(ButtonEvent::None, b.update(true, 14000));
  TEST_ASSERT_EQUAL(ButtonEvent::None, b.update(true, 14060));
  TEST_ASSERT_EQUAL(ButtonEvent::None, b.update(false, 16060));
  TEST_ASSERT_EQUAL(ButtonEvent::None, b.update(false, 16120));
}

void test_led_patterns(void) {
  TEST_ASSERT_EQUAL(LedPattern::Off, led_pattern_for(Mode::BootWait, true, false, false));
  TEST_ASSERT_EQUAL(LedPattern::Off, led_pattern_for(Mode::FailsafeBypass, false, false, false));
  TEST_ASSERT_EQUAL(LedPattern::IdleDim, led_pattern_for(Mode::Normal, false, false, false));
  TEST_ASSERT_EQUAL(LedPattern::Breathe, led_pattern_for(Mode::Normal, false, false, true));
  TEST_ASSERT_EQUAL(LedPattern::DoubleBlink, led_pattern_for(Mode::Boost, false, false, true));
  TEST_ASSERT_EQUAL(LedPattern::SlowBlink, led_pattern_for(Mode::Defrost, false, false, false));
  TEST_ASSERT_EQUAL(LedPattern::FastFlash, led_pattern_for(Mode::SensorStale, false, true, false));
}

void test_led_pwm_duty(void) {
  LedDriveConfig cfg;
  cfg.brightness_pct = 100;
  cfg.night_dim = false;

  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, led_duty_pct(LedPattern::Off, 0, cfg));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 20.0f, led_duty_pct(LedPattern::IdleDim, 1234, cfg));

  float bmin = 1000.0f;
  float bmax = -1.0f;
  for (uint32_t t = 0; t < 3500; t += 50) {
    const float d = led_duty_pct(LedPattern::Breathe, t, cfg);
    if (d < bmin) {
      bmin = d;
    }
    if (d > bmax) {
      bmax = d;
    }
    TEST_ASSERT_TRUE(d >= 14.5f && d <= 100.5f);
  }
  TEST_ASSERT_FLOAT_WITHIN(1.0f, 15.0f, bmin);
  TEST_ASSERT_FLOAT_WITHIN(1.0f, 100.0f, bmax);

  TEST_ASSERT_FLOAT_WITHIN(0.05f, 100.0f, led_duty_pct(LedPattern::SlowBlink, 0, cfg));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 0.0f, led_duty_pct(LedPattern::SlowBlink, 1000, cfg));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 100.0f, led_duty_pct(LedPattern::SlowBlink, 2000, cfg));

  TEST_ASSERT_FLOAT_WITHIN(0.05f, 100.0f, led_duty_pct(LedPattern::DoubleBlink, 0, cfg));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 0.0f, led_duty_pct(LedPattern::DoubleBlink, 150, cfg));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 100.0f, led_duty_pct(LedPattern::DoubleBlink, 250, cfg));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 0.0f, led_duty_pct(LedPattern::DoubleBlink, 400, cfg));

  TEST_ASSERT_FLOAT_WITHIN(0.05f, 100.0f, led_duty_pct(LedPattern::FastFlash, 0, cfg));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 0.0f, led_duty_pct(LedPattern::FastFlash, 100, cfg));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 100.0f, led_duty_pct(LedPattern::FastFlash, 200, cfg));

  cfg.brightness_pct = 80;
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 16.0f, led_duty_pct(LedPattern::IdleDim, 0, cfg));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 80.0f, led_duty_pct(LedPattern::SlowBlink, 0, cfg));

  cfg.night_dim = true;
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 4.0f, led_duty_pct(LedPattern::IdleDim, 0, cfg));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 20.0f, led_duty_pct(LedPattern::SlowBlink, 0, cfg));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 0.0f, led_duty_pct(LedPattern::Off, 0, cfg));

  TEST_ASSERT_EQUAL_UINT8(5, led_clamp_brightness(1));
  TEST_ASSERT_EQUAL_UINT8(100, led_clamp_brightness(140));
  TEST_ASSERT_EQUAL_UINT8(42, led_clamp_brightness(42));
}

void test_mac_specific_filters_other_tags(void) {
  char locked[18] = "";
  TEST_ASSERT_TRUE(ruuvi_mac_accept("AA:BB:CC:DD:EE:01", locked, sizeof(locked), "aa:bb:cc:dd:ee:01"));
  TEST_ASSERT_FALSE(ruuvi_mac_accept("AA:BB:CC:DD:EE:01", locked, sizeof(locked), "AA:BB:CC:DD:EE:02"));
  TEST_ASSERT_EQUAL_STRING("", locked);
}

void test_mac_zero_locks_onto_first_valid_tag(void) {
  char locked[18] = "";
  TEST_ASSERT_TRUE(ruuvi_mac_accept("00:00:00:00:00:00", locked, sizeof(locked), "11:22:33:44:55:66"));
  TEST_ASSERT_EQUAL_STRING("11:22:33:44:55:66", locked);
  TEST_ASSERT_FALSE(ruuvi_mac_accept("00:00:00:00:00:00", locked, sizeof(locked), "AA:BB:CC:DD:EE:FF"));
  TEST_ASSERT_EQUAL_STRING("11:22:33:44:55:66", locked);
  TEST_ASSERT_TRUE(ruuvi_mac_accept("00:00:00:00:00:00", locked, sizeof(locked), "11:22:33:44:55:66"));
}

void test_config_bounds_validation(void) {
  TEST_ASSERT_TRUE(config_setpoint_valid(-20.0f));
  TEST_ASSERT_TRUE(config_setpoint_valid(60.0f));
  TEST_ASSERT_TRUE(config_setpoint_valid(37.0f));
  TEST_ASSERT_FALSE(config_setpoint_valid(-20.1f));
  TEST_ASSERT_FALSE(config_setpoint_valid(60.1f));

  TEST_ASSERT_TRUE(config_hysteresis_valid(0.5f));
  TEST_ASSERT_TRUE(config_hysteresis_valid(10.0f));
  TEST_ASSERT_FALSE(config_hysteresis_valid(0.49f));
  TEST_ASSERT_FALSE(config_hysteresis_valid(10.1f));
  TEST_ASSERT_FALSE(config_hysteresis_valid(0.2f));

  TEST_ASSERT_TRUE(config_led_brightness_valid(5));
  TEST_ASSERT_TRUE(config_led_brightness_valid(100));
  TEST_ASSERT_FALSE(config_led_brightness_valid(4));
  TEST_ASSERT_FALSE(config_led_brightness_valid(101));

  TEST_ASSERT_TRUE(api_token_authorized("", "anything"));
  TEST_ASSERT_TRUE(api_token_authorized("boat-token", "boat-token"));
  TEST_ASSERT_FALSE(api_token_authorized("boat-token", "nope"));
  TEST_ASSERT_FALSE(api_token_authorized("boat-token", ""));
}

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  UNITY_BEGIN();
  RUN_TEST(test_ruuvi_positive_fridge_temp);
  RUN_TEST(test_ruuvi_with_company_id);
  RUN_TEST(test_ruuvi_negative_freezer_temp);
  RUN_TEST(test_ruuvi_invalid_and_short);
  RUN_TEST(test_pwm_inverted_mapping);
  RUN_TEST(test_boot_stays_failsafe_until_first_reading);
  RUN_TEST(test_hysteresis_and_short_cycle);
  RUN_TEST(test_freezer_hysteresis_band);
  RUN_TEST(test_boost_auto_exit_on_temp_and_timeout);
  RUN_TEST(test_defrost_timeout);
  RUN_TEST(test_sensor_dropout_failsafe);
  RUN_TEST(test_failsafe_bypass_releases_relay);
  RUN_TEST(test_button_press_timing);
  RUN_TEST(test_led_patterns);
  RUN_TEST(test_led_pwm_duty);
  RUN_TEST(test_mac_specific_filters_other_tags);
  RUN_TEST(test_mac_zero_locks_onto_first_valid_tag);
  RUN_TEST(test_config_bounds_validation);
  return UNITY_END();
}
