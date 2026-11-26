#pragma once

#include <Arduino.h>

// Saved Wi-Fi networks, kept on the SD card in /ERIC/WIFI.CFG:
//
//   # E.R.I.C. saved Wi-Fi networks, most preferred first
//   SSID=Home Network
//   PASSWORD=correct horse
//   SSID=Phone Hotspot
//   PASSWORD=
//
// Each PASSWORD line belongs to the SSID line above it; leave it empty (or omit it)
// for an open network. Lines starting with '#' are ignored. Values are taken
// verbatim, so spaces inside an SSID or password are kept.
namespace EricWifiConfig {
constexpr uint8_t MaxNetworks = 4;
constexpr uint8_t SsidLength = 32;
constexpr uint8_t PasswordLength = 63;

struct Network {
  char ssid[SsidLength + 1];
  char password[PasswordLength + 1];
};

// Read the file again. Leaves the list empty when there is no card or no file.
void load();
uint8_t count();
const Network &at(uint8_t index);

// The saved password for ssid, or nullptr when that network is not saved.
const char *passwordFor(const char *ssid);

// Put ssid first in the list (adding or updating it) and rewrite the file. Does
// nothing, and touches no file, when it is already first with the same password.
bool remember(const char *ssid, const char *password);
}
