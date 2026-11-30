#include <Arduino.h>
#include <WiFi.h>
#include <SD.h>
#include <string.h>
#include <AudioFileSourceICYStream.h>
#include <AudioFileSourceBuffer.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputPWM.h>
#include "radio_player.h"
#include "audio_engine.h"
#include "eric_config.h"

namespace {
constexpr size_t StreamBufferBytes = 12U * 1024U;


constexpr uint32_t CONNECT_WINDOW_MS = 15000UL;





constexpr char ConfigDir[] = "/ERIC";
constexpr char ConfigPath[] = "/ERIC/RADIO.CFG";
constexpr char LastPath[] = "/ERIC/LASTSTN.CFG";

struct Station {
  char name[32];
  char genre[32];
  char url[160];
};

// Built-in list, also written to RADIO.CFG the first time a card is present.
// The decoder is MP3-only, so every entry is an MP3 stream at 44.1 or 48 kHz and at
// most 192 kbps. They stay on plain HTTP, which needs less memory than https.
const Station Defaults[] = {
  {"2000 FM", "HIP-HOP / R&B", "http://bigrradio.cdnstream1.com/5105_128"},
  {"181.FM TRUE R&B", "R&B / SOUL", "http://listen.181fm.com/181-rnb_128k.mp3"},
  {"181.FM THE BOX", "URBAN / HIP-HOP", "http://listen.181fm.com/181-thebox_128k.mp3"},
  {"RADIO ABF", "HOUSE / TECHNO", "http://stream.radioabf.com:8000/abf-sd.mp3"},
  {"SOMAFM BEAT BLENDER", "DEEP HOUSE / DOWNTEMPO", "http://ice1.somafm.com/beatblender-128-mp3"},
  {"SOMAFM GROOVE SALAD", "AMBIENT / DOWNTEMPO", "http://ice1.somafm.com/groovesalad-128-mp3"},
  {"SOMAFM DRONE ZONE", "ATMOSPHERIC AMBIENT", "http://ice1.somafm.com/dronezone-128-mp3"},
  {"SOMAFM DEF CON RADIO", "ELECTRONIC / HACKER", "http://ice1.somafm.com/defcon-128-mp3"},
  {"SOMAFM SECRET AGENT", "LOUNGE / SPY JAZZ", "http://ice1.somafm.com/secretagent-128-mp3"},
  {"SOMAFM UNDERGROUND 80S", "SYNTHPOP / NEW WAVE", "http://ice1.somafm.com/u80s-128-mp3"},
  {"SOMAFM INDIE POP ROCKS!", "INDIE POP", "http://ice1.somafm.com/indiepop-128-mp3"},
  {"RADIO PARADISE MAIN MIX", "ECLECTIC", "http://stream.radioparadise.com/mp3-192"},
  {"RADIO PARADISE ROCK MIX", "ROCK", "http://stream.radioparadise.com/rock-192"},
  {"RADIO PARADISE MELLOW MIX", "MELLOW / ACOUSTIC", "http://stream.radioparadise.com/mellow-192"},
  {"RADIO PARADISE GLOBAL MIX", "WORLD", "http://stream.radioparadise.com/global-192"},
  {"181.FM AWESOME 80S", "80S HITS", "http://listen.181fm.com/181-awesome80s_128k.mp3"},
  {"181.FM 90S ALTERNATIVE", "90S ALTERNATIVE", "http://listen.181fm.com/181-90salt_128k.mp3"},
  {"181.FM CLASSICAL", "CLASSICAL", "http://listen.181fm.com/181-classical_128k.mp3"},
  {"FIP", "ECLECTIC / PARIS", "http://icecast.radiofrance.fr/fip-midfi.mp3"},
  {"WFMU FREEFORM RADIO", "FREEFORM / NEW JERSEY", "http://stream0.wfmu.org/freeform-128k.mp3"},
};
constexpr unsigned char DefaultCount = sizeof(Defaults) / sizeof(Defaults[0]);
static_assert(DefaultCount <= EricRadio::MaxStations, "too many built-in stations");

Station stations[EricRadio::MaxStations];
unsigned char count = 0;
unsigned char skipped = 0;
bool fromCard = false;

// Trims spaces; returns false when the field had to be shortened to fit.
bool copyField(char *out, size_t outSize, const char *start, const char *end) {
  while (start < end && (*start == ' ' || *start == '\t')) ++start;
  while (end > start && (end[-1] == ' ' || end[-1] == '\t')) --end;
  size_t length = static_cast<size_t>(end - start);
  const bool fits = length < outSize;
  if (!fits) length = outSize - 1;
  memcpy(out, start, length);
  out[length] = '\0';
  return fits;
}

void useDefaults() {
  for (unsigned char i = 0; i < DefaultCount; ++i) stations[i] = Defaults[i];
  count = DefaultCount;
}

bool writeDefaults() {
  if (!SD.exists(ConfigDir) && !SD.mkdir(ConfigDir)) return false;
  File file = SD.open(ConfigPath, FILE_WRITE);
  if (!file) return false;
  file.println("# R.A.D.I.O. stations, one per line: NAME | GENRE | URL");
  file.println("# http:// or https:// MP3 streams, or .pls/.m3u playlists of them (no AAC).");
  file.print("# Up to "); file.print(EricRadio::MaxStations); file.println(" stations. Lines starting with # are ignored.");
  for (unsigned char i = 0; i < DefaultCount; ++i) {
    file.print(Defaults[i].name); file.print(" | ");
    file.print(Defaults[i].genre); file.print(" | ");
    file.println(Defaults[i].url);
  }
  file.close();
  return true;
}

// One line: NAME | GENRE | URL, or NAME | URL.
void parseLine(char *line) {
  char *start = line;
  while (*start == ' ' || *start == '\t') ++start;
  if (*start == '\0' || *start == '#') return;
  char *first = strchr(start, '|');
  char *second = first ? strchr(first + 1, '|') : nullptr;
  if (first == nullptr) { ++skipped; return; }
  Station station;
  copyField(station.name, sizeof(station.name), start, first);
  const char *urlStart = second ? second + 1 : first + 1;
  if (second) copyField(station.genre, sizeof(station.genre), first + 1, second);
  else station.genre[0] = '\0';
  const bool urlFits = copyField(station.url, sizeof(station.url), urlStart, urlStart + strlen(urlStart));
  const size_t schemeLength = strncmp(station.url, "http://", 7) == 0 ? 7 : strncmp(station.url, "https://", 8) == 0 ? 8 : 0;
  if (!urlFits || station.name[0] == '\0' || schemeLength == 0 || strlen(station.url) <= schemeLength) {
    ++skipped;
    return;
  }
  if (count >= EricRadio::MaxStations) { ++skipped; return; }
  stations[count++] = station;
}

EricRadio::State currentState = EricRadio::State::Idle;
unsigned char currentStation = 0;
char currentMessage[40] = "SELECT A STATION";
AudioFileSourceICYStream *stream = nullptr;
AudioFileSourceBuffer *bufferedStream = nullptr;
AudioGeneratorMP3 &decoder = EricAudioEngine::decoder();
AudioOutputPWM &output = EricAudioEngine::output();
uint32_t startedAt = 0;
uint32_t framesAtStart = 0;

// Only written when the station changes, to spare the card.
void rememberStation(const char *name) {
  if (!SD.exists(ConfigDir)) return;   // no card, or nowhere to put it
  char saved[sizeof(Station::name)] = "";
  File file = SD.open(LastPath, FILE_READ);
  if (file) {
    const size_t length = file.readBytesUntil('\n', saved, sizeof(saved) - 1);
    saved[length] = '\0';
    file.close();
  }
  if (strcmp(saved, name) == 0) return;
  SD.remove(LastPath);
  file = SD.open(LastPath, FILE_WRITE);
  if (!file) return;
  file.println(name);
  file.close();
}

void setMessage(const char *value) {
  strncpy(currentMessage, value, sizeof(currentMessage) - 1);
  currentMessage[sizeof(currentMessage) - 1] = '\0';
}
}

