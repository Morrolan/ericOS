#include <Arduino.h>
#include <SD.h>
#include <hardware/structs/watchdog.h>
#include "diagnostics.h"

namespace {
constexpr char LogDir[] = "/ERIC";
constexpr char BootLogPath[] = "/ERIC/BOOT.LOG";
constexpr char HeartbeatPath[] = "/ERIC/HEARTBT.LOG";
constexpr char HeartbeatOldPath[] = "/ERIC/HEARTBT.OLD";
constexpr char ConfigPath[] = "/ERIC/DIAG.CFG";
constexpr uint32_t HeartbeatPeriodMs = 60000UL;
constexpr uint32_t HeartbeatLogLimit = 65536UL;
constexpr uint32_t WatchdogMs = 16000UL;   // RP2350 maximum is about 16.7 s

// Scratch 0-3 are free: the Pico SDK's watchdog_reboot() uses 4-7.
constexpr uint32_t ScratchMagic = 0xE41C0D1A;
constexpr uint8_t ScratchMagicSlot = 0;
constexpr uint8_t ScratchUptimeSlot = 1;
constexpr uint8_t ScratchHeapSlot = 2;
constexpr uint8_t ScratchAppSlot = 3;   // first four characters of the app name

RP2040::resetReason_t resetReason = RP2040::UNKNOWN_RESET;
bool previousValid = false;
uint32_t previousUptime = 0;
int previousHeap = 0;
char previousApp[5] = "";

bool loggingEnabled = false;
bool watchdogOn = false;
int lowestHeap = 0x7FFFFFFF;
int lastHeap = 0;
uint32_t lastSampleAt = 0;
uint32_t lastHeartbeatAt = 0;

const char *reasonName(RP2040::resetReason_t reason) {
  switch (reason) {
    case RP2040::PWRON_RESET: return "POWER ON";
    case RP2040::RUN_PIN_RESET: return "RUN PIN";
    case RP2040::SOFT_RESET: return "SOFTWARE";
    case RP2040::WDT_RESET: return "WATCHDOG";
    case RP2040::DEBUG_RESET: return "DEBUG";
    case RP2040::GLITCH_RESET: return "POWER GLITCH";
    case RP2040::BROWNOUT_RESET: return "BROWNOUT";
    default: return "UNKNOWN";
  }
}

bool ensureDir() {
  return SD.exists(LogDir) || SD.mkdir(LogDir);
}

void appendLine(const char *path, const char *line) {
  if (!ensureDir()) return;
  File file = SD.open(path, FILE_WRITE);   // FILE_WRITE appends on this core
  if (!file) return;
  file.print(line);
  file.print("\n");
  file.close();
}

void readConfig() {
  File file = SD.open(ConfigPath, FILE_READ);
  if (!file) return;
  char line[32];
  while (file.available()) {
    size_t length = 0;
    while (file.available()) {
      const int value = file.read();
      if (value < 0 || value == '\n') break;
      if (length + 1 < sizeof(line)) line[length++] = static_cast<char>(value);
    }
    while (length && line[length - 1] == '\r') --length;
    line[length] = '\0';
    if (strncasecmp(line, "WATCHDOG=", 9) == 0) watchdogOn = line[9] == '1';
  }
  file.close();
}

void sampleHeap() {
  lastHeap = rp2040.getFreeHeap();
  if (lastHeap < lowestHeap) lowestHeap = lastHeap;
}
}

namespace EricDiagnostics {
void captureReset() {
  resetReason = rp2040.getResetReason();
  previousValid = watchdog_hw->scratch[ScratchMagicSlot] == ScratchMagic && resetReason != RP2040::PWRON_RESET;
  if (previousValid) {
    previousUptime = watchdog_hw->scratch[ScratchUptimeSlot];
    previousHeap = static_cast<int>(watchdog_hw->scratch[ScratchHeapSlot]);
    const uint32_t packed = watchdog_hw->scratch[ScratchAppSlot];
    memcpy(previousApp, &packed, 4);
    previousApp[4] = '\0';
  }
  watchdog_hw->scratch[ScratchMagicSlot] = ScratchMagic;
  watchdog_hw->scratch[ScratchUptimeSlot] = 0;
  sampleHeap();
}

// Reads DIAG.CFG and writes the boot line. Runs at boot, or later when the card
// first becomes usable, so a card that mounts late still gets the reset record.
void startLogging() {
  loggingEnabled = true;
  readConfig();
  {
    char line[112];
    if (previousValid) {
      char uptime[16];
      formatUptime(previousUptime, uptime, sizeof(uptime));
      snprintf(line, sizeof(line), "BOOT reset=%s previous_uptime=%s previous_app=%s previous_heap=%d watchdog=%s",
               reasonName(resetReason), uptime, previousApp, previousHeap, watchdogOn ? "on" : "off");
    } else {
      snprintf(line, sizeof(line), "BOOT reset=%s watchdog=%s", reasonName(resetReason), watchdogOn ? "on" : "off");
    }
    appendLine(BootLogPath, line);
  }
  if (watchdogOn) rp2040.wdt_begin(WatchdogMs);
}

void begin(bool sdReady) {
  if (sdReady) startLogging();
  lastSampleAt = lastHeartbeatAt = millis();
}

void service(const char *appName, bool sdAllowed) {
  if (watchdogOn) rp2040.wdt_reset();
  const uint32_t now = millis();
  if (now - lastSampleAt < 1000UL) return;
  lastSampleAt = now;
  sampleHeap();
  watchdog_hw->scratch[ScratchUptimeSlot] = uptimeSeconds();
  watchdog_hw->scratch[ScratchHeapSlot] = static_cast<uint32_t>(lastHeap);
  uint32_t packed = 0;
  strncpy(reinterpret_cast<char *>(&packed), appName ? appName : "", 4);
  watchdog_hw->scratch[ScratchAppSlot] = packed;

  if (!sdAllowed) return;
  if (!loggingEnabled) {
    startLogging();
    return;
  }
  if (now - lastHeartbeatAt < HeartbeatPeriodMs) return;
  lastHeartbeatAt = now;
  if (!ensureDir()) return;
  File existing = SD.open(HeartbeatPath, FILE_READ);
  if (existing) {
    const uint32_t size = existing.size();
    existing.close();
    if (size > HeartbeatLogLimit) {
      SD.remove(HeartbeatOldPath);
      SD.rename(HeartbeatPath, HeartbeatOldPath);
    }
  }
  char uptime[16];
  formatUptime(uptimeSeconds(), uptime, sizeof(uptime));
  char line[96];
  snprintf(line, sizeof(line), "%s app=%s heap=%d min_heap=%d", uptime, appName ? appName : "?", lastHeap, lowestHeap);
  appendLine(HeartbeatPath, line);
}

const char *resetReasonName() { return reasonName(resetReason); }
uint32_t uptimeSeconds() { return millis() / 1000UL; }
int freeHeap() { return lastHeap; }
int minFreeHeap() { return lowestHeap; }
bool watchdogEnabled() { return watchdogOn; }

void formatUptime(uint32_t seconds, char *out, size_t outSize) {
  const uint32_t days = seconds / 86400UL;
  const uint32_t hours = (seconds / 3600UL) % 24;
  const uint32_t minutes = (seconds / 60UL) % 60;
  const uint32_t secs = seconds % 60;
  if (days) snprintf(out, outSize, "%luD %02lu:%02lu:%02lu", (unsigned long)days, (unsigned long)hours, (unsigned long)minutes, (unsigned long)secs);
  else snprintf(out, outSize, "%02lu:%02lu:%02lu", (unsigned long)hours, (unsigned long)minutes, (unsigned long)secs);
}
}
