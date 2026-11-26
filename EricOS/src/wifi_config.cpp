#include <Arduino.h>
#include <SD.h>
#include "wifi_config.h"
#include "storage.h"

namespace {
constexpr char ConfigDir[] = "/ERIC";
constexpr char ConfigPath[] = "/ERIC/WIFI.CFG";
// Longest useful line is "PASSWORD=" plus 63 characters; anything longer is cut.
constexpr size_t LineCapacity = 96;

EricWifiConfig::Network networks[EricWifiConfig::MaxNetworks] = {};
uint8_t networkCount = 0;

void copyField(char *out, size_t outSize, const char *value) {
  strncpy(out, value, outSize - 1);
  out[outSize - 1] = '\0';
}

bool startsWithKey(const char *line, const char *key, const char *&value) {
  const size_t length = strlen(key);
  if (strncasecmp(line, key, length) != 0) return false;
  value = line + length;
  return true;
}

void applyLine(char *line) {
  // Tolerate files edited on Windows.
  size_t length = strlen(line);
  while (length && (line[length - 1] == '\r' || line[length - 1] == '\n')) line[--length] = '\0';
  if (!length || line[0] == '#') return;

  const char *value = nullptr;
  if (startsWithKey(line, "SSID=", value)) {
    if (!value[0] || networkCount >= EricWifiConfig::MaxNetworks) return;
    EricWifiConfig::Network &network = networks[networkCount++];
    copyField(network.ssid, sizeof(network.ssid), value);
    network.password[0] = '\0';
  } else if (startsWithKey(line, "PASSWORD=", value) || startsWithKey(line, "PASS=", value)) {
    if (!networkCount) return;
    EricWifiConfig::Network &network = networks[networkCount - 1];
    copyField(network.password, sizeof(network.password), value);
  }
}

bool save() {
  if (!EricStorage::isReady()) return false;
  if (!SD.exists(ConfigDir) && !SD.mkdir(ConfigDir)) return false;
  SD.remove(ConfigPath);
  File file = SD.open(ConfigPath, FILE_WRITE);
  if (!file) return false;
  file.print("# E.R.I.C. saved Wi-Fi networks, most preferred first.\n");
  file.print("# Each PASSWORD line belongs to the SSID above it; leave it empty for open networks.\n");
  for (uint8_t i = 0; i < networkCount; ++i) {
    file.print("SSID=");
    file.print(networks[i].ssid);
    file.print("\nPASSWORD=");
    file.print(networks[i].password);
    file.print("\n");
  }
  file.close();
  return true;
}
}

namespace EricWifiConfig {
void load() {
  networkCount = 0;
  if (!EricStorage::isReady()) return;
  File file = SD.open(ConfigPath, FILE_READ);
  if (!file) return;
  char line[LineCapacity];
  size_t length = 0;
  while (file.available()) {
    const int value = file.read();
    if (value < 0) break;
    if (value == '\n') {
      line[length] = '\0';
      applyLine(line);
      length = 0;
    } else if (length + 1 < sizeof(line)) {
      line[length++] = static_cast<char>(value);
    }
  }
  if (length) {
    line[length] = '\0';
    applyLine(line);
  }
  file.close();
}

uint8_t count() {
  return networkCount;
}

const Network &at(uint8_t index) {
  return networks[index < networkCount ? index : 0];
}

const char *passwordFor(const char *ssid) {
  if (ssid == nullptr) return nullptr;
  for (uint8_t i = 0; i < networkCount; ++i) {
    if (strcmp(networks[i].ssid, ssid) == 0) return networks[i].password;
  }
  return nullptr;
}

bool remember(const char *ssid, const char *password) {
  if (ssid == nullptr || !ssid[0]) return false;
  if (password == nullptr) password = "";
  if (networkCount && strcmp(networks[0].ssid, ssid) == 0 && strcmp(networks[0].password, password) == 0) return true;

  // Drop any existing entry for this SSID, then shift the rest down; when the list
  // is full the least preferred network falls off the end.
  uint8_t existing = networkCount;
  for (uint8_t i = 0; i < networkCount; ++i) {
    if (strcmp(networks[i].ssid, ssid) == 0) { existing = i; break; }
  }
  uint8_t last = existing < networkCount ? existing : (networkCount < MaxNetworks ? networkCount : MaxNetworks - 1);
  for (uint8_t i = last; i > 0; --i) networks[i] = networks[i - 1];
  if (existing >= networkCount && networkCount < MaxNetworks) ++networkCount;
  copyField(networks[0].ssid, sizeof(networks[0].ssid), ssid);
  copyField(networks[0].password, sizeof(networks[0].password), password);
  return save();
}
}
