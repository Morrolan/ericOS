#include <Arduino.h>
#include <Wire.h>
#include "board.h"
#include "eric_config.h"

namespace {
constexpr uint8_t RegScreenBacklight = 0x05;
constexpr uint8_t RegKeyboardBacklight = 0x0A;
constexpr uint8_t RegBattery = 0x0B;
constexpr uint8_t WriteFlag = 0x80;
constexpr uint8_t ChargingFlag = 0x80;

bool readRegister(uint8_t reg, uint8_t &value);

// The controller can miss a transaction that arrives straight after the key-FIFO
// read (settings keys are handled immediately after one), and a missed write is
// otherwise silent. So give it a moment, retry, and confirm by reading back:
// the controller answers with the value it actually applied after its own rounding.
bool writeRegister(uint8_t reg, uint8_t value, uint8_t *applied) {
  constexpr uint8_t Attempts = 3;
  for (uint8_t attempt = 0; attempt < Attempts; ++attempt) {
    delayMicroseconds(500);
    Wire1.beginTransmission(EricConfig::KbdAddress);
    Wire1.write(static_cast<uint8_t>(reg | WriteFlag));
    Wire1.write(value);
    if (Wire1.endTransmission(true) != 0) { delay(2); continue; }
    // Changing the PWM takes the controller a moment before its next reply.
    delay(2);
    uint8_t readBack = 0;
    if (!readRegister(reg, readBack)) { delay(2); continue; }
    if (applied) *applied = readBack;
    return true;
  }
  return false;
}

bool readRegister(uint8_t reg, uint8_t &value) {
  Wire1.beginTransmission(EricConfig::KbdAddress);
  Wire1.write(reg);
  if (Wire1.endTransmission(true) != 0) return false;
  // Same settle time the key FIFO read uses: the controller prepares its reply
  // in the receive interrupt.
  delayMicroseconds(250);
  if (Wire1.requestFrom((int)EricConfig::KbdAddress, 2, true) != 2) return false;
  const uint8_t echoed = Wire1.read();
  value = Wire1.read();
  return echoed == reg;
}
}

namespace EricBoard {
bool setScreenBacklight(uint8_t value, uint8_t *applied) {
  return writeRegister(RegScreenBacklight, value, applied);
}

bool setKeyboardBacklight(uint8_t value, uint8_t *applied) {
  return writeRegister(RegKeyboardBacklight, value, applied);
}

bool readRaw(uint8_t reg, uint8_t &first, uint8_t &second) {
  Wire1.beginTransmission(EricConfig::KbdAddress);
  Wire1.write(reg);
  if (Wire1.endTransmission(true) != 0) return false;
  delayMicroseconds(250);
  if (Wire1.requestFrom((int)EricConfig::KbdAddress, 2, true) != 2) return false;
  first = Wire1.read();
  second = Wire1.read();
  return true;
}

bool readScreenBacklight(uint8_t &value) {
  return readRegister(RegScreenBacklight, value);
}

bool readKeyboardBacklight(uint8_t &value) {
  return readRegister(RegKeyboardBacklight, value);
}

bool readBattery(uint8_t &percent, bool &charging) {
  uint8_t raw = 0;
  if (!readRegister(RegBattery, raw)) return false;
  charging = (raw & ChargingFlag) != 0;
  percent = raw & static_cast<uint8_t>(~ChargingFlag);
  if (percent > 100) percent = 100;
  return true;
}
}
