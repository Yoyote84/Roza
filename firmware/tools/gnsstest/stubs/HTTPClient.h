#pragma once
#include "WiFiClientSecure.h"

class HTTPClient {
public:
  bool begin(WiFiClient&, const String&) { return false; }
  bool begin(const String&) { return false; }
  void useHTTP10(bool) {}
  // API Arduino-ESP32 3.3.13 : le faux client de gnsstest doit la refléter.
  void setReuse(bool) {}
  void setConnectTimeout(int) {}
  void setUserAgent(const char*) {}
  void setUserAgent(const String&) {}
  int GET() { return -1; }
  int POST(const uint8_t*, size_t) { return -1; }
  int POST(const String&) { return -1; }
  String getString() { return ""; }
  Stream& getStream() { static Stream s; return s; }
  Stream* getStreamPtr() { return nullptr; }
  int getSize() { return 0; }
  void end() {}
  void setTimeout(uint16_t) {}
  void addHeader(const String&, const String&) {}
  static String errorToString(int) { return "error"; }
};
