#pragma once

#include <Arduino_GFX_Library.h>

// The ILI9488 driver with optional CRT scanlines: every odd screen row is drawn
// darker. It works below the drawing calls (fills, lines, pixels and text all end
// in a window plus colour writes), so every screen gets it without changes.
// Bitmaps (photos) and the Game Boy frame go to the panel by other routes and are
// left alone; the Game Boy does its own scanlines.
class CrtDisplay : public Arduino_ILI9488_18bit {
public:
  using Arduino_ILI9488_18bit::Arduino_ILI9488_18bit;

  // Brightness of the odd rows out of 256; 0 turns scanlines off.
  void setScanlineLevel(uint16_t level) { scanlineLevel = level >= 256 ? 0 : level; }
  uint16_t scanlines() const { return scanlineLevel; }

  // An RGB565 colour at level/256 brightness.
  static uint16_t darken(uint16_t color, uint16_t level) {
    const uint16_t r = ((color >> 11) * level) >> 8;
    const uint16_t g = (((color >> 5) & 0x3F) * level) >> 8;
    const uint16_t b = ((color & 0x1F) * level) >> 8;
    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
  }

  void writeAddrWindow(int16_t x, int16_t y, uint16_t w, uint16_t h) override {
    windowY = y;
    windowW = w ? w : 1;
    cursor = 0;
    Arduino_ILI9488_18bit::writeAddrWindow(x, y, w, h);
  }

  void writePixelPreclipped(int16_t x, int16_t y, uint16_t color) override {
    if (scanlineLevel && (y & 1)) color = darken(color, scanlineLevel);
    Arduino_ILI9488_18bit::writePixelPreclipped(x, y, color);
  }

  void writeColor(uint16_t color) override {
    if (scanlineLevel && ((windowY + cursor / windowW) & 1)) color = darken(color, scanlineLevel);
    ++cursor;
    Arduino_ILI9488_18bit::writeColor(color);
  }

  void writeRepeat(uint16_t color, uint32_t len) override {
    const uint16_t dark = scanlineLevel ? darken(color, scanlineLevel) : color;
    if (dark == color) {   // off, or black
      cursor += len;
      Arduino_ILI9488_18bit::writeRepeat(color, len);
      return;
    }
    // A run at a time, to the end of each window row.
    while (len) {
      const uint32_t column = cursor % windowW;
      uint32_t run = windowW - column;
      if (run > len) run = len;
      const bool odd = (windowY + cursor / windowW) & 1;
      Arduino_ILI9488_18bit::writeRepeat(odd ? dark : color, run);
      cursor += run;
      len -= run;
    }
  }

private:
  uint16_t scanlineLevel = 0;
  int16_t windowY = 0;
  uint32_t windowW = 1;
  uint32_t cursor = 0;
};
