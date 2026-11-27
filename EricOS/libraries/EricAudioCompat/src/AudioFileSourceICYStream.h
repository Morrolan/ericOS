#pragma once

#include <Arduino.h>
#include <WiFiClient.h>
#include "AudioFileSource.h"





class AudioFileSourceICYStream : public AudioFileSource {
public:
  explicit AudioFileSourceICYStream(const char *url, uint32_t connectTimeoutMs = 6000);
  void close() override;
  bool isOpen() override;
  int available() override;
  size_t readBytes(uint8_t *data, size_t length) override;
  bool isEndOfStream() override { return _eof; }
  
  
  int httpStatus() const { return _httpStatus; }
  
  const char *httpReason() const { return _httpReason.c_str(); }
  // Current song from the stream's ICY metadata (StreamTitle), as printable
  // uppercase ASCII; empty until the station sends one.
  const char *title() const { return _title; }
  // Goes up each time title() changes.
  uint16_t titleVersion() const { return _titleVersion; }

private:
  bool connect();
  bool sendRequest();
  bool readStatusLine();
  void readHeaders();
  
  void serviceMetadata();
  void setTitle(const char *metadata, size_t length);
  
  
  bool parseUrl();

  WiFiClient _client;
  String _url;
  String _host;
  String _path;
  uint16_t _port = 80;
  bool _open = false;
  bool _eof = false;
  int _metaInterval = 0;
  int _metaLeft = 0;
  int _httpStatus = 0;
  String _httpReason = "";
  char _title[64] = "";
  uint16_t _titleVersion = 0;
};