namespace EricRadio {
bool begin() {
  if (count == 0) useDefaults();
  stop();
  return EricAudioEngine::prepareOutput();
}

void loadStations(bool sdReady) {
  if (currentState == State::Connecting || currentState == State::Playing) return;
  skipped = 0;
  fromCard = false;
  if (sdReady) {
    if (!SD.exists(ConfigPath)) writeDefaults();
    File file = SD.open(ConfigPath, FILE_READ);
    if (file) {
      count = 0;
      char line[256];
      while (file.available()) {
        size_t length = 0;
        while (file.available()) {
          const int value = file.read();
          if (value < 0 || value == '\n') break;
          if (length + 1 < sizeof(line)) line[length++] = static_cast<char>(value);
        }
        while (length && line[length - 1] == '\r') --length;
        line[length] = '\0';
        parseLine(line);
      }
      file.close();
      if (count > 0) { fromCard = true; return; }
    }
  }
  useDefaults();
}

unsigned char stationCount() { return count; }
unsigned char skippedStations() { return skipped; }
bool stationsFromCard() { return fromCard; }

int lastStation(bool sdReady) {
  if (!sdReady) return -1;
  File file = SD.open(LastPath, FILE_READ);
  if (!file) return -1;
  char name[sizeof(Station::name)];
  size_t length = file.readBytesUntil('\n', name, sizeof(name) - 1);
  file.close();
  while (length && (name[length - 1] == '\r' || name[length - 1] == ' ')) --length;
  name[length] = '\0';
  for (unsigned char i = 0; i < count; ++i) {
    if (strcmp(stations[i].name, name) == 0) return i;
  }
  return -1;
}

bool play(unsigned char stationIndex) {
  stop();
  if (stationIndex >= count) return false;
  if (WiFi.status() != WL_CONNECTED) {
    setMessage("CONNECT W.I.F.I. BEFORE TUNING");
    return false;
  }
  if (!EricAudioEngine::prepareOutput()) {
    currentState = State::Failed;
    setMessage("AUDIO OUTPUT UNAVAILABLE");
    return false;
  }
  currentStation = stationIndex;
  stream = new AudioFileSourceICYStream(stations[stationIndex].url);
  if (stream == nullptr || !stream->isOpen()) {
    
    
    
    char reason[40] = "STREAM CONNECTION FAILED";
    if (stream != nullptr) {
      const int status = stream->httpStatus();
      if (status > 0) snprintf(reason, sizeof(reason), "STREAM HTTP %d %s", status, stream->httpReason());
      else if (stream->httpReason()[0] != '\0') snprintf(reason, sizeof(reason), "STREAM %s", stream->httpReason());
    }
    if (stream) { delete stream; stream = nullptr; }
    currentState = State::Failed;
    setMessage(reason);
    return false;
  }
  bufferedStream = new AudioFileSourceBuffer(stream, StreamBufferBytes);
  EricAudioEngine::acquire(EricAudioEngine::Owner::Radio);
  if (bufferedStream == nullptr || !decoder.begin(bufferedStream, &output)) {
    stop();
    currentState = State::Failed;
    setMessage("STREAM DECODER FAILED");
    return false;
  }
  
  
  
  if (!EricAudioEngine::outputRunning()) {
    stop();
    currentState = State::Failed;
    setMessage("AUDIO OUTPUT DID NOT START");
    return false;
  }
  rememberStation(stations[stationIndex].name);
  currentState = State::Connecting;
  startedAt = millis();
  framesAtStart = decoder.framesDecoded();
  setMessage("WAITING FOR STREAM RESPONSE...");
  return true;
}

bool start(unsigned char stationIndex) { return play(stationIndex); }

void pump() {
  if (currentState != State::Connecting && currentState != State::Playing) return;
  
  
  
  if (!EricAudioEngine::isOwner(EricAudioEngine::Owner::Radio)) {
    stop();
    currentState = State::Failed;
    setMessage("AUDIO CLAIMED ELSEWHERE");
    return;
  }
  if (!decoder.loop()) {
    stop();
    currentState = State::Failed;
    setMessage("STREAM ENDED OR TIMED OUT");
    return;
  }
  
  
  
  if (currentState == State::Connecting) {
    if (decoder.framesDecoded() > framesAtStart) {
      currentState = State::Playing;
      setMessage("ON AIR");
    } else if (millis() - startedAt > CONNECT_WINDOW_MS) {
      stop();
      currentState = State::Failed;
      setMessage("STREAM RESPONSE TIMED OUT");
    }
  }
}

void stop() {
  EricAudioEngine::release(EricAudioEngine::Owner::Radio);
  if (bufferedStream) { delete bufferedStream; bufferedStream = nullptr; }
  if (stream) { stream->close(); delete stream; stream = nullptr; }
  currentState = State::Idle;
  setMessage("SELECT A STATION");
}

State state() { return currentState; }
unsigned char station() { return currentStation; }
const char *stationName(unsigned char index) { return index < count ? stations[index].name : ""; }
const char *stationGenre(unsigned char index) { return index < count ? stations[index].genre : ""; }
const char *message() { return currentMessage; }
const char *nowPlaying() { return stream != nullptr && currentState == State::Playing ? stream->title() : ""; }
unsigned int nowPlayingVersion() { return stream != nullptr ? stream->titleVersion() : 0; }
}