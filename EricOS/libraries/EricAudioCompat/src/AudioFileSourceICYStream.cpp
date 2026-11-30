#include "AudioFileSourceICYStream.h"
#include <WiFi.h>

namespace {



constexpr char RequestTemplate[] =
    "GET %s HTTP/1.0\r\n"
    "Host: %s\r\n"
    "User-Agent: E.R.I.C-Pico/1.0\r\n"
    "Icy-MetaData: 1\r\n"
    "Connection: close\r\n"
    "\r\n";

uint32_t waitedMs(uint32_t started) {
  return millis() - started;
}

// A whole TLS record (16 KB plus header) must fit in the receive buffer: radio
// servers rarely support smaller fragments.
constexpr int TlsRecvBytes = 16384 + 325;
constexpr int TlsXmitBytes = 512;
constexpr int TlsHandshakeMs = 8000;
}

AudioFileSourceICYStream::AudioFileSourceICYStream(const char *url, uint32_t connectTimeoutMs)
  : _url(url == nullptr ? "" : url) {
  if (_url.length() == 0) return;
  connectTimeoutMs = connectTimeoutMs == 0 ? 1 : connectTimeoutMs;
  const String first = _url;
  const uint32_t started = millis();
  while (waitedMs(started) < connectTimeoutMs) {
    if (openChain(first, 0)) return;
    // A definite answer (404, HTTPS, a playlist with nothing usable) won't change.
    if (!_retryable) return;
    delay(50);
  }
}

AudioFileSourceICYStream::~AudioFileSourceICYStream() {
  stopClient();
  delete _tls;
}

void AudioFileSourceICYStream::stopClient() {
  _plain.stop();
  if (_tls) _tls->stop();   // also frees its TLS buffers
}

namespace {
constexpr uint8_t MaxHops = 4;
constexpr uint8_t MaxCandidates = 4;
constexpr size_t MaxPlaylistBytes = 2048;

bool endsWithIgnoreCase(const String &value, const char *suffix) {
  const size_t length = strlen(suffix);
  if (value.length() < length) return false;
  return value.substring(value.length() - length).equalsIgnoreCase(suffix);
}

// Location may be absolute, host-relative ("/x") or relative to the current path.
String resolveLocation(const String &location, bool secure, const String &host, uint16_t port, const String &path) {
  if (location.indexOf("://") > 0) return location;
  String base = (secure ? "https://" : "http://") + host;
  if (port != (secure ? 443 : 80)) base += ":" + String(port);
  if (location.startsWith("/")) return base + location;
  const int slash = path.lastIndexOf('/');
  return base + (slash >= 0 ? path.substring(0, slash + 1) : String("/")) + location;
}
}

bool AudioFileSourceICYStream::openChain(const String &url, uint8_t hops) {
  _retryable = false;
  if (hops > MaxHops) {
    _httpStatus = 0;
    _httpReason = "TOO MANY REDIRECTS";
    return false;
  }
  _url = url;
  if (!parseUrl()) return false;
  if (!connect()) return false;

  if (_httpStatus == 301 || _httpStatus == 302 || _httpStatus == 303 || _httpStatus == 307 || _httpStatus == 308) {
    stopClient();
    _open = false;
    if (_location.length() == 0) {
      _httpReason = "REDIRECT WITHOUT LOCATION";
      return false;
    }
    return openChain(resolveLocation(_location, _secure, _host, _port, _path), hops + 1);
  }
  if (_httpStatus != 200) {
    stopClient();
    _open = false;
    return false;
  }

  if (isPlaylist()) {
    String candidates[MaxCandidates];
    uint8_t found = 0;
    readPlaylist(candidates, MaxCandidates, found);
    stopClient();
    _open = false;
    if (found == 0) {
      _httpStatus = 0;   // readPlaylist() left the reason
      return false;
    }
    // Try each entry in order: some lists put an AAC stream first.
    for (uint8_t i = 0; i < found; ++i) {
      if (openChain(candidates[i], hops + 1)) return true;
    }
    return false;
  }

  // The decoder is MP3-only; say so instead of failing later as a decoder error.
  String type = _contentType;
  type.toLowerCase();
  if (type.indexOf("aac") >= 0 || type.indexOf("ogg") >= 0 || type.indexOf("flac") >= 0 || type.indexOf("opus") >= 0) {
    stopClient();
    _open = false;
    _httpStatus = 0;
    _httpReason = type.indexOf("aac") >= 0 ? "AAC STREAM UNSUPPORTED" : "STREAM FORMAT UNSUPPORTED";
    return false;
  }
  if (_metaInterval > 0) _metaLeft = _metaInterval;
  return true;
}

