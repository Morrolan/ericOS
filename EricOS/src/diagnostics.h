#pragma once

#include <Arduino.h>

// Crash diagnostics.
//
// * /ERIC/BOOT.LOG gets one line per boot with the chip's reset reason. After a
//   watchdog or software reset it also records how long the previous run lasted,
//   which app was open and the free heap, carried across the reset in the
//   watchdog scratch registers (they survive every reset except power-on).
// * /ERIC/HEARTBT.LOG gets a line every minute: uptime, open app, free heap and
//   the lowest free heap seen. After a freeze and a power cycle its last lines
//   show what the device was doing and whether memory was running out. It is
//   rotated to HEARTBT.OLD at 64 KB.
// * WATCHDOG=1 in /ERIC/DIAG.CFG enables a 16 s hardware watchdog, so a freeze
//   reboots and is logged as WATCHDOG instead of hanging. It is off by default:
//   joining Wi-Fi by hand can block for up to 30 s, which would trip it.
namespace EricDiagnostics {
// Call first in setup(): captures the reset reason and the previous run's state.
void captureReset();

// Call once the SD card is mounted: writes the boot line and reads DIAG.CFG.
void begin(bool sdReady);

// Call every loop(). Feeds the watchdog; once a second samples the heap and
// updates the scratch registers; once a minute appends a heartbeat when
// sdAllowed (pass false while another core may be reading the card).
void service(const char *appName, bool sdAllowed);

const char *resetReasonName();
uint32_t uptimeSeconds();
int freeHeap();
int minFreeHeap();
bool watchdogEnabled();

// "1D 02:03:04" or "02:03:04".
void formatUptime(uint32_t seconds, char *out, size_t outSize);
}
