#pragma once

#include <Arduino.h>

// Board functions served by the keyboard controller (the STM32 at I2C 0x1F that
// also delivers key events): screen and keyboard backlight, and the battery gauge.
// Register reads answer with two bytes, [register, value]; writes set bit 7 of the
// register number and send the value.
namespace EricBoard {
// Screen backlight PWM, 0..255. The controller rounds to its own step size and
// never turns the screen fully off.
bool setScreenBacklight(uint8_t value);

// Keyboard backlight PWM, 0..255; 0 is off.
bool setKeyboardBacklight(uint8_t value);

// The backlight levels the controller is using now.
bool readScreenBacklight(uint8_t &value);
bool readKeyboardBacklight(uint8_t &value);

// Battery charge in percent and whether it is charging. Returns false when the
// controller does not answer.
bool readBattery(uint8_t &percent, bool &charging);
}
