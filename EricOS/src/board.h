#pragma once

#include <Arduino.h>

// Board functions served by the keyboard controller (the STM32 at I2C 0x1F that
// also delivers key events): screen and keyboard backlight, and the battery gauge.
// Register reads answer with two bytes, [register, value]; writes set bit 7 of the
// register number and send the value.
//
// What is safe depends on the controller firmware, so begin() works that out:
//
//   Original (March 2025, as shipped on early units): only the screen backlight
//     register. Any access to it, read or write, sets the backlight from the
//     second byte received, so a read (one byte sent) sets junk. The battery
//     register queries the power chip inside the I2C interrupt and never answers.
//     -> screen backlight is write-only; no keyboard light, no battery.
//   April 2025 onward: keyboard light (0x0A), reads that leave the backlight
//     alone, battery from a cached value. v1.6 also answers a version register.
//
// The keyboard-light register is the probe: every firmware answers it harmlessly
// (the original with [0, 0]), and only the newer ones echo 0x0A.
namespace EricBoard {
enum class Firmware : uint8_t { NoAnswer, Original, Newer };

// Call once in setup() after Wire1 is running.
Firmware begin();
Firmware firmware();
// v1.6 and later report a version byte (0x16 = 1.6); 0 when not reported.
uint8_t firmwareVersion();

bool hasKeyboardLight();
bool hasBattery();
// Whether the screen backlight value can be read back without changing it.
bool canReadBacklight();

// Screen backlight PWM. On newer firmware the value is read back afterwards and
// `applied` (optional) gets what the controller reports (it rounds to steps of 16
// within 16..240); on the original firmware it is only written, and `applied`
// gets the value sent. Returns false when the controller did not take it.
bool setScreenBacklight(uint8_t value, uint8_t *applied = nullptr);

// Keyboard backlight PWM, newer firmware only (steps of 32; under 32 is off).
bool setKeyboardBacklight(uint8_t value, uint8_t *applied = nullptr);

// Current levels; false when unsupported or no answer.
bool readScreenBacklight(uint8_t &value);
bool readKeyboardBacklight(uint8_t &value);

// Battery charge in percent and whether it is charging; newer firmware only.
bool readBattery(uint8_t &percent, bool &charging);
}
