#pragma once
#include "Arduino.h"
struct IPAddress{String toString() const {return "";}};
enum{WIFI_STA,WIFI_AP_STA,WL_CONNECTED};
struct WiFiC{void mode(int){} void setHostname(const char*){} void setAutoReconnect(bool){} void begin(const char*,const char*){} int status(){return 0;}
 IPAddress localIP(){return {};} IPAddress softAPIP(){return {};} void softAP(const char*){} int scanNetworks(){return 0;} String SSID(int){return "";} int RSSI(int){return 0;}};
extern WiFiC WiFi;

