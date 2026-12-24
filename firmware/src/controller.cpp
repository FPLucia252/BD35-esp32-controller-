#include "controller.h"

#include <string.h>

#include "config.h"

void controller_default_config(ControllerConfig* cfg, Profile profile) {
  if (!cfg) {
    return;
  }
  memset(cfg, 0, sizeof(*cfg));
  cfg->profile = profile;
  if (profile == Profile::Freezer) {
    cfg->setpoint_f = FREEZER_SETPOINT_F;
    cfg->hysteresis_f = FREEZER_HYST_F;
  } else {
    cfg->setpoint_f = FRIDGE_SETPOINT_F;
    cfg->hysteresis_f = FRIDGE_HYST_F;
  }
  cfg->min_on_s = DEFAULT_MIN_ON_S;
  cfg->min_off_s = DEFAULT_MIN_OFF_S;
  cfg->stale_s = DEFAULT_STALE_S;
  cfg->boost_timeout_s = BOOST_TIMEOUT_S;
  cfg->defrost_timeout_s = DEFROST_TIMEOUT_S;
  pwm_cal_set_defaults(&cfg->pwm_cal);
}

Controller::Controller()
    : mode_(Mode::BootWait),
      compressor_on_(false),
      cooling_request_(false),
      state_since_ms_(0),
      compressor_since_ms_(0),
      boost_since_ms_(0),
      defrost_since_ms_(0),
      seen_first_reading_(false),
      boot_min_off_done_(false),
      duty_idx_(0),
      duty_filled_(0),
      duty_last_ms_(0),
      duty_ms_acc_(0) {
  controller_default_config(&cfg_, Profile::Fridge);
  memset(duty_sec_, 0, sizeof(duty_sec_));
}

void Controller::set_config(const ControllerConfig& cfg) {
  cfg_ = cfg;
  if (!pwm_cal_validate(&cfg_.pwm_cal)) {
    pwm_cal_set_defaults(&cfg_.pwm_cal);
  }
  if (cfg_.hysteresis_f < 0.2f) {
    cfg_.hysteresis_f = 0.2f;
  }
}

void Controller::enter_failsafe(Mode why) {
  mode_ = why;
  compressor_on_ = false;
  cooling_request_ = false;
}

void Controller::enter_normal() { mode_ = Mode::Normal; }

void Controller::enter_boost(uint32_t now_ms) {
  mode_ = Mode::Boost;
  boost_since_ms_ = now_ms;
  cooling_request_ = true;
}

void Controller::enter_defrost(uint32_t now_ms) {
  mode_ = Mode::Defrost;
  defrost_since_ms_ = now_ms;
  compressor_on_ = false;
  cooling_request_ = false;
}

void Controller::apply_command(Command cmd) {
  // Commands are applied on the next update() so timing stays in one place.
  (void)cmd;
}

bool Controller::wants_cool(float temp_f) const {
  const float hi = cfg_.setpoint_f + cfg_.hysteresis_f;
  const float lo = cfg_.setpoint_f - cfg_.hysteresis_f;
  if (temp_f >= hi) {
    return true;
  }
  if (temp_f <= lo) {
    return false;
  }
  return cooling_request_;
}

uint16_t Controller::staged_rpm(float temp_f) const {
  const float err = temp_f - cfg_.setpoint_f;
  if (err <= 0.0f) {
    return RPM_MIN;
  }
  // Near the band, cruise slow. Far above setpoint, ramp toward 3500.
  const float near = cfg_.hysteresis_f;
  const float far = cfg_.hysteresis_f + 8.0f;
  if (err <= near) {
    const float t = err / near;
    return (uint16_t)(RPM_MIN + t * (float)(RPM_CRUISE - RPM_MIN) + 0.5f);
  }
  if (err >= far) {
    return RPM_MAX;
  }
  const float t = (err - near) / (far - near);
  return (uint16_t)(RPM_CRUISE + t * (float)(RPM_MAX - RPM_CRUISE) + 0.5f);
}

void Controller::note_compressor(bool on, uint32_t now_ms) {
  if (on != compressor_on_) {
    compressor_on_ = on;
    compressor_since_ms_ = now_ms;
  }
}

void Controller::record_duty(uint32_t now_ms) {
  if (duty_last_ms_ == 0) {
    duty_last_ms_ = now_ms;
    return;
  }
  duty_ms_acc_ += (now_ms - duty_last_ms_);
  duty_last_ms_ = now_ms;
  while (duty_ms_acc_ >= 1000u) {
    duty_ms_acc_ -= 1000u;
    duty_sec_[duty_idx_] = compressor_on_ ? 1 : 0;
    duty_idx_ = (duty_idx_ + 1) % DUTY_WINDOW_S;
    if (duty_filled_ < (uint32_t)DUTY_WINDOW_S) {
      duty_filled_++;
    }
  }
}

float Controller::duty_cycle_1h_pct(uint32_t now_ms) const {
  (void)now_ms;
  if (duty_filled_ == 0) {
    return 0.0f;
  }
  uint32_t on = 0;
  for (uint32_t i = 0; i < duty_filled_; i++) {
    on += duty_sec_[i];
  }
  return 100.0f * (float)on / (float)duty_filled_;
}

