#include <Arduino.h>
#include <WiFi.h>
#include <SD.h>
#include <string.h>
#include <stdlib.h>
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

// Longest station name kept (longer ones are cut, as the list can't show more).
constexpr size_t NameBytes = 32;
constexpr size_t GenreBytes = 32;

// A built-in station.
struct Station {
  char name[NameBytes];
  char genre[GenreBytes];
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
constexpr uint16_t DefaultCount = sizeof(Defaults) / sizeof(Defaults[0]);

// The station list has no fixed size: each station's three strings go end to end
// in one growing pool, and entries hold their offsets. A list that runs out of
// memory keeps the stations read so far and counts the rest as skipped.
struct Entry {
  uint32_t name, genre, url;   // offsets into pool
};
Entry *entries = nullptr;
uint16_t count = 0;
uint16_t capacity = 0;
char *pool = nullptr;
size_t poolUsed = 0;
size_t poolSize = 0;
uint16_t skipped = 0;
bool fromCard = false;
constexpr uint16_t MaxListed = 65535;   // what the uint16_t indices can count

void clearStations() {
  count = 0;
  poolUsed = 0;
}

bool reserve(size_t extraPoolBytes) {
  if (count == capacity) {
    if (capacity == MaxListed) return false;
    const uint16_t next = capacity == 0 ? 32 : (capacity > MaxListed / 2 ? MaxListed : capacity * 2);
    Entry *grown = static_cast<Entry *>(realloc(entries, next * sizeof(Entry)));
    if (grown == nullptr) return false;
    entries = grown;
    capacity = next;
  }
  if (poolUsed + extraPoolBytes > poolSize) {
    size_t next = poolSize == 0 ? 2048 : poolSize * 2;
    while (next < poolUsed + extraPoolBytes) next *= 2;
    char *grown = static_cast<char *>(realloc(pool, next));
    if (grown == nullptr) return false;
    pool = grown;
    poolSize = next;
  }
  return true;
}

uint32_t append(const char *start, size_t length) {
  const uint32_t at = static_cast<uint32_t>(poolUsed);
  memcpy(pool + poolUsed, start, length);
  pool[poolUsed + length] = '\0';
  poolUsed += length + 1;
  return at;
}

// Trims spaces and tabs from both ends of [start, end).
void trim(const char *&start, const char *&end) {
  while (start < end && (*start == ' ' || *start == '\t')) ++start;
  while (end > start && (end[-1] == ' ' || end[-1] == '\t')) --end;
}

// Adds a station, cutting the name and genre to what the list shows. False when out of memory.
bool addStation(const char *name, size_t nameLength, const char *genre, size_t genreLength, const char *url, size_t urlLength) {
  if (nameLength > NameBytes - 1) nameLength = NameBytes - 1;
  if (genreLength > GenreBytes - 1) genreLength = GenreBytes - 1;
  if (!reserve(nameLength + genreLength + urlLength + 3)) return false;
  Entry &entry = entries[count++];
  entry.name = append(name, nameLength);
  entry.genre = append(genre, genreLength);
  entry.url = append(url, urlLength);
  return true;
}

const char *nameOf(uint16_t index) { return pool + entries[index].name; }
const char *urlOf(uint16_t index) { return pool + entries[index].url; }

void useDefaults() {
  clearStations();
  for (uint16_t i = 0; i < DefaultCount; ++i) {
    const Station &s = Defaults[i];
    if (!addStation(s.name, strlen(s.name), s.genre, strlen(s.genre), s.url, strlen(s.url))) break;
  }
}

bool writeDefaults() {
  if (!SD.exists(ConfigDir) && !SD.mkdir(ConfigDir)) return false;
  File file = SD.open(ConfigPath, FILE_WRITE);
  if (!file) return false;
  file.println("# R.A.D.I.O. stations, one per line: NAME | GENRE | URL");
  file.println("# http:// or https:// MP3 streams, or .pls/.m3u playlists of them (no AAC).");
  file.println("# As many stations as you like. Lines starting with # are ignored.");
  for (uint16_t i = 0; i < DefaultCount; ++i) {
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
  const char *nameStart = start, *nameEnd = first;
  trim(nameStart, nameEnd);
  const char *genreStart = first + 1, *genreEnd = second ? second : first + 1;
  trim(genreStart, genreEnd);
  const char *urlStart = second ? second + 1 : first + 1, *urlEnd = urlStart + strlen(urlStart);
  trim(urlStart, urlEnd);
  const size_t urlLength = static_cast<size_t>(urlEnd - urlStart);
  const size_t schemeLength = strncmp(urlStart, "http://", 7) == 0 ? 7 : strncmp(urlStart, "https://", 8) == 0 ? 8 : 0;
  if (nameEnd == nameStart || schemeLength == 0 || urlLength <= schemeLength) {
    ++skipped;
    return;
  }
  if (!addStation(nameStart, static_cast<size_t>(nameEnd - nameStart), genreStart, static_cast<size_t>(genreEnd - genreStart),
                  urlStart, urlLength)) {
    ++skipped;
  }
}

EricRadio::State currentState = EricRadio::State::Idle;
uint16_t currentStation = 0;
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
  char saved[NameBytes] = "";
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
      clearStations();
      char line[512];
      while (file.available()) {
        size_t length = 0;
        bool tooLong = false;
        while (file.available()) {
          const int value = file.read();
          if (value < 0 || value == '\n') break;
          if (length + 1 < sizeof(line)) line[length++] = static_cast<char>(value);
          else tooLong = true;
        }
        while (length && line[length - 1] == '\r') --length;
        line[length] = '\0';
        // A cut-off line would leave a broken URL, so skip it instead.
        if (tooLong) ++skipped;
        else parseLine(line);
      }
      file.close();
      if (count > 0) { fromCard = true; return; }
    }
  }
  useDefaults();
}

uint16_t stationCount() { return count; }
uint16_t skippedStations() { return skipped; }
bool stationsFromCard() { return fromCard; }

int lastStation(bool sdReady) {
  if (!sdReady) return -1;
  File file = SD.open(LastPath, FILE_READ);
  if (!file) return -1;
  char name[NameBytes];
  size_t length = file.readBytesUntil('\n', name, sizeof(name) - 1);
  file.close();
  while (length && (name[length - 1] == '\r' || name[length - 1] == ' ')) --length;
  name[length] = '\0';
  for (uint16_t i = 0; i < count; ++i) {
    if (strcmp(nameOf(i), name) == 0) return i;
  }
  return -1;
}

bool play(uint16_t stationIndex) {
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
  stream = new AudioFileSourceICYStream(urlOf(stationIndex));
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
  rememberStation(nameOf(stationIndex));
  currentState = State::Connecting;
  startedAt = millis();
  framesAtStart = decoder.framesDecoded();
  setMessage("WAITING FOR STREAM RESPONSE...");
  return true;
}

bool start(uint16_t stationIndex) { return play(stationIndex); }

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
uint16_t station() { return currentStation; }
const char *stationName(uint16_t index) { return index < count ? nameOf(index) : ""; }
const char *stationGenre(uint16_t index) { return index < count ? pool + entries[index].genre : ""; }
const char *message() { return currentMessage; }
const char *nowPlaying() { return stream != nullptr && currentState == State::Playing ? stream->title() : ""; }
unsigned int nowPlayingVersion() { return stream != nullptr ? stream->titleVersion() : 0; }
}