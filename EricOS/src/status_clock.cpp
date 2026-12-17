#include "status_clock.h"

#include <SD.h>
#include <WiFi.h>
#include <WiFiNTP.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

namespace {
constexpr char ConfigDir[] = "/ERIC";
constexpr char ConfigPath[] = "/ERIC/CLOCK.CFG";
// Same server as S.T.O.R.M. (time.cloudflare.com), by address so no DNS is needed.
const IPAddress NtpServer(162, 159, 200, 1);
// Anything before 2024 means NTP hasn't answered yet.
constexpr time_t ValidAfter = 1704067200;

bool configRead = false;
bool use24Hour = true;
char currentZone[64] = "UTC0";
bool changed = false;   // since CLOCK.CFG was read or written

void applyZone(const char *value) {
  snprintf(currentZone, sizeof(currentZone), "%s", value);
  setenv("TZ", currentZone, 1);
  tzset();
}

bool writeConfig() {
  if (!SD.exists(ConfigDir) && !SD.mkdir(ConfigDir)) return false;
  SD.remove(ConfigPath);
  File file = SD.open(ConfigPath, FILE_WRITE);
  if (!file) return false;
  file.println("# Status bar clock. Set from S.Y.S.T.E.M. settings, or by hand here.");
  file.println("# TZ is a POSIX time zone string, for example:");
  file.println("#   UTC0                           UTC");
  file.println("#   GMT0BST,M3.5.0/1,M10.5.0       UK and Ireland");
  file.println("#   CET-1CEST,M3.5.0,M10.5.0/3     Central Europe");
  file.println("#   EST5EDT,M3.2.0,M11.1.0         US Eastern");
  file.println("#   PST8PDT,M3.2.0,M11.1.0         US Pacific");
  file.println("#   AEST-10AEDT,M10.1.0,M4.1.0/3   Sydney");
  file.print("TZ="); file.println(currentZone);
  file.println("# 24H=1 shows 13:05, 24H=0 shows 1:05P");
  file.println(use24Hour ? "24H=1" : "24H=0");
  file.close();
  return true;
}

void readConfig() {
  if (!SD.exists(ConfigPath)) writeConfig();
  File file = SD.open(ConfigPath, FILE_READ);
  if (!file) return;
  char line[80];
  while (file.available()) {
    size_t length = file.readBytesUntil('\n', line, sizeof(line) - 1);
    while (length && (line[length - 1] == '\r' || line[length - 1] == ' ')) --length;
    line[length] = '\0';
    if (strncmp(line, "TZ=", 3) == 0 && line[3] != '\0') applyZone(line + 3);
    else if (strncmp(line, "24H=", 4) == 0) use24Hour = line[4] != '0';
  }
  file.close();
}
}

namespace EricClock {
void service(bool sdReady) {
  if (!configRead && sdReady) {
    configRead = true;
    readConfig();
  }
  if (!NTP.running() && WiFi.status() == WL_CONNECTED) NTP.begin(NtpServer);
}

bool valid() { return time(nullptr) >= ValidAfter; }

int zoneIndex() {
  for (uint8_t i = 0; i < ZoneCount; ++i) {
    if (strcmp(Zones[i].tz, currentZone) == 0) return i;
  }
  return -1;
}

const char *zone() { return currentZone; }

const char *zoneLabel() {
  const int index = zoneIndex();
  return index >= 0 ? Zones[index].label : "CUSTOM (CLOCK.CFG)";
}

void stepZone(int direction) {
  const int index = zoneIndex();
  int next;
  if (index < 0) next = direction < 0 ? ZoneCount - 1 : 0;   // leave a hand-written zone
  else next = index + (direction < 0 ? -1 : 1);
  if (next < 0 || next >= ZoneCount || next == index) return;
  applyZone(Zones[next].tz);
  changed = true;
}

bool twentyFourHour() { return use24Hour; }

void setTwentyFourHour(bool on) {
  if (on == use24Hour) return;
  use24Hour = on;
  changed = true;
}

bool save() {
  if (!changed) return true;
  if (!writeConfig()) return false;
  changed = false;
  return true;
}

int32_t format(char *out, size_t size) {
  if (size == 0) return -1;
  out[0] = '\0';
  const time_t now = time(nullptr);
  if (now < ValidAfter) return -1;
  struct tm local;
  localtime_r(&now, &local);
  if (use24Hour) {
    snprintf(out, size, " %02d:%02d", local.tm_hour, local.tm_min);
  } else {
    const int hour = local.tm_hour % 12 == 0 ? 12 : local.tm_hour % 12;
    snprintf(out, size, "%2d:%02d%c", hour, local.tm_min, local.tm_hour < 12 ? 'A' : 'P');
  }
  return static_cast<int32_t>(now / 60);
}
}