ControllerOutputs Controller::update(const ControllerInputs& in) {
  ControllerOutputs out;
  memset(&out, 0, sizeof(out));

  if (in.ever_had_reading) {
    seen_first_reading_ = true;
  }

  const bool stale =
      seen_first_reading_ && ((in.now_ms - in.last_reading_ms) > (cfg_.stale_s * 1000u));
  const bool waiting = !seen_first_reading_;

  if (in.command == Command::ToggleFailsafe) {
    if (mode_ == Mode::FailsafeBypass) {
      enter_normal();
    } else {
      enter_failsafe(Mode::FailsafeBypass);
    }
  } else if (in.command == Command::EnterFailsafe) {
    enter_failsafe(Mode::FailsafeBypass);
  } else if (in.command == Command::EnterNormal) {
    if (!waiting && !stale) {
      enter_normal();
    }
  } else if (in.command == Command::ToggleBoost) {
    if (mode_ == Mode::Boost) {
      enter_normal();
    } else if (!waiting && !stale && mode_ != Mode::FailsafeBypass) {
      enter_boost(in.now_ms);
    }
  } else if (in.command == Command::EnterBoost) {
    if (!waiting && !stale && mode_ != Mode::FailsafeBypass) {
      enter_boost(in.now_ms);
    }
  } else if (in.command == Command::ToggleDefrost) {
    if (mode_ == Mode::Defrost) {
      enter_normal();
    } else if (!waiting && !stale && mode_ != Mode::FailsafeBypass) {
      enter_defrost(in.now_ms);
    }
  } else if (in.command == Command::EnterDefrost) {
    if (!waiting && !stale && mode_ != Mode::FailsafeBypass) {
      enter_defrost(in.now_ms);
    }
  }

  if (waiting) {
    enter_failsafe(Mode::BootWait);
  } else if (mode_ == Mode::FailsafeBypass) {
    enter_failsafe(Mode::FailsafeBypass);
  } else if (stale) {
    enter_failsafe(Mode::SensorStale);
  } else if (mode_ == Mode::BootWait || mode_ == Mode::SensorStale) {
    enter_normal();
  }

  if (mode_ == Mode::Boost) {
    const bool timed_out = (in.now_ms - boost_since_ms_) >= (cfg_.boost_timeout_s * 1000u);
    const bool cold_enough =
        in.reading_valid && (in.temp_f <= (cfg_.setpoint_f - BOOST_EXIT_BELOW_SETPOINT_F));
    if (timed_out || cold_enough) {
      enter_normal();
    }
  }

  if (mode_ == Mode::Defrost) {
    const bool timed_out = (in.now_ms - defrost_since_ms_) >= (cfg_.defrost_timeout_s * 1000u);
    if (timed_out) {
      enter_normal();
    }
  }

  const bool in_control = (mode_ == Mode::Normal || mode_ == Mode::Boost || mode_ == Mode::Defrost);

  if (!in_control) {
    note_compressor(false, in.now_ms);
    record_duty(in.now_ms);
    out.mode = mode_;
    out.relay_on = false;
    out.compressor_on = false;
    out.target_rpm = 0;
    out.pwm_duty_pct = 0.0f;
    out.sensor_stale = stale;
    out.waiting_first_reading = waiting;
    return out;
  }

  if (mode_ == Mode::Defrost) {
    note_compressor(false, in.now_ms);
    record_duty(in.now_ms);
    out.mode = mode_;
    out.relay_on = true;
    out.compressor_on = false;
    out.target_rpm = 0;
    out.pwm_duty_pct = 0.0f;
    out.sensor_stale = false;
    out.waiting_first_reading = false;
    return out;
  }

  if (in.reading_valid) {
    cooling_request_ = wants_cool(in.temp_f);
    if (mode_ == Mode::Boost) {
      cooling_request_ = true;
    }
  }

  const uint32_t min_on_ms = cfg_.min_on_s * 1000u;
  const uint32_t min_off_ms = cfg_.min_off_s * 1000u;
  const uint32_t held_ms = in.now_ms - compressor_since_ms_;

  if (compressor_on_) {
    if (!cooling_request_ && held_ms >= min_on_ms) {
      note_compressor(false, in.now_ms);
    }
  } else {
    const bool off_ok = boot_min_off_done_ ? (held_ms >= min_off_ms) : true;
    if (cooling_request_ && off_ok) {
      note_compressor(true, in.now_ms);
      boot_min_off_done_ = true;
    } else if (!cooling_request_) {
      boot_min_off_done_ = true;
    }
  }

  uint16_t rpm = 0;
  float duty = 0.0f;
  if (compressor_on_) {
    rpm = (mode_ == Mode::Boost) ? RPM_MAX : staged_rpm(in.reading_valid ? in.temp_f : cfg_.setpoint_f);
    duty = rpm_to_duty_pct(&cfg_.pwm_cal, rpm, true);
  }

  record_duty(in.now_ms);

  out.mode = mode_;
  out.relay_on = true;
  out.compressor_on = compressor_on_;
  out.target_rpm = rpm;
  out.pwm_duty_pct = duty;
  out.sensor_stale = false;
  out.waiting_first_reading = false;
  return out;
}
