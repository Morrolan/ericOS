#pragma once

#include <stdint.h>



namespace EricRadio {
enum class State : unsigned char { Idle, Connecting, Playing, Failed };

bool begin();
// Reads /ERIC/RADIO.CFG when the card is ready, writing the built-in list there
// first if the file is missing. Without a card the built-in list is used. There is
// no set limit on stations: the list grows until memory runs out.
void loadStations(bool sdReady);
uint16_t stationCount();
// How many RADIO.CFG lines were left out (not http:// or https://, malformed, over 511
// characters, or no memory left for them).
uint16_t skippedStations();
bool stationsFromCard();
// The station last tuned, remembered by name in /ERIC/LASTSTN.CFG (so editing
// RADIO.CFG doesn't point it at another station). -1 when unknown or gone.
int lastStation(bool sdReady);
bool play(uint16_t stationIndex);
bool start(uint16_t stationIndex);
void pump();
void stop();
State state();
uint16_t station();
const char *stationName(uint16_t stationIndex);
const char *stationGenre(uint16_t stationIndex);
const char *message();
// Song title the station is sending (ICY StreamTitle), or "" when there is none.
const char *nowPlaying();
// Changes whenever nowPlaying() does.
unsigned int nowPlayingVersion();
}