bool AudioFileSourceICYStream::isPlaylist() const {
  String type = _contentType;
  type.toLowerCase();
  if (type.indexOf("scpls") >= 0 || type.indexOf("mpegurl") >= 0) return true;
  String path = _path;
  const int query = path.indexOf('?');
  if (query >= 0) path = path.substring(0, query);
  return endsWithIgnoreCase(path, ".pls") || endsWithIgnoreCase(path, ".m3u");
}

// Collects http(s) entries: "FileN=url" lines in .pls, non-# lines in .m3u.
// HLS (.m3u8 with #EXT-X- tags) lists segments, not a stream, so it yields nothing.
bool AudioFileSourceICYStream::readPlaylist(String *candidates, uint8_t maxCandidates, uint8_t &found) {
  found = 0;
  size_t total = 0;
  bool hls = false;
  const uint32_t started = millis();
  String line;
  auto takeLine = [&]() {
    line.trim();
    if (line.startsWith("#EXT-X-")) hls = true;
    String entry;
    if (line.length() > 4 && line.substring(0, 4).equalsIgnoreCase("file")) {
      const int equals = line.indexOf('=');
      if (equals > 0) entry = line.substring(equals + 1);
    } else if (line.length() > 0 && line[0] != '#' && line[0] != '[') {
      entry = line;
    }
    entry.trim();
    line = "";
    if ((entry.startsWith("http://") || entry.startsWith("https://")) && found < maxCandidates) candidates[found++] = entry;
  };
  while (total < MaxPlaylistBytes && waitedMs(started) < 4000UL) {
    if (!client().available()) {
      if (!client().connected()) break;
      delay(2);
      continue;
    }
    const int value = client().read();
    if (value < 0) break;
    ++total;
    if (value == '\n' || value == '\r') takeLine();
    else if (line.length() < 200) line += static_cast<char>(value);
  }
  takeLine();   // a last line without a newline
  if (hls) found = 0;
  if (found == 0) {
    if (hls) _httpReason = "HLS PLAYLIST UNSUPPORTED";
    else _httpReason = "PLAYLIST HAS NO STREAM";
  }
  return found > 0;
}

bool AudioFileSourceICYStream::parseUrl() {
  String rest = _url;
  
  
  _secure = false;
  if (rest.startsWith("http://")) rest = rest.substring(7);
  else if (rest.startsWith("https://")) {
    rest = rest.substring(8);
    _secure = true;
  } else if (rest.startsWith("icecast://")) {
    rest = rest.substring(10);
  } else {
    _httpReason = "UNSUPPORTED URL";
    return false;
  }

  _port = _secure ? 443 : 80;
  const int pathAt = rest.indexOf('/');
  if (pathAt < 0) {
    _host = rest;
    _path = "/";
  } else {
    _host = rest.substring(0, pathAt);
    _path = rest.substring(pathAt);
  }
  const int colon = _host.indexOf(':');
  if (colon >= 0) {
    const long value = _host.substring(colon + 1).toInt();
    if (value <= 0 || value > 65535) {
      _httpReason = "BAD PORT";
      return false;
    }
    _port = static_cast<uint16_t>(value);
    _host = _host.substring(0, colon);
  }
  
  const int at = _host.indexOf('@');
  if (at >= 0) _host = _host.substring(at + 1);
  return _host.length() > 0;
}

