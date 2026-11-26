#pragma once

#include <Arduino.h>

// Board functions served by the keyboard controller (the STM32 at I2C 0x1F that
// also delivers key events): screen and keyboard backlight, and the battery gauge.
// Register reads answer with two bytes, [register, value]; writes set bit 7 of the
// register number and send the value.
namespace EricBoard {
// Screen backlight PWM. The controller rounds down to steps of 16 and keeps it
// within 16..240, so the screen never goes fully dark.
// Both setters retry, then read the register back; `applied` (optional) gets the
// value the controller reports. They return false when it never answered.
bool setScreenBacklight(uint8_t value, uint8_t *applied = nullptr);

// Keyboard backlight PWM. The controller rounds down to steps of 32; under 32 or
// over 240 is off.
bool setKeyboardBacklight(uint8_t value, uint8_t *applied = nullptr);

// The backlight levels the controller is using now.
bool readScreenBacklight(uint8_t &value);
bool readKeyboardBacklight(uint8_t &value);

// Raw two-byte reply to a read of `reg`, for diagnosing controller firmware that
// answers differently. Returns false when the transfer itself failed.
bool readRaw(uint8_t reg, uint8_t &first, uint8_t &second);

// Battery charge in percent and whether it is charging. Returns false when the
// controller does not answer.
bool readBattery(uint8_t &percent, bool &charging);
}
