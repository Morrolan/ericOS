#include "update_check.h"

#include <WiFi.h>
#include <WiFiClientSecureBearSSL.h>
#include <ctype.h>
#include <string.h>
#include "eric_config.h"
#include "diagnostics.h"

namespace {
constexpr char Host[] = "api.github.com";
constexpr uint32_t TimeoutMs = 6000;   // each for the TLS handshake and for reading
// GitHub sends full 16 KB TLS records, so the receive buffer must hold one.
constexpr int TlsRecvBytes = 16384 + 325;
constexpr int TlsXmitBytes = 512;
// The tag comes early in the reply; give up rather than read a whole release body.
constexpr size_t MaxBodyBytes = 32768;

// The check blocks the main loop, so keep the optional watchdog fed while waiting.
void feedWatchdog() {
  if (EricDiagnostics::watchdogEnabled()) rp2040.wdt_reset();
}

EricUpdate::Result lastResult = EricUpdate::Result::NotChecked;
char tag[16] = "";
char reason[32] = "";
char page[64] = "";

EricUpdate::Result fail(const char *why) {
  snprintf(reason, sizeof(reason), "%s", why);
  lastResult = EricUpdate::Result::Failed;
  return lastResult;
}

// "v1.8.2" or "1.8" -> {1, 8, 2}; false when it doesn't start with a number.
bool parseVersion(const char *text, int out[3]) {
  out[0] = out[1] = out[2] = 0;
  if (*text == 'v' || *text == 'V') ++text;
  if (!isdigit(static_cast<unsigned char>(*text))) return false;
  for (int part = 0; part < 3; ++part) {
    while (isdigit(static_cast<unsigned char>(*text))) out[part] = out[part] * 10 + (*text++ - '0');
    if (*text != '.') break;
    ++text;
  }
  return true;
}

// Next body byte, or -1 once the connection closes or time runs out.
int nextByte(WiFiClient &client, uint32_t started) {
  while (!client.available()) {
    if (!client.connected() || millis() - started > TimeoutMs) return -1;
    feedWatchdog();
    delay(2);
  }
  return client.read();
}

// Reads one header line into line (cut to fit); false at the end of the connection.
bool readLine(WiFiClient &client, uint32_t started, char *line, size_t size) {
  size_t length = 0;
  for (;;) {
    const int value = nextByte(client, started);
    if (value < 0) return false;
    if (value == '\n') break;
    if (value != '\r' && length + 1 < size) line[length++] = static_cast<char>(value);
  }
  line[length] = '\0';
  return true;
}

// Finds "tag_name" in the JSON body and copies its string value into tag.
bool findTag(WiFiClient &client, uint32_t started) {
  static const char Key[] = "\"tag_name\"";
  const size_t keyLength = sizeof(Key) - 1;
  size_t matched = 0;
  for (size_t read = 0; read < MaxBodyBytes; ++read) {
    const int value = nextByte(client, started);
    if (value < 0) return false;
    if (value == Key[matched]) {
      if (++matched < keyLength) continue;
      // Skip `: "` (with any spaces), then copy up to the closing quote.
      int c;
      do { c = nextByte(client, started); } while (c == ' ' || c == ':');
      if (c != '"') return false;
      size_t length = 0;
      while ((c = nextByte(client, started)) >= 0 && c != '"') {
        if (length + 1 < sizeof(tag)) tag[length++] = static_cast<char>(c);
      }
      tag[length] = '\0';
      return length > 0;
    }
    matched = value == Key[0] ? 1 : 0;
  }
  return false;
}
}

namespace EricUpdate {
Result check() {
  tag[0] = '\0';
  reason[0] = '\0';
  if (WiFi.status() != WL_CONNECTED) return fail("CONNECT W.I.F.I. FIRST");

  // The reply is only compared with the version built in, and the link shown comes
  // from EricConfig, not from the reply, so the certificate isn't checked.
  BearSSL::WiFiClientSecure client;
  client.setInsecure();
  client.setBufferSizes(TlsRecvBytes, TlsXmitBytes);
  client.setTimeout(TimeoutMs);
  BearSSL::WiFiClientSecure::setTLSConnectTimeout(TimeoutMs);
  feedWatchdog();
  if (!client.connect(Host, 443)) {
    return fail(client.getLastSSLError() == -1000 ? "NOT ENOUGH MEMORY" : "COULD NOT REACH GITHUB");
  }

  char request[192];
  const int length = snprintf(request, sizeof(request),
                              "GET /repos/%s/releases/latest HTTP/1.0\r\n"
                              "Host: %s\r\n"
                              "User-Agent: ericOS/%s\r\n"
                              "Accept: application/vnd.github+json\r\n"
                              "Connection: close\r\n"
                              "\r\n",
                              EricConfig::UpdateRepo, Host, EricConfig::FirmwareVersion);
  if (length <= 0 || static_cast<size_t>(length) >= sizeof(request) ||
      client.write(reinterpret_cast<const uint8_t *>(request), static_cast<size_t>(length)) != static_cast<size_t>(length)) {
    client.stop();
    return fail("SEND FAILED");
  }

  const uint32_t started = millis();
  char line[96];
  if (!readLine(client, started, line, sizeof(line))) {
    client.stop();
    return fail("NO REPLY FROM GITHUB");
  }
  const char *space = strchr(line, ' ');
  const int status = space ? atoi(space + 1) : 0;
  if (status != 200) {
    client.stop();
    if (status == 404) return fail("NO RELEASES FOUND");
    if (status == 403 || status == 429) return fail("GITHUB BUSY - TRY LATER");
    char why[32];
    snprintf(why, sizeof(why), "GITHUB SAID %d", status);
    return fail(why);
  }
  // Skip the headers.
  while (readLine(client, started, line, sizeof(line)) && line[0] != '\0') {}
  const bool found = findTag(client, started);
  client.stop();
  if (!found) return fail("NO VERSION IN REPLY");

  int latest[3], ours[3];
  if (!parseVersion(tag, latest) || !parseVersion(EricConfig::FirmwareVersion, ours)) return fail("UNREADABLE VERSION");
  bool newer = false;
  for (int i = 0; i < 3; ++i) {
    if (latest[i] != ours[i]) { newer = latest[i] > ours[i]; break; }
  }
  lastResult = newer ? Result::Newer : Result::UpToDate;
  return lastResult;
}

Result result() { return lastResult; }
const char *latestTag() { return tag; }
const char *failure() { return reason; }

const char *releasesPage() {
  if (page[0] == '\0') {
    snprintf(page, sizeof(page), "GITHUB.COM/%s/RELEASES", EricConfig::UpdateRepo);
    for (char *c = page; *c; ++c) *c = static_cast<char>(toupper(static_cast<unsigned char>(*c)));
  }
  return page;
}
}
