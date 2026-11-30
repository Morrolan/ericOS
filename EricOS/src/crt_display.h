#pragma once

#include <Arduino_GFX_Library.h>
#include <hardware/spi.h>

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

  // --- Rolling scanline: a faint bright band that sweeps down the screen. ---
  // There is no copy of the screen in memory, so each step reads the rows under
  // the band back from the panel, brightens them, and puts them back when the band
  // moves on. That needs the panel's read line (MISO); selfTest() checks it.

  // The pins and SPI block the panel is on; call once after begin().
  void attachReadback(uint8_t dcPin, uint8_t csPin, spi_inst_t *spi) { dc = dcPin; cs = csPin; port = spi; }
  // Write a pattern, read it back and compare. Run once at start-up on a screen
  // that is about to be cleared. Remembers the result.
  bool selfTest();
  bool canReadBack() const { return readbackOk; }
  // Move the band on, when it is due. glow is the RGB565 colour added to the rows
  // under it. Call from loop(), between draws.
  void serviceRollingBand(uint16_t glow);
  // Put the rows under the band back and start the next sweep from the top.
  void hideRollingBand();

  void writeAddrWindow(int16_t x, int16_t y, uint16_t w, uint16_t h) override {
    // Something is about to draw over the band: put the real rows back first, so
    // the band never restores stale pixels over new drawing. (Inside the library's
    // write, so the chip select is already low.)
    if (bandSaved && y < bandY + BandRows && y + static_cast<int16_t>(h) > bandY) restoreBand(false);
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
  static constexpr uint8_t BandRows = 2;
  static constexpr uint16_t BandMaxWidth = 320;
  static constexpr uint32_t StepMs = 20;     // 2 rows every 20 ms: a sweep in about 3 s
  static constexpr uint32_t PauseMs = 3000;  // between sweeps
  static constexpr uint32_t ReadBaud = 6000000;

  void rawCommand(uint8_t command);
  void rawWindow(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t command);
  bool rawRead(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t *out, size_t length, uint8_t skip);
  void rawWrite(int16_t x, int16_t y, uint16_t w, uint16_t h, const uint8_t *data, size_t length, bool selectChip);
  void restoreBand(bool selectChip);
  void forgetWindow() { _currentX = _currentY = -1; _currentW = _currentH = 0; }

  uint8_t dc = 0xFF, cs = 0xFF;
  spi_inst_t *port = nullptr;
  bool readbackOk = false;
  uint8_t readSkip = 1;   // dummy bytes before the first pixel of a read
  bool bandSaved = false;
  int16_t bandY = 0;
  uint32_t nextStepAt = 0;
  uint8_t bandBytes[BandRows * BandMaxWidth * 3];

  uint16_t scanlineLevel = 0;
  int16_t windowY = 0;
  uint32_t windowW = 1;
  uint32_t cursor = 0;
};
