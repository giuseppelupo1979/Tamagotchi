#include "Cloud.h"
#include <WiFi.h>
#include <esp_wifi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <WiFiManager.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#include "CloudCA.h"
#include "Version.h"
namespace cloud {
constexpr const char* BASE="https://labs.giuseppelupo.net/tamagotchi/api";
struct Packet { char json[4096]; };
QueueHandle_t outQ,inQ;
Preferences config;
String id,key;
char ssid[32],password[17];
WiFiManager wm;
volatile uint32_t lastOK=0;
volatile bool ap=false,ota=false,otaWanted=false;
volatile uint32_t otaCommand=0,otaRequestedAt=0;
char otaMessage[48]="Nessun aggiornamento in corso";
void headers(HTTPClient& h){h.addHeader("Content-Type","application/json");h.addHeader("X-Device",id);h.addHeader("Authorization","Bearer "+key);}
void updateFirmware(){
 ota=true;strlcpy(otaMessage,"Controllo aggiornamento...",sizeof(otaMessage));
 WiFiClientSecure tls;tls.setCACert(CLOUD_CA);tls.setTimeout(8);HTTPClient h;h.setTimeout(8000);h.setConnectTimeout(5000);
 bool ok=false;esp_ota_handle_t handle=0;bool begun=false;
 do{
  if(!h.begin(tls,String(BASE)+"/device/firmware"))break;headers(h);if(h.GET()!=200){h.end();break;}
  JsonDocument manifest;if(deserializeJson(manifest,h.getString())){h.end();break;}h.end();
  String expected=manifest["sha256"]|"";size_t size=manifest["size"]|0;String version=manifest["version"]|"";
  const esp_partition_t* target=esp_ota_get_next_update_partition(nullptr);
  if(expected.length()!=64||!target||size<100000||size>target->size||version==TAMA_VERSION) {strlcpy(otaMessage,"Nessun nuovo firmware",sizeof(otaMessage));break;}
  if(!h.begin(tls,String(BASE)+"/device/firmware.bin"))break;headers(h);if(h.GET()!=200||h.getSize()!=int(size)){h.end();break;}
  if(esp_ota_begin(target,size,&handle)!=ESP_OK){h.end();break;}begun=true;
  mbedtls_sha256_context sha;mbedtls_sha256_init(&sha);mbedtls_sha256_starts(&sha,0);
  uint8_t buf[1024],digest[32];size_t total=0;uint32_t lastByte=millis();auto* stream=h.getStreamPtr();
  strlcpy(otaMessage,"Installazione... non spegnere",sizeof(otaMessage));
  while(total<size&&millis()-lastByte<10000){size_t available=stream->available();if(available){size_t n=stream->readBytes(buf,min(sizeof(buf),min(available,size-total)));if(!n||esp_ota_write(handle,buf,n)!=ESP_OK)break;mbedtls_sha256_update(&sha,buf,n);total+=n;lastByte=millis();}vTaskDelay(1);}
  mbedtls_sha256_finish(&sha,digest);mbedtls_sha256_free(&sha);h.end();
  char hex[65];for(int i=0;i<32;++i)snprintf(hex+i*2,3,"%02x",digest[i]);
  if(total!=size||expected!=hex)break;
  esp_err_t end=esp_ota_end(handle);begun=false;if(end!=ESP_OK)break;
  if(esp_ota_set_boot_partition(target)!=ESP_OK)break;
  ok=true;strlcpy(otaMessage,"Aggiornato. Riavvio...",sizeof(otaMessage));delay(300);ESP.restart();
 }while(false);
 if(begun)esp_ota_abort(handle);
 if(!ok&&String(otaMessage)!="Nessun nuovo firmware")strlcpy(otaMessage,"Aggiornamento non riuscito",sizeof(otaMessage));
 ota=false;
}
void worker(void*){
 Packet outgoing{};WiFiClientSecure tls;tls.setCACert(CLOUD_CA);tls.setTimeout(5);
 uint32_t next=0;bool otaAcknowledged=false;
 for(;;){
  xQueueReceive(outQ,&outgoing,0);
  if(!ap&&WiFi.status()==WL_CONNECTED&&id.length()&&time(nullptr)>1700000000&&outgoing.json[0]&&int32_t(millis()-next)>=0){
   HTTPClient h;h.setConnectTimeout(3500);h.setTimeout(4500);h.setReuse(false);
   if(h.begin(tls,String(BASE)+"/device/sync")){headers(h);int status=h.POST((uint8_t*)outgoing.json,strlen(outgoing.json));if(status==200&&h.getSize()<4096){String body=h.getString();Packet incoming{};if(body.length()<sizeof(incoming.json)){body.toCharArray(incoming.json,sizeof(incoming.json));xQueueOverwrite(inQ,&incoming);lastOK=millis();if(otaWanted){JsonDocument sent;if(!deserializeJson(sent,outgoing.json)&&sent["ack"].as<uint32_t>()==otaCommand)otaAcknowledged=true;}}}h.end();tls.stop();}
   next=millis()+3000;
  }
  if(otaWanted&&millis()-otaRequestedAt>30000){otaWanted=false;otaAcknowledged=false;strlcpy(otaMessage,"Server assente. Riprova.",sizeof(otaMessage));}
  if(otaWanted&&otaAcknowledged&&!ap&&WiFi.status()==WL_CONNECTED){otaWanted=false;otaAcknowledged=false;tls.stop();updateFirmware();}
  vTaskDelay(pdMS_TO_TICKS(50));
 }
}
void begin(){
 WiFi.setAutoReconnect(true);
 config.begin("tama-cloud",false);id=config.getString("id","");key=config.getString("key","");
 snprintf(ssid,sizeof(ssid),"Tamagotchi-%04X",unsigned(ESP.getEfuseMac()&0xffff));
 uint32_t a=esp_random(),b=esp_random();snprintf(password,sizeof(password),"%08lx%04lx",(unsigned long)a,(unsigned long)(b&0xffff));
 wm.setConfigPortalBlocking(false);wm.setConfigPortalTimeout(300);wm.setDebugOutput(false);wm.setBreakAfterConfig(false);wm.setConnectTimeout(12);wm.setSaveConnectTimeout(12);
 wm.setSaveConfigCallback([](){ap=false;});
 outQ=xQueueCreate(1,sizeof(Packet));inQ=xQueueCreate(1,sizeof(Packet));
 if(outQ&&inQ)xTaskCreatePinnedToCore(worker,"cloud",16384,nullptr,1,nullptr,0);
}
void publish(const String& s){if(!outQ||s.length()>=4096)return;Packet p{};s.toCharArray(p.json,sizeof(p.json));xQueueOverwrite(outQ,&p);}
bool receive(String& s){Packet p{};if(!inQ||xQueueReceive(inQ,&p,0)!=pdTRUE)return false;s=p.json;return true;}
bool configureNetwork(const String& network,const String& pass){
 if(network.length()<1||network.length()>32||(pass.length()>0&&pass.length()<8)||pass.length()>63)return false;
 for(size_t i=0;i<network.length();++i)if(uint8_t(network[i])<32)return false;
 portal(false);WiFi.mode(WIFI_STA);esp_wifi_disconnect();delay(100);esp_wifi_set_storage(WIFI_STORAGE_FLASH);return WiFi.begin(network.c_str(),pass.c_str())!=WL_CONNECT_FAILED;
}
bool hasSavedNetwork(){wifi_config_t saved{};return esp_wifi_get_config(WIFI_IF_STA,&saved)==ESP_OK&&saved.sta.ssid[0];}
bool configured(){return id.length()>0&&key.length()>0;}
bool provision(const String& i,const String& k){if(i.length()<8||i.length()>40||k.length()<32||k.length()>64)return false;config.putString("id",i);config.putString("key",k);config.remove("sync");return true;}
bool connected(){return lastOK&&millis()-lastOK<15000;}
void portal(bool start){if(start){if(ota||wm.getConfigPortalActive())return;ap=true;delay(100);wm.startConfigPortal(ssid,password);}else{if(wm.getConfigPortalActive())wm.stopConfigPortal();ap=false;}}
bool portalActive(){return ap;}
const char* apName(){return ssid;}
const char* apPassword(){return password;}
void process(){if(ap){wm.process();if(!wm.getConfigPortalActive())ap=false;}}
void forget(){WiFi.disconnect(false,true);portal(true);}
void requestOTA(uint32_t command){otaCommand=command;otaRequestedAt=millis();strlcpy(otaMessage,"Aggiornamento richiesto",sizeof(otaMessage));otaWanted=true;}
bool updating(){return ota||otaWanted;}
const char* otaStatus(){return otaMessage;}
const char* deviceID(){return id.c_str();}
struct SyncPoint{uint32_t revision,fingerprint;};
void loadSync(uint32_t& revision,uint32_t& fingerprint){SyncPoint point{};if(config.getBytesLength("sync")==sizeof(point))config.getBytes("sync",&point,sizeof(point));revision=point.revision;fingerprint=point.fingerprint;}
void saveSync(uint32_t revision,uint32_t fingerprint){SyncPoint point{revision,fingerprint};config.putBytes("sync",&point,sizeof(point));}
}
// Keep a newly installed OTA image pending until display, storage and main loop pass.
extern "C" bool verifyRollbackLater(){return true;}
