#pragma once



namespace EricRadio {
enum class State : unsigned char { Idle, Connecting, Playing, Failed };
// Most stations RADIO.CFG can list.
constexpr unsigned char MaxStations = 24;

bool begin();
// Reads /ERIC/RADIO.CFG when the card is ready, writing the built-in list there
// first if the file is missing. Without a card the built-in list is used.
void loadStations(bool sdReady);
unsigned char stationCount();
// How many RADIO.CFG lines were left out (not plain http://, or malformed).
unsigned char skippedStations();
bool stationsFromCard();
// The station last tuned, remembered by name in /ERIC/LASTSTN.CFG (so editing
// RADIO.CFG doesn't point it at another station). -1 when unknown or gone.
int lastStation(bool sdReady);
bool play(unsigned char stationIndex);
bool start(unsigned char stationIndex);
void pump();
void stop();
State state();
unsigned char station();
const char *stationName(unsigned char stationIndex);
const char *stationGenre(unsigned char stationIndex);
const char *message();
// Song title the station is sending (ICY StreamTitle), or "" when there is none.
const char *nowPlaying();
// Changes whenever nowPlaying() does.
unsigned int nowPlayingVersion();
}
