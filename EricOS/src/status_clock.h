#pragma once

#include <Arduino.h>

// Wall clock for the status bar. Time comes from NTP once Wi-Fi is up; the zone and
// 12/24-hour format come from /ERIC/CLOCK.CFG (written with UTC and comments the
// first time a card is present):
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
}
