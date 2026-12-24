#pragma once

#include <stdint.h>

#include "pwm_map.h"

enum class Profile : uint8_t { Fridge = 0, Freezer = 1 };

enum class Mode : uint8_t {
  BootWait = 0,
  Normal,
  Boost,
  Defrost,
  FailsafeBypass,
  SensorStale
};

enum class Command : uint8_t {
  None = 0,
  ToggleBoost,
  ToggleDefrost,
  ToggleFailsafe,
  EnterBoost,
  EnterDefrost,
  EnterFailsafe,
  EnterNormal
};

struct ControllerConfig {
  Profile profile;
  float setpoint_f;
  float hysteresis_f;
  uint32_t min_on_s;
  uint32_t min_off_s;
  uint32_t stale_s;
  uint32_t boost_timeout_s;
  uint32_t defrost_timeout_s;
  PwmCalTable pwm_cal;
};

struct ControllerInputs {
  uint32_t now_ms;
  bool reading_valid;
  float temp_f;
  uint32_t last_reading_ms;
  bool ever_had_reading;
  Command command;
};

struct ControllerOutputs {
  Mode mode;
  bool relay_on;
  bool compressor_on;
  uint16_t target_rpm;
  float pwm_duty_pct;
  bool sensor_stale;
  bool waiting_first_reading;
};

void controller_default_config(ControllerConfig* cfg, Profile profile);

class Controller {
 public:
  Controller();

  void set_config(const ControllerConfig& cfg);
  const ControllerConfig& config() const { return cfg_; }

  void apply_command(Command cmd);
  ControllerOutputs update(const ControllerInputs& in);

  Mode mode() const { return mode_; }
  bool compressor_on() const { return compressor_on_; }
  float duty_cycle_1h_pct(uint32_t now_ms) const;

 private:
  void enter_failsafe(Mode why);
  void enter_normal();
  void enter_boost(uint32_t now_ms);
  void enter_defrost(uint32_t now_ms);
  uint16_t staged_rpm(float temp_f) const;
  bool wants_cool(float temp_f) const;
  void note_compressor(bool on, uint32_t now_ms);
  void record_duty(uint32_t now_ms);

  ControllerConfig cfg_;
  Mode mode_;
  bool compressor_on_;
  bool cooling_request_;
  uint32_t state_since_ms_;
  uint32_t compressor_since_ms_;
  uint32_t boost_since_ms_;
  uint32_t defrost_since_ms_;
  bool seen_first_reading_;
  bool boot_min_off_done_;

  static const int DUTY_WINDOW_S = 3600;
  uint8_t duty_sec_[DUTY_WINDOW_S];
  int duty_idx_;
  uint32_t duty_filled_;
  uint32_t duty_last_ms_;
  uint32_t duty_ms_acc_;
};