bool AudioFileSourceICYStream::connect() {
  stopClient();
  _httpStatus = 0;
  _httpReason = "";
  _location = "";
  _contentType = "";
  _open = false;
  _eof = false;
  _metaInterval = 0;
  _metaLeft = 0;
  if (_secure) {
    if (_tls == nullptr) _tls = new BearSSL::WiFiClientSecure();
    _tls->setInsecure();
    _tls->setBufferSizes(TlsRecvBytes, TlsXmitBytes);
    BearSSL::WiFiClientSecure::setTLSConnectTimeout(TlsHandshakeMs);
  }
  if (!client().connect(_host, _port)) {
    // A refused TLS handshake (no shared cipher, say) won't go better on a retry.
    // -1000 is BearSSL's code for failing to allocate its buffers.
    const int tlsError = _secure ? _tls->getLastSSLError() : 0;
    if (tlsError != 0) {
      _httpReason = tlsError == -1000 ? "NO MEMORY FOR HTTPS" : "SECURE CONNECTION FAILED";
      return false;
    }
    _httpReason = "NO CONNECTION";
    _retryable = true;
    return false;
  }
  if (!sendRequest()) {
    stopClient();
    _retryable = true;
    return false;
  }
  if (!readStatusLine()) {
    stopClient();
    _retryable = _httpReason == "NO RESPONSE";
    return false;
  }
  readHeaders();
  _open = _httpStatus == 200;
  // Redirects and errors are judged by openChain(), which closes the connection.
  return true;
}

bool AudioFileSourceICYStream::sendRequest() {
  char request[256];
  const int written = snprintf(request, sizeof(request), RequestTemplate, _path.c_str(), _host.c_str());
  if (written <= 0 || static_cast<size_t>(written) >= sizeof(request)) return false;
  
  
  if (!_secure) _plain.setNoDelay(true);
  return client().write(reinterpret_cast<const uint8_t *>(request), static_cast<size_t>(written)) == written;
}

bool AudioFileSourceICYStream::readStatusLine() {
  const uint32_t started = millis();
  while (!client().available()) {
    if (!client().connected()) {
      _httpReason = "NO RESPONSE";
      return false;
    }
    if (waitedMs(started) > 6000UL) {
      _httpReason = "NO RESPONSE";
      return false;
    }
    delay(2);
  }
  const String status = client().readStringUntil('\n');
  // SHOUTcast v1 servers answer "ICY 200 OK" instead of an HTTP status line.
  if (!status.startsWith("HTTP/1.") && !status.startsWith("ICY ")) {
    _httpReason = "NOT HTTP";
    return false;
  }
  const int firstSpace = status.indexOf(' ');
  if (firstSpace < 0) {
    _httpReason = "BAD STATUS";
    return false;
  }
  String rest = status.substring(firstSpace + 1);
  rest.trim();
  const int code = rest.toInt();
  if (code < 100 || code > 599) {
    _httpReason = "BAD STATUS";
    return false;
  }
  _httpStatus = code;
  const int secondSpace = rest.indexOf(' ');
  _httpReason = secondSpace >= 0 ? rest.substring(secondSpace + 1) : String("");
  _httpReason.trim();
  return true;
}

void AudioFileSourceICYStream::readHeaders() {
  
  
  const uint32_t started = millis();
  while (waitedMs(started) < 6000UL) {
    if (!client().connected()) return;
    if (!client().available()) {
      delay(2);
      continue;
    }
    String line = client().readStringUntil('\n');
    line.trim();
    if (line.length() == 0) return; 
    
    const int colon = line.indexOf(':');
    if (colon <= 0) continue;
    const String name = line.substring(0, colon);
    String value = line.substring(colon + 1);
    value.trim();
    if (name.equalsIgnoreCase("icy-metaint")) _metaInterval = value.toInt();
    else if (name.equalsIgnoreCase("location")) _location = value;
    else if (name.equalsIgnoreCase("content-type")) _contentType = value;
  }
}

