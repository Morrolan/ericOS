#pragma once

#include <Arduino.h>

// User settings, kept on the SD card in /ERIC/SETTINGS.CFG as KEY=value lines:
//
//   BRIGHTNESS=6   screen backlight, 1..8
//   KEYLIGHT=0     keyboard backlight, 0 (off)..4
//   VOLUME=8       audio level for S.O.U.N.D., R.A.D.I.O. and T.R.A.C.K.S., 0..10
//   DIM=2          minutes without a key press before the screen dims; 0 = never
//   COLOUR=GREEN   screen colour: GREEN, AMBER, WHITE or CYAN (COLOR= works too)
//   SCANLINES=OFF  CRT scanlines: OFF, FAINT, LIGHT or HEAVY
//   ROLLSCAN=0     rolling scanline sweeping down the screen, 1 = on, 0 = off
//   BOOTSOUND=1    start-up chirp, 1 = on, 0 = off
//   KEYCLICK=0     click on each key press, 1 = on, 0 = off
//
// Missing or out-of-range values keep their defaults; the backlight defaults are the
// levels the keyboard controller already has.
namespace EricSettings {
constexpr uint8_t BrightnessMin = 1;
constexpr uint8_t BrightnessMax = 8;
constexpr uint8_t KeylightMax = 4;
constexpr uint8_t VolumeMax = 10;
// The screen-dim choices, in minutes; Values::dim is an index into this.
constexpr uint8_t DimMinutes[] = {0, 1, 2, 5, 10, 30};
constexpr uint8_t DimChoices = sizeof(DimMinutes);
// Screen colours, after the phosphors of old monochrome monitors. Every colour on
// screen is a brightness of the chosen one. Values::colour is an index into this.
struct Phosphor {
  const char *name;
  uint8_t r, g, b;
};
constexpr Phosphor Colours[] = {
  {"GREEN", 0, 255, 0},     // P1, the original E.R.I.C. look
  {"AMBER", 255, 176, 0},   // P3
  {"WHITE", 230, 235, 255}, // P4, slightly cool
  {"CYAN", 0, 230, 255},
};
constexpr uint8_t ColourChoices = sizeof(Colours) / sizeof(Colours[0]);
// CRT scanlines: how bright every other row is drawn, out of 256 (0 = off).
// Values::scanlines is an index into these.
constexpr const char *ScanlineNames[] = {"OFF", "FAINT", "LIGHT", "HEAVY"};
constexpr uint16_t ScanlineLevels[] = {0, 208, 160, 80};
constexpr uint8_t ScanlineChoices = sizeof(ScanlineLevels) / sizeof(ScanlineLevels[0]);

struct Values {
  uint8_t brightness = 6;
  uint8_t keylight = 0;
  uint8_t volume = 8;   // 8/10 matches the gain the firmware always used
  uint8_t dim = 2;      // index into DimMinutes: 2 minutes
  uint8_t colour = 0;   // index into Colours: green
  uint8_t scanlines = 0; // index into ScanlineLevels: off
  uint8_t rollScan = 0;  // 1 = a bright band sweeps down the screen
  uint8_t bootSound = 1; // 1 = chirp at start-up
  uint8_t keyClick = 0;  // 1 = click on each key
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

// Idle dimming: drops the screen backlight to its lowest step, or puts the chosen
// brightness back. Does nothing while the brightness is unknown (the original
// controller firmware can't report it), since it could not be restored.
bool canDim();
void setDimmed(bool dimmed);
// Milliseconds without a key before dimming; 0 when dimming is off.
uint32_t dimDelayMs();

// Audio gain for the current volume, 0.0..1.0.
float volumeGain();
}
