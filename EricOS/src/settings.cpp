#include <Arduino.h>
#include <SD.h>
#include <strings.h>
#include "settings.h"
#include "board.h"
#include "storage.h"
#include "audio_engine.h"

namespace {
constexpr char SettingsPath[] = "/ERIC/SETTINGS.CFG";
// Screen: the controller keeps PWM within 16..240 in steps of 16; eight levels of
// 30 land on distinct steps (16, 48, ... 240).
constexpr uint8_t BacklightStep = 30;
// Keyboard: the controller works in steps of 32 and treats anything over 240 as off,
// so four evenly spaced steps that it applies exactly (0 is off).
constexpr uint8_t KeylightPwm[EricSettings::KeylightMax + 1] = {0, 32, 96, 160, 224};
int controllerReply = -2;   // -2: nothing sent yet
// Whether a brightness is known to apply: read from the controller, the settings
// file or the user. On the original controller firmware it cannot be read, and
// without a file the controller's own level is left alone.
bool brightnessKnown = false;

EricSettings::Values values;

uint8_t keylightFromPwm(uint8_t pwm) {
  uint8_t best = 0;
  for (uint8_t i = 1; i <= EricSettings::KeylightMax; ++i) {
    if (abs(static_cast<int>(pwm) - KeylightPwm[i]) < abs(static_cast<int>(pwm) - KeylightPwm[best])) best = i;
  }
  return best;
}

uint8_t levelFromPwm(uint8_t pwm, uint8_t minLevel, uint8_t maxLevel) {
  uint8_t level = static_cast<uint8_t>((pwm + BacklightStep / 2) / BacklightStep);
  if (level < minLevel) level = minLevel;
  if (level > maxLevel) level = maxLevel;
  return level;
}

bool applyNumber(const char *line, const char *key, uint8_t minValue, uint8_t maxValue, uint8_t &out) {
  const size_t length = strlen(key);
  if (strncasecmp(line, key, length) != 0) return false;
  const char *digits = line + length;
  if (*digits < '0' || *digits > '9') return false;
  const long value = strtol(digits, nullptr, 10);
  if (value < minValue || value > maxValue) return false;
  out = static_cast<uint8_t>(value);
  return true;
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
  brightnessKnown = false;
  bool brightnessFromFile = false;
  const bool backlightRead = EricBoard::readScreenBacklight(pwm);
  if (backlightRead) { values.brightness = levelFromPwm(pwm, BrightnessMin, BrightnessMax); brightnessKnown = true; }
  if (EricBoard::readKeyboardBacklight(pwm)) values.keylight = keylightFromPwm(pwm);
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
        if (applyNumber(line, "BRIGHTNESS=", BrightnessMin, BrightnessMax, values.brightness)) brightnessKnown = brightnessFromFile = true;
        applyNumber(line, "KEYLIGHT=", 0, KeylightMax, values.keylight);
        applyNumber(line, "VOLUME=", 0, VolumeMax, values.volume);
        uint8_t minutes = 0;
        if (applyNumber(line, "DIM=", 0, 255, minutes)) {
          // Take the nearest choice at or above what the file asks for.
          uint8_t index = DimChoices - 1;
          for (uint8_t i = 0; i < DimChoices; ++i) {
            if (DimMinutes[i] >= minutes) { index = i; break; }
          }
          values.dim = index;
        }
        const char *colour = nullptr;
        if (strncmp(line, "COLOUR=", 7) == 0) colour = line + 7;
        else if (strncmp(line, "COLOR=", 6) == 0) colour = line + 6;
        if (colour) {
          while (*colour == ' ') ++colour;
          for (uint8_t i = 0; i < ColourChoices; ++i) {
            if (strncasecmp(colour, Colours[i].name, strlen(Colours[i].name)) == 0) { values.colour = i; break; }
          }
        }
        applyNumber(line, "ROLLSCAN=", 0, 1, values.rollScan);
        applyNumber(line, "BOOTSOUND=", 0, 1, values.bootSound);
        applyNumber(line, "KEYCLICK=", 0, 1, values.keyClick);
        if (strncasecmp(line, "SCANLINES=", 10) == 0) {
          for (uint8_t i = 0; i < ScanlineChoices; ++i) {
            if (strncasecmp(line + 10, ScanlineNames[i], strlen(ScanlineNames[i])) == 0) { values.scanlines = i; break; }
          }
        }
      }
      file.close();
    }
  }
  // The controller keeps its PWM across a Pico reset, so after a crash while the
  // screen was dimmed it reads back as the dim step. Don't adopt that as the level.
  if (backlightRead && !brightnessFromFile && pwm <= 16) values.brightness = Values().brightness;
  applyAll();
}

