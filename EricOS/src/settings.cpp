#include <Arduino.h>
#include <SD.h>
#include "settings.h"
#include "board.h"
#include "storage.h"
#include "audio_engine.h"

namespace {
constexpr char SettingsPath[] = "/ERIC/SETTINGS.CFG";
// The controller's backlight PWM tops out at 240, so the steps divide that range.
constexpr uint8_t BacklightStep = 30;

EricSettings::Values values;

uint8_t levelFromPwm(uint8_t pwm, uint8_t minLevel, uint8_t maxLevel) {
  uint8_t level = static_cast<uint8_t>((pwm + BacklightStep / 2) / BacklightStep);
  if (level < minLevel) level = minLevel;
  if (level > maxLevel) level = maxLevel;
  return level;
}

void applyNumber(const char *line, const char *key, uint8_t minValue, uint8_t maxValue, uint8_t &out) {
  const size_t length = strlen(key);
  if (strncasecmp(line, key, length) != 0) return;
  const char *digits = line + length;
  if (*digits < '0' || *digits > '9') return;
  const long value = strtol(digits, nullptr, 10);
  if (value >= minValue && value <= maxValue) out = static_cast<uint8_t>(value);
}
}

namespace EricSettings {
Values &current() {
  return values;
}

void load() {
  values = Values();
  // Without a settings file, keep whatever backlight the controller already has, so
  // the first boot of this firmware changes nothing visible.
  uint8_t pwm = 0;
  if (EricBoard::readScreenBacklight(pwm)) values.brightness = levelFromPwm(pwm, BrightnessMin, BrightnessMax);
  if (EricBoard::readKeyboardBacklight(pwm)) values.keylight = levelFromPwm(pwm, 0, KeylightMax);
  if (EricStorage::isReady()) {
    File file = SD.open(SettingsPath, FILE_READ);
    if (file) {
      char line[48];
      while (file.available()) {
        size_t length = 0;
        while (file.available()) {
          const int value = file.read();
          if (value < 0 || value == '\n') break;
          if (length + 1 < sizeof(line)) line[length++] = static_cast<char>(value);
        }
        while (length && line[length - 1] == '\r') --length;
        line[length] = '\0';
        applyNumber(line, "BRIGHTNESS=", BrightnessMin, BrightnessMax, values.brightness);
        applyNumber(line, "KEYLIGHT=", 0, KeylightMax, values.keylight);
        applyNumber(line, "VOLUME=", 0, VolumeMax, values.volume);
      }
      file.close();
    }
  }
  applyAll();
}

bool save() {
  if (!EricStorage::isReady()) return false;
  if (!SD.exists("/ERIC") && !SD.mkdir("/ERIC")) return false;
  SD.remove(SettingsPath);
  File file = SD.open(SettingsPath, FILE_WRITE);
  if (!file) return false;
  file.print("# E.R.I.C. settings. BRIGHTNESS 1-8, KEYLIGHT 0-8, VOLUME 0-10.\n");
  file.print("BRIGHTNESS="); file.print(values.brightness); file.print("\n");
  file.print("KEYLIGHT="); file.print(values.keylight); file.print("\n");
  file.print("VOLUME="); file.print(values.volume); file.print("\n");
  file.close();
  return true;
}

void applyBrightness() {
  EricBoard::setScreenBacklight(static_cast<uint8_t>(values.brightness * BacklightStep));
}

void applyKeylight() {
  EricBoard::setKeyboardBacklight(static_cast<uint8_t>(values.keylight * BacklightStep));
}

float volumeGain() {
  return static_cast<float>(values.volume) / VolumeMax;
}

void applyVolume() {
  // SetGain only scales samples, so it is safe while audio is playing.
  EricAudioEngine::output().SetGain(volumeGain());
  EricAudioEngine::synthOutput().SetGain(volumeGain());
}

void applyAll() {
  applyBrightness();
  applyKeylight();
  applyVolume();
}
}
