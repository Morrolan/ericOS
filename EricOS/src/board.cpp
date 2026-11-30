#include <Arduino.h>
#include <Wire.h>
#include "board.h"
#include "eric_config.h"

namespace {
constexpr uint8_t RegVersion = 0x01;
constexpr uint8_t RegScreenBacklight = 0x05;
constexpr uint8_t RegKeyboardBacklight = 0x0A;
constexpr uint8_t RegBattery = 0x0B;
constexpr uint8_t WriteFlag = 0x80;
constexpr uint8_t ChargingFlag = 0x80;

EricBoard::Firmware detected = EricBoard::Firmware::NoAnswer;
uint8_t version = 0;

// Raw two-byte reply to a read of reg. Only call for registers the detected
// firmware handles without side effects.
bool readReply(uint8_t reg, uint8_t &first, uint8_t &second) {
  Wire1.beginTransmission(EricConfig::KbdAddress);
  Wire1.write(reg);
  if (Wire1.endTransmission(true) != 0) return false;
  // Same settle time the key FIFO read uses: the controller prepares its reply
  // in the receive interrupt.
  delayMicroseconds(250);
  if (Wire1.requestFrom((int)EricConfig::KbdAddress, 2, true) != 2) return false;
  first = Wire1.read();
  second = Wire1.read();
  return true;
}

bool readRegister(uint8_t reg, uint8_t &value) {
  uint8_t echoed = 0;
  if (!readReply(reg, echoed, value)) return false;
  return echoed == reg;
}

// The controller can miss a transaction that arrives straight after the key-FIFO
// read (settings keys are handled immediately after one), so pause and retry.
bool sendWrite(uint8_t reg, uint8_t value) {
  constexpr uint8_t Attempts = 3;
  for (uint8_t attempt = 0; attempt < Attempts; ++attempt) {
    delayMicroseconds(500);
    Wire1.beginTransmission(EricConfig::KbdAddress);
    Wire1.write(static_cast<uint8_t>(reg | WriteFlag));
    Wire1.write(value);
    if (Wire1.endTransmission(true) == 0) return true;
    delay(2);
  }
  return false;
}

bool writeAndConfirm(uint8_t reg, uint8_t value, uint8_t *applied) {
  if (!sendWrite(reg, value)) return false;
  // Changing the PWM takes the controller a moment before its next reply.
  delay(2);
  uint8_t readBack = 0;
  if (!readRegister(reg, readBack)) return false;
  if (applied) *applied = readBack;
  return true;
}
}

namespace EricBoard {
Firmware begin() {
  // The controller may still be starting when the Pico boots; give it a few tries.
  for (uint8_t attempt = 0; attempt < 5; ++attempt) {
    uint8_t first = 0, second = 0;
    if (readReply(RegKeyboardBacklight, first, second)) {
      detected = first == RegKeyboardBacklight ? Firmware::Newer : Firmware::Original;
      break;
    }
    delay(20);
  }
  if (detected == Firmware::Newer) {
    uint8_t first = 0, second = 0;
    if (readReply(RegVersion, first, second)) version = second;
  }
  return detected;
}

Firmware firmware() { return detected; }
uint8_t firmwareVersion() { return version; }
bool hasKeyboardLight() { return detected == Firmware::Newer; }
bool hasBattery() { return detected == Firmware::Newer; }
bool canReadBacklight() { return detected == Firmware::Newer; }

bool setScreenBacklight(uint8_t value, uint8_t *applied) {
  if (detected == Firmware::Newer) return writeAndConfirm(RegScreenBacklight, value, applied);
  // Original firmware (or no answer at boot): write only. A read-back would set
  // the backlight from junk.
  if (!sendWrite(RegScreenBacklight, value)) return false;
  if (applied) *applied = value;
  return true;
}

bool setKeyboardBacklight(uint8_t value, uint8_t *applied) {
  if (!hasKeyboardLight()) return false;
  return writeAndConfirm(RegKeyboardBacklight, value, applied);
}

bool readScreenBacklight(uint8_t &value) {
  if (!canReadBacklight()) return false;
  return readRegister(RegScreenBacklight, value);
}

bool readKeyboardBacklight(uint8_t &value) {
  if (!hasKeyboardLight()) return false;
  return readRegister(RegKeyboardBacklight, value);
}

bool readBattery(uint8_t &percent, bool &charging) {
  if (!hasBattery()) return false;
  uint8_t raw = 0;
  if (!readRegister(RegBattery, raw)) return false;
  charging = (raw & ChargingFlag) != 0;
  percent = raw & static_cast<uint8_t>(~ChargingFlag);
  if (percent > 100) percent = 100;
  return true;
}
}