bool save() {
  if (!EricStorage::isReady()) return false;
  if (!SD.exists("/ERIC") && !SD.mkdir("/ERIC")) return false;
  SD.remove(SettingsPath);
  File file = SD.open(SettingsPath, FILE_WRITE);
  if (!file) return false;
  file.print("# E.R.I.C. settings. BRIGHTNESS 1-8, KEYLIGHT 0-4, VOLUME 0-10, DIM minutes (0 = off),\n");
  file.print("# COLOUR GREEN, AMBER, WHITE or CYAN, SCANLINES OFF, FAINT, LIGHT or HEAVY,\n");
  file.print("# ROLLSCAN, BOOTSOUND and KEYCLICK 1 (on) or 0 (off).\n");
  // An unknown brightness is not saved, so it never overrides the controller's own.
  if (brightnessKnown) { file.print("BRIGHTNESS="); file.print(values.brightness); file.print("\n"); }
  file.print("KEYLIGHT="); file.print(values.keylight); file.print("\n");
  file.print("VOLUME="); file.print(values.volume); file.print("\n");
  file.print("DIM="); file.print(DimMinutes[values.dim]); file.print("\n");
  file.print("COLOUR="); file.print(Colours[values.colour].name); file.print("\n");
  file.print("SCANLINES="); file.print(ScanlineNames[values.scanlines]); file.print("\n");
  file.print("ROLLSCAN="); file.print(values.rollScan); file.print("\n");
  file.print("BOOTSOUND="); file.print(values.bootSound); file.print("\n");
  file.print("KEYCLICK="); file.print(values.keyClick); file.print("\n");
  file.close();
  return true;
}

bool applyBrightness() {
  brightnessKnown = true;
  uint8_t applied = 0;
  const bool ok = EricBoard::setScreenBacklight(static_cast<uint8_t>(values.brightness * BacklightStep), &applied);
  controllerReply = ok ? applied : -1;
  return ok;
}

bool applyKeylight() {
  uint8_t applied = 0;
  const bool ok = EricBoard::setKeyboardBacklight(KeylightPwm[values.keylight], &applied);
  controllerReply = ok ? applied : -1;
  return ok;
}

int lastControllerReply() {
  return controllerReply;
}

float volumeGain() {
  return static_cast<float>(values.volume) / VolumeMax;
}

void applyVolume() {
  // SetGain only scales samples, so it is safe while audio is playing.
  EricAudioEngine::output().SetGain(volumeGain());
  EricAudioEngine::synthOutput().SetGain(volumeGain());
}

bool canDim() { return brightnessKnown; }

void setDimmed(bool dimmed) {
  if (!brightnessKnown) return;
  // 16 is the controller's lowest visible step; restoring goes through
  // applyBrightness() so the settings page still reports the real level.
  if (dimmed) EricBoard::setScreenBacklight(16);
  else applyBrightness();
}

uint32_t dimDelayMs() { return DimMinutes[values.dim] * 60000UL; }

void applyAll() {
  if (brightnessKnown) applyBrightness();
  if (EricBoard::hasKeyboardLight()) applyKeylight();
  applyVolume();
}
}
