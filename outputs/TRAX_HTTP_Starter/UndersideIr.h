#pragma once
#include <Arduino.h>

#ifndef TRAX_IR_LEFT_PIN
#define TRAX_IR_LEFT_PIN -1
#endif
#ifndef TRAX_IR_RIGHT_PIN
#define TRAX_IR_RIGHT_PIN -1
#endif
#ifndef TRAX_IR_ACTIVE_LOW
#define TRAX_IR_ACTIVE_LOW true
#endif

constexpr bool validIrPin(int pin) {
  return pin == -1 || pin == 2 || pin == 12 || pin == 15;
}
static_assert(validIrPin(TRAX_IR_LEFT_PIN) && validIrPin(TRAX_IR_RIGHT_PIN),
              "IR inputs require a verified spare GPIO: 2, 12, or 15");
static_assert(TRAX_IR_LEFT_PIN == -1 || TRAX_IR_LEFT_PIN != TRAX_IR_RIGHT_PIN,
              "IR inputs require distinct pins");

inline const char* irDetectionJson(int pin) {
  if (pin < 0) return "null";
  return digitalRead(pin) == (TRAX_IR_ACTIVE_LOW ? LOW : HIGH) ? "true" : "false";
}
