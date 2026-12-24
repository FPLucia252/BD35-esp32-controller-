#pragma once

#include <stdint.h>

#include "controller.h"

enum class ButtonEvent : uint8_t { None = 0, Short, Long, VeryLong };

class ButtonDecoder {
 public:
  ButtonDecoder();

  // raw_pressed is true when the pin reads LOW (active-low button to GND).
  ButtonEvent update(bool raw_pressed, uint32_t now_ms);

  Command event_to_command(ButtonEvent ev) const;

 private:
  bool stable_pressed_;
  bool last_raw_;
  uint32_t last_change_ms_;
  uint32_t press_start_ms_;
  bool tracking_;
};
