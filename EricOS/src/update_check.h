#pragma once

#include <Arduino.h>

// Asks GitHub for the newest ericOS release and compares it with this firmware.
// Nothing is downloaded or installed: S.Y.S.T.E.M. only says whether there is a
// newer version and where to get it.
namespace EricUpdate {
enum class Result : uint8_t { NotChecked, UpToDate, Newer, Failed };

// Blocks for a few seconds, at most about fifteen (Wi-Fi must be connected); the
// optional watchdog is fed meanwhile. The outcome stays
// available from the functions below until the next check.
Result check();
Result result();
// The newest release's tag, such as "v1.8", once a check has succeeded.
const char *latestTag();
// Why the last check failed, in short uppercase words.
const char *failure();
// Where releases are published, as "GITHUB.COM/OWNER/REPO/RELEASES".
const char *releasesPage();
}