void AudioFileSourceICYStream::serviceMetadata() {
  if (_metaInterval <= 0 || _metaLeft > 0) return;
  
  
  const uint32_t started = millis();
  while (!client().available()) {
    if (!client().connected() || waitedMs(started) > 2000UL) return;
    delay(1);
  }
  const int lengthByte = client().read();
  int remaining = lengthByte * 16;
  // Keep the start of the block: StreamTitle comes first and is all we show.
  char metadata[160];
  size_t kept = 0;
  const bool hasMetadata = remaining > 0;
  while (remaining > 0 && client().connected()) {
    while (!client().available() && client().connected()) delay(1);
    if (!client().connected()) return;
    const int value = client().read();
    if (value < 0) return;
    if (kept < sizeof(metadata)) metadata[kept++] = static_cast<char>(value);
    remaining--;
  }
  if (hasMetadata) setTitle(metadata, kept);
  _metaLeft = _metaInterval;
}

namespace {
// Latin-1 letters U+00C0..U+00FF without their accents, for UTF-8 C3 xx.
constexpr char Latin1Fold[] = "AAAAAAACEEEEIIIIDNOOOOOXOUUUUYPSAAAAAAACEEEEIIIIDNOOOOO/OUUUUYPY";
}

// metadata looks like: StreamTitle='Artist - Song';StreamUrl='...';
void AudioFileSourceICYStream::setTitle(const char *metadata, size_t length) {
  static const char Key[] = "StreamTitle='";
  const size_t keyLength = sizeof(Key) - 1;
  size_t start = 0;
  while (start + keyLength <= length && memcmp(metadata + start, Key, keyLength) != 0) ++start;
  if (start + keyLength > length) return;   // no title in this block: keep the last one
  start += keyLength;
  size_t end = start;
  // The title may itself contain apostrophes; it ends at "';" or the block's end.
  while (end < length && metadata[end] != '\0' && !(metadata[end] == '\'' && (end + 1 >= length || metadata[end + 1] == ';' || metadata[end + 1] == '\0'))) ++end;

  char next[sizeof(_title)];
  size_t out = 0;
  for (size_t i = start; i < end && out + 1 < sizeof(next); ++i) {
    const uint8_t c = static_cast<uint8_t>(metadata[i]);
    char mapped;
    if (c >= 0x20 && c < 0x7F) {
      mapped = static_cast<char>(toupper(c));
    } else if (c == 0xC3 && i + 1 < end && (static_cast<uint8_t>(metadata[i + 1]) & 0xC0) == 0x80) {
      mapped = Latin1Fold[static_cast<uint8_t>(metadata[++i]) - 0x80];
    } else if (c >= 0xC0) {
      // Any other UTF-8 character: skip its continuation bytes, show '?'.
      while (i + 1 < end && (static_cast<uint8_t>(metadata[i + 1]) & 0xC0) == 0x80) ++i;
      mapped = '?';
    } else {
      continue;   // control bytes and stray continuation bytes
    }
    if (mapped == ' ' && (out == 0 || next[out - 1] == ' ')) continue;   // collapse spaces
    next[out++] = mapped;
  }
  while (out > 0 && next[out - 1] == ' ') --out;
  next[out] = '\0';
  if (strcmp(next, _title) == 0) return;
  memcpy(_title, next, out + 1);
  ++_titleVersion;
}

void AudioFileSourceICYStream::close() {
  stopClient();
  if (_title[0] != '\0') {
    _title[0] = '\0';
    ++_titleVersion;
  }
  _open = false;
  _metaInterval = 0;
  _metaLeft = 0;
}

bool AudioFileSourceICYStream::isOpen() { return _open && client().connected(); }

int AudioFileSourceICYStream::available() {
  if (!isOpen()) return 0;
  return client().available();
}

size_t AudioFileSourceICYStream::readBytes(uint8_t *data, size_t length) {
  if (!isOpen() || data == nullptr || length == 0) return 0;
  serviceMetadata();
  if (_metaLeft > 0) {
    const size_t allowed = (size_t)_metaLeft < length ? (size_t)_metaLeft : length;
    const size_t read = (size_t)client().readBytes(data, allowed);
    _metaLeft -= (int)read;
    if (read == 0 && !client().connected()) _eof = true;
    return read;
  }
  const size_t read = (size_t)client().readBytes(data, length);
  if (read == 0) _eof = !client().connected();
  return read;
}
