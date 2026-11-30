#pragma once

#include <Arduino.h>

// Wall clock for the status bar. Time comes from NTP once Wi-Fi is up; the zone and
// 12/24-hour format come from /ERIC/CLOCK.CFG (written with UTC and comments the
// first time a card is present), and can be changed on the settings page:
//
//   TZ=GMT0BST,M3.5.0/1,M10.5.0   POSIX time zone string, DST rules included
//   24H=1                         1 for 13:05, 0 for 1:05P
namespace EricClock {
// Call from loop(): starts NTP when Wi-Fi connects and reads the config once a card
// is ready. Cheap when there is nothing to do.
void service(bool sdReady);

// True once NTP has set the time.
bool valid();

// Local time as "13:05" or " 1:05P" (always 6 characters, padded on the left);
// "" while the time is unknown. Returns the minute it describes, so callers can
// redraw only when it changes (-1 while unknown).
int32_t format(char *out, size_t size);

// Time zones the settings page offers, west to east. CLOCK.CFG can hold any other
// POSIX zone; the settings page shows that as custom.
struct Zone {
  const char *label;   // at most 23 characters
  const char *tz;
};
constexpr Zone Zones[] = {
  {"HONOLULU", "HST10"},
  {"ALASKA", "AKST9AKDT,M3.2.0,M11.1.0"},
  {"US PACIFIC", "PST8PDT,M3.2.0,M11.1.0"},
  {"US MOUNTAIN", "MST7MDT,M3.2.0,M11.1.0"},
  {"ARIZONA", "MST7"},
  {"US CENTRAL", "CST6CDT,M3.2.0,M11.1.0"},
  {"US EASTERN", "EST5EDT,M3.2.0,M11.1.0"},
  {"ATLANTIC (HALIFAX)", "AST4ADT,M3.2.0,M11.1.0"},
  {"NEWFOUNDLAND", "NST3:30NDT,M3.2.0,M11.1.0"},
  {"SAO PAULO / B. AIRES", "BRT3"},
  {"UTC", "UTC0"},
  {"UK / IRELAND", "GMT0BST,M3.5.0/1,M10.5.0"},
  {"CENTRAL EUROPE", "CET-1CEST,M3.5.0,M10.5.0/3"},
  {"EASTERN EUROPE", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
  {"SOUTH AFRICA", "SAST-2"},
  {"MOSCOW / ISTANBUL", "MSK-3"},
  {"DUBAI", "GST-4"},
  {"INDIA", "IST-5:30"},
  {"BANGKOK / JAKARTA", "ICT-7"},
  {"CHINA/SINGAPORE/PERTH", "CST-8"},
  {"JAPAN / KOREA", "JST-9"},
  {"ADELAIDE", "ACST-9:30ACDT,M10.1.0,M4.1.0/3"},
  {"BRISBANE", "AEST-10"},
  {"SYDNEY / MELBOURNE", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
  {"NEW ZEALAND", "NZST-12NZDT,M9.5.0,M4.1.0/3"},
};
constexpr uint8_t ZoneCount = sizeof(Zones) / sizeof(Zones[0]);

// The POSIX zone in use, and its place in Zones (-1 for one only CLOCK.CFG names).
const char *zone();
int zoneIndex();
// Its Zones label, or "CUSTOM (CLOCK.CFG)".
const char *zoneLabel();
// Moves to the previous (direction < 0) or next zone in Zones and applies it.
void stepZone(int direction);
bool twentyFourHour();
void setTwentyFourHour(bool on);
// Writes CLOCK.CFG when the zone or format changed; true when nothing needed saving.
bool save();
}
