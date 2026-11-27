#include "crt_display.h"

#include <hardware/gpio.h>

namespace {
constexpr uint8_t CASET = 0x2A;
constexpr uint8_t PASET = 0x2B;
constexpr uint8_t RAMWR = 0x2C;
constexpr uint8_t RAMRD = 0x2E;

uint8_t addSaturate(uint8_t value, uint8_t add) {
  const uint16_t sum = static_cast<uint16_t>(value) + add;
  return sum > 0xFC ? 0xFC : static_cast<uint8_t>(sum);
}
}

void CrtDisplay::rawCommand(uint8_t command) {
  gpio_put(dc, 0);
  spi_write_blocking(port, &command, 1);
  gpio_put(dc, 1);
}

void CrtDisplay::rawWindow(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t command) {
  const uint16_t x0 = x + _xStart, x1 = x0 + w - 1;
  const uint16_t y0 = y + _yStart, y1 = y0 + h - 1;
  const uint8_t columns[4] = {static_cast<uint8_t>(x0 >> 8), static_cast<uint8_t>(x0), static_cast<uint8_t>(x1 >> 8), static_cast<uint8_t>(x1)};
  const uint8_t rows[4] = {static_cast<uint8_t>(y0 >> 8), static_cast<uint8_t>(y0), static_cast<uint8_t>(y1 >> 8), static_cast<uint8_t>(y1)};
  rawCommand(CASET);
  spi_write_blocking(port, columns, 4);
  rawCommand(PASET);
  spi_write_blocking(port, rows, 4);
  rawCommand(command);
  forgetWindow();   // the library's idea of the window is now wrong
}

bool CrtDisplay::rawRead(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t *out, size_t length, uint8_t skip) {
  if (!port || dc == 0xFF || cs == 0xFF) return false;
  gpio_put(cs, 0);
  rawWindow(x, y, w, h, RAMRD);
  // Reads need a much slower clock than writes.
  const uint32_t writeBaud = spi_get_baudrate(port);
  spi_set_baudrate(port, ReadBaud);
  uint8_t dummy[4];
  if (skip) spi_read_blocking(port, 0x00, dummy, skip);
  spi_read_blocking(port, 0x00, out, length);
  gpio_put(cs, 1);
  spi_set_baudrate(port, writeBaud);
  return true;
}

void CrtDisplay::rawWrite(int16_t x, int16_t y, uint16_t w, uint16_t h, const uint8_t *data, size_t length, bool selectChip) {
  if (selectChip) gpio_put(cs, 0);
  rawWindow(x, y, w, h, RAMWR);
  spi_write_blocking(port, data, length);
  if (selectChip) gpio_put(cs, 1);
}

bool CrtDisplay::selfTest() {
  readbackOk = false;
  if (!port || dc == 0xFF || cs == 0xFF) return false;
  // Four distinct pixels, as the panel stores them (6 bits per colour, left-aligned).
  static const uint8_t Pattern[12] = {0xFC, 0x00, 0x84, 0x00, 0xFC, 0x48, 0xA8, 0x54, 0xFC, 0x24, 0xC0, 0x00};
  rawWrite(0, 0, 4, 1, Pattern, sizeof(Pattern), true);
  // Read with no dummy byte skipped, then look for where the pattern starts:
  // panels differ in how many dummy bytes come first.
  uint8_t back[sizeof(Pattern) + 4];
  rawRead(0, 0, 4, 1, back, sizeof(back) - 0, 0);
  for (uint8_t skip = 0; skip <= 4; ++skip) {
    bool same = true;
    for (uint8_t i = 0; i < sizeof(Pattern) && same; ++i) same = (back[skip + i] & 0xFC) == Pattern[i];
    if (same) { readSkip = skip; readbackOk = true; break; }
  }
  static const uint8_t Black[12] = {};
  rawWrite(0, 0, 4, 1, Black, sizeof(Black), true);
  return readbackOk;
}

void CrtDisplay::restoreBand(bool selectChip) {
  if (!bandSaved) return;
  bandSaved = false;
  const uint16_t w = width() > BandMaxWidth ? BandMaxWidth : width();
  rawWrite(0, bandY, w, BandRows, bandBytes, static_cast<size_t>(w) * BandRows * 3, selectChip);
}

void CrtDisplay::hideRollingBand() {
  restoreBand(true);
  bandY = 0;
  nextStepAt = millis() + PauseMs;
}

void CrtDisplay::serviceRollingBand(uint16_t glow) {
  if (!readbackOk) return;
  const uint32_t now = millis();
  if (static_cast<int32_t>(now - nextStepAt) < 0) return;
  const uint16_t w = width() > BandMaxWidth ? BandMaxWidth : width();
  if (bandSaved) {
    restoreBand(true);
    bandY += BandRows;
  }
  if (bandY + BandRows > height()) {   // end of a sweep: rest, then start again at the top
    bandY = 0;
    nextStepAt = now + PauseMs;
    return;
  }
  const size_t length = static_cast<size_t>(w) * BandRows * 3;
  rawRead(0, bandY, w, BandRows, bandBytes, length, readSkip);
  bandSaved = true;
  // The glow as the panel's 6-bit-per-colour bytes, added to what is there.
  const uint8_t add[3] = {static_cast<uint8_t>((glow >> 11) << 3), static_cast<uint8_t>(((glow >> 5) & 0x3F) << 2),
                          static_cast<uint8_t>((glow & 0x1F) << 3)};
  gpio_put(cs, 0);
  rawWindow(0, bandY, w, BandRows, RAMWR);
  uint8_t chunk[96];
  for (size_t i = 0; i < length; i += sizeof(chunk)) {
    const size_t n = length - i < sizeof(chunk) ? length - i : sizeof(chunk);
    for (size_t j = 0; j < n; ++j) chunk[j] = addSaturate(bandBytes[i + j] & 0xFC, add[(i + j) % 3]);
    spi_write_blocking(port, chunk, n);
  }
  gpio_put(cs, 1);
  nextStepAt = now + StepMs;
}
