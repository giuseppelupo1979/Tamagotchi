#pragma once
#include <Arduino.h>
namespace cloud {
void begin();
void publish(const String& json);
bool receive(String& json);
bool configured();
bool hasSavedNetwork();
bool configureNetwork(const String& ssid,const String& password);
bool provision(const String& id,const String& secret);
bool connected();
void portal(bool start);
bool portalActive();
const char* apName();
const char* apPassword();
void process();
void forget();
void requestOTA(uint32_t command);
bool updating();
const char* otaStatus();
const char* deviceID();
}
namespace cloud {
void loadSync(uint32_t& revision,uint32_t& fingerprint);
void saveSync(uint32_t revision,uint32_t fingerprint);
}
