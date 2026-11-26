#pragma once

#include <Arduino.h>

// User settings, kept on the SD card in /ERIC/SETTINGS.CFG as KEY=value lines:
//
//   BRIGHTNESS=6   screen backlight, 1..8
//   KEYLIGHT=0     keyboard backlight, 0 (off)..4
//   VOLUME=8       audio level for S.O.U.N.D., R.A.D.I.O. and T.R.A.C.K.S., 0..10
//
// Missing or out-of-range values keep their defaults; the backlight defaults are the
// levels the keyboard controller already has.
namespace EricSettings {
constexpr uint8_t BrightnessMin = 1;
constexpr uint8_t BrightnessMax = 8;
constexpr uint8_t KeylightMax = 4;
constexpr uint8_t VolumeMax = 10;

struct Values {
  uint8_t brightness = 6;
  uint8_t keylight = 0;
  uint8_t volume = 8;   // 8/10 matches the gain the firmware always used
};

Values &current();

// Read the file (no card or no file keeps the defaults), then apply.
void load();
bool save();

// Push the current values to the backlights and audio outputs.
// The backlight setters return false when the keyboard controller did not answer.
bool applyBrightness();
bool applyKeylight();

// What the controller reported after the last backlight write, for the settings
// page: the PWM value (as sent, on firmware that cannot confirm it), -1 when it
// did not answer, -2 before any write.
int lastControllerReply();
void applyVolume();
void applyAll();

// Audio gain for the current volume, 0.0..1.0.
float volumeGain();
}
