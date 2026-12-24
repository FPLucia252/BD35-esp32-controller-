#include "button.h"

#include "config.h"

ButtonDecoder::ButtonDecoder()
    : stable_pressed_(false),
      last_raw_(false),
      last_change_ms_(0),
      press_start_ms_(0),
      tracking_(false) {}

ButtonEvent ButtonDecoder::update(bool raw_pressed, uint32_t now_ms) {
  if (raw_pressed != last_raw_) {
    last_raw_ = raw_pressed;
    last_change_ms_ = now_ms;
  }

  if ((now_ms - last_change_ms_) < BUTTON_DEBOUNCE_MS) {
    return ButtonEvent::None;
  }

  if (raw_pressed != stable_pressed_) {
    stable_pressed_ = raw_pressed;
    if (stable_pressed_) {
      tracking_ = true;
      press_start_ms_ = now_ms;
      return ButtonEvent::None;
    }

    if (!tracking_) {
      return ButtonEvent::None;
    }
    tracking_ = false;
    const uint32_t held = now_ms - press_start_ms_;
    if (held >= BUTTON_VERY_LONG_MIN_MS) {
      return ButtonEvent::VeryLong;
    }
    if (held >= BUTTON_LONG_MIN_MS) {
      return ButtonEvent::Long;
    }
    if (held < BUTTON_SHORT_MAX_MS) {
      return ButtonEvent::Short;
    }
    return ButtonEvent::None;
  }

  return ButtonEvent::None;
}

Command ButtonDecoder::event_to_command(ButtonEvent ev) const {
  switch (ev) {
    case ButtonEvent::Short:
      return Command::ToggleBoost;
    case ButtonEvent::Long:
      return Command::ToggleDefrost;
    case ButtonEvent::VeryLong:
      return Command::ToggleFailsafe;
    case ButtonEvent::None:
    default:
      return Command::None;
  }
}
