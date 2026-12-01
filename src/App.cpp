#include <Arduino.h>
#include <TFT_eSPI.h>
#include <SPI.h>
#include <XPT2046_Touchscreen.h>
#include <Preferences.h>
#include <WiFi.h>
#include <time.h>
#include "App.h"
#include "Game.h"
#include "Storage.h"
#include "Art.h"
#include "Tea.h"
#include "Walk.h"
#include "Cloud.h"
#include <ArduinoJson.h>
#include "PetQRCode.h"
#include "Version.h"
#include "Splash.h"
#include <esp_ota_ops.h>

namespace {
TFT_eSPI tft;
TFT_eSprite canvas(&tft);
int tileY=0;
uint32_t renderedAt=0;
void resetClip() { canvas.resetViewport(); canvas.setOrigin(0,-tileY); }
void clip(int x,int y,int w,int h) { canvas.setViewport(x,y-tileY,w,h,false); canvas.setOrigin(0,-tileY); }
art::Painter paint(canvas);
SPIClass touchSPI(VSPI);
XPT2046_Touchscreen touch(33);
Preferences prefs;
constexpr uint8_t UNSET=255;
using SaveData=storage::State;
SaveData data;
enum View { PICK_PET, PICK_NAME, HOME, GAME_MENU, PLAYING, REBIRTH, SETTINGS, FOOD_MENU, TEA, NETWORK, QR_VIEW, WIFI_VIEW, WALK, INFO };
tea::Session teaTime;
int lastTeaStyle=-1;
walk::Session walkTime;
int lastWalkStyle=-1;
int pairRole=-1;
String pairNonce,pairURL,pendingPhone,pendingLabel,approvePhone;
uint32_t pairAt=0,lastCloudPublish=0;
QRCode pairingQR; uint8_t qrModules[512];
bool qrOK=false,forgetConfirm=false;
View restartReturn=SETTINGS;
enum Activity { IDLE, MEAL, BATH, BEDTIME, MEDICINE, CUDDLE, WELCOME, VICTORY, FULL };
View view=PICK_PET;
Activity activity=IDLE;
uint32_t activityStart=0, activityDuration=0;
int variant=0, lastVariants[10]={-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
int selected=0, choice=0, namePage=0, nameChoice=-1;
uint32_t lastMinute=0,lastFrame=0,lastInput=0,pressTime=0;
bool synced=false,storageOK=false,lastSaveOK=false,dimmed=false,wasDown=false;
bool clockReady=false, dryRun=false;
bool bootSplash=false;
int activeSlot=-1;
uint32_t lastSaveAttempt=0;
int pressX=0,pressY=0,lastX=0,lastY=0;
const char* message="Un piccolo mondo, insieme";
uint32_t messageUntil=0;
uint32_t gameStart=0,targetTime=0,jumpStart=0,hitUntil=0;
int gameKind=0,score=0,targetX=120,targetY=140;
float obstacle=250;
uint32_t gameFrame=0;
int bubblesX[3]={45,120,193},bubblesY[3]={126,173,118};
uint32_t sparkTime=0;
int sparkX=0,sparkY=0;
const uint16_t BG=art::rgb(244,241,233), INK=art::INK, MUTED=art::rgb(109,120,131);
const uint16_t TEAL=art::rgb(34,117,120), GOLD=art::rgb(239,177,60), PINK=art::rgb(228,126,149);
const uint16_t TABS[]={art::rgb(34,117,120),art::rgb(128,94,171)};

bool adopted(int i) { return data.species[i]<10 && data.names[i]<20; }
const char* petName(int i) { return data.names[i]<20?art::names[data.names[i]]:"Nuovo amico"; }
bool readSlot(const char* key,SaveData& out) {
  return prefs.getBytesLength(key)==sizeof(out) &&
    prefs.getBytes(key,&out,sizeof(out))==sizeof(out) && storage::valid(out);
}
void saveGame() {
  lastSaveAttempt=millis();
  data.selected=selected;
  if(view==PICK_PET) data.candidates[selected]=choice;
  if(view==PICK_NAME) { data.namePages[selected]=namePage; data.nameChoices[selected]=nameChoice; }
  if(clockReady) data.minuteRemainder=min(uint32_t(millis()-lastMinute),uint32_t(59999));
  SaveData candidate=data;
  candidate.sequence=data.sequence+1; storage::seal(candidate);
  int target=activeSlot==0?1:0;
  const char* key=target==0?"save4A":"save4B";
  SaveData check;
  if(dryRun) { data=candidate; activeSlot=target; lastSaveOK=true; return; }
  lastSaveOK=storageOK && prefs.putBytes(key,&candidate,sizeof(candidate))==sizeof(candidate) &&
    readSlot(key,check) && memcmp(&candidate,&check,sizeof(candidate))==0;
  if(lastSaveOK) { data=candidate; activeSlot=target; }
  else Serial.println("SAVE ERROR: previous copy preserved");
}
void loadGame() {
  if(!storageOK) return;
  SaveData a,b;
  bool aOK=readSlot("save4A",a),bOK=readSlot("save4B",b);
  activeSlot=storage::newest(a,aOK,b,bOK);
  if(activeSlot>=0) { data=activeSlot==0?a:b; return; }
  if(prefs.isKey("save4A")||prefs.isKey("save4B")) {
    storageOK=false; Serial.println("Both save copies invalid; preserving records for recovery"); return;
  }
  storage::LegacyV3 old3[2]; bool valid3[2]={false,false};
  for(int i=0;i<2;++i){const char* key=i?"saveB":"saveA";
    valid3[i]=prefs.getBytesLength(key)==sizeof(old3[i])&&prefs.getBytes(key,&old3[i],sizeof(old3[i]))==sizeof(old3[i])&&storage::valid(old3[i]);}
  if(valid3[0]||valid3[1]){int i=valid3[1]&&(!valid3[0]||storage::newer(old3[1].sequence,old3[0].sequence))?1:0;
    data=storage::migrate(old3[i]);Serial.println("v3 pets migrated to v4");return;}
  if(prefs.isKey("saveA")||prefs.isKey("saveB")){storageOK=false;return;}
  if(prefs.isKey("state2")) {
    storage::LegacyV2 old;
    if(prefs.getBytesLength("state2")==sizeof(old) &&
       prefs.getBytes("state2",&old,sizeof(old))==sizeof(old) && storage::valid(old)) {
      data=storage::migrate(old); Serial.println("Existing v2 pets migrated without changing progress");
    } else { storageOK=false; Serial.println("Invalid legacy save; preserving record for recovery"); }
  }
}
void text(const char* value,int x,int y,int font=2,uint16_t color=INK,int datum=TL_DATUM) {
  canvas.setTextDatum(datum); canvas.setTextColor(color); canvas.drawString(value,x,y,font);
}
void center(const char* value,int x,int y,int font=2,uint16_t color=INK) { text(value,x,y,font,color,TC_DATUM); }
void panel(int x,int y,int w,int h,uint16_t color=art::WHITE) { canvas.fillRoundRect(x,y,w,h,11,color); }
void button(int x,int y,int w,int h,const char* label,bool primary=false) {
  panel(x,y+2,w,h,art::rgb(216,216,207));
  panel(x,y,w,h,primary?TABS[selected]:art::WHITE);
  center(label,x+w/2,y+(h-16)/2,2,primary?art::WHITE:INK);
}
void say(const char* value,uint32_t duration=2700) { message=value; messageUntil=millis()+duration; }
void animate(Activity next,uint32_t duration,const char* caption) {
  activity=next; activityStart=millis(); activityDuration=duration;
  int v=random(0,3);
  if(v>=lastVariants[next]) ++v;
  if(v>3) v=0;
  variant=v; lastVariants[next]=v;
  say(caption,duration);
}
void selectProfile(int id) {
  selected=id; activity=IDLE; messageUntil=0;
  choice=data.candidates[id]; namePage=data.namePages[id]; nameChoice=data.nameChoices[id];
  if(data.species[id]>=10) view=PICK_PET;
  else if(data.names[id]>=20) view=PICK_NAME;
  else view=HOME;
  saveGame();
}
void tabs() {
  for(int i=0;i<2;++i) {
    bool warning=adopted(i) && (!data.pets[i].alive||data.pets[i].food<25||data.pets[i].health<75);
    panel(7+i*116,6,110,32,i==selected?TABS[i]:art::WHITE);
    char title[32]; snprintf(title,sizeof(title),"%d  %s%s",i+1,adopted(i)?petName(i):"Scegli",warning?" !":"");
    center(title,62+i*116,14,2,i==selected?art::WHITE:INK);
  }
}
void cloud(int x,int y,uint16_t color) {
  canvas.fillCircle(x,y,9,color); canvas.fillCircle(x+12,y-5,12,color);
  canvas.fillCircle(x+24,y,9,color); canvas.fillRect(x,y,24,10,color);
}
void landscape(bool night,int habitat,uint32_t now) {
  const uint16_t skies[]={art::rgb(218,238,231),art::rgb(226,234,249),art::rgb(247,224,224)};
  canvas.fillRect(0,70,240,127,night?art::rgb(35,48,78):skies[habitat%3]);
  if(night) {
    canvas.fillCircle(198,92,13,art::rgb(255,232,165));
    canvas.fillCircle(204,87,12,art::rgb(35,48,78));
    for(int i=0;i<9;++i) {
      int x=(i*47+23)%230+5,y=78+(i*19)%74;
      int r=((now/550+i)%5==0)?3:1;
      canvas.fillCircle(x,y,r,art::rgb(223,222,184));
    }
  } else {
    canvas.fillCircle(203,88,13,art::rgb(254,219,139));
    int drift=(now/200)%290;
    cloud(drift-40,97,art::rgb(250,253,250));
    cloud((drift+155)%290-30,79,art::rgb(250,253,250));
  }
  uint16_t ground=night?art::rgb(56,79,94):art::rgb(162,198,161);
  canvas.fillEllipse(40,211,135,45,ground);
  canvas.fillEllipse(213,210,125,42,night?art::rgb(64,88,104):art::rgb(185,213,172));
  if(habitat%3==1&&!night) {
    canvas.fillEllipse(205,180,43,10,art::rgb(139,193,207));
    canvas.drawFastHLine(183+(now/250)%8,179,21,art::WHITE);
  }
  for(int i=0;i<4;++i) {
    int x=15+i*65;
    canvas.drawLine(x,187,x+2,179,ground);
    if(!night) { canvas.fillCircle(x+2,178,2,i%2?PINK:GOLD); }
  }
}
void sparkles(uint32_t now,int count,uint16_t color,bool hearts=false) {
  float t=(now-activityStart)/1000.0f;
  for(int i=0;i<count;++i) {
    float p=fmodf(t*.8f+i*.19f,1.0f);
    int x=30+(i*47+variant*23)%181;
    int y=177-p*100;
    if(hearts) paint.heart(x,y,4+int(p*4),color);
    else paint.star(x,y,3+int(p*4),color);
  }
}
void foodProp(int x,int y,int type,float t) {
  if(type==0) {
    canvas.fillCircle(x-5,y,10,art::rgb(231,88,87)); canvas.fillCircle(x+5,y,10,art::rgb(231,88,87));
    canvas.drawLine(x,y-8,x+1,y-16,art::rgb(120,95,60)); canvas.fillEllipse(x+7,y-13,7,3,TEAL);
  } else if(type==1) {
    canvas.fillEllipse(x,y+3,20,12,art::rgb(236,143,101)); canvas.fillEllipse(x,y-2,20,5,art::CREAM);
    for(int i=0;i<3;++i) canvas.drawLine(x-9+i*9,y-12,x-7+i*9+sinf(t*5)*3,y-21,art::rgb(155,167,165));
  } else if(type==2) {
    canvas.fillCircle(x,y,15,art::rgb(217,170,111));
    for(int i=0;i<5;++i) canvas.fillCircle(x-8+(i*7)%18,y-8+(i*11)%18,2,art::rgb(112,82,60));
  } else {
    canvas.fillTriangle(x-13,y-12,x+13,y-12,x,y+17,art::rgb(245,155,66));
    canvas.drawLine(x,y-12,x-8,y-23,TEAL); canvas.drawLine(x,y-12,x+3,y-26,TEAL); canvas.drawLine(x,y-12,x+10,y-23,TEAL);
  }
}
void scene(int kind,const game::Pet& p,uint32_t now,bool choosing=false) {
  bool night=p.sleeping&&!choosing;
  clip(0,70,240,127);
  landscape(night,kind,now);
  float t=now/1000.0f, a=(now-activityStart)/1000.0f;
  float px=120, py=kind==2?144:132;
  float zoom=choosing?.88f:(game::stage(p)==0?.76f:game::stage(p)==1?.84f:.90f);
  art::Face face=night?art::SLEEPY:art::HAPPY;
  bool wave=false;
  int look=0;
  if(!night) {
    py+=sinf(t*2.8f)*1.8f;
    int idle=(now/8000+kind)%5;
    float moment=fmodf(t,8.0f);
    if(moment>4) {
      if(idle==0) { wave=true; look=2; }
      else if(idle==1) { px+=sinf(t*3)*6; paint.tilt=sinf(t*3)*.05f; }
      else if(idle==2) { face=art::OPEN; paint.squash=1+sinf(t*3)*.035f; }
      else if(idle==3) { look=sinf(t*2)*3; }
      else { py-=fabsf(sinf(t*3))*7; }
    }
    if(now%4200<160) face=art::SLEEPY;
    if(!choosing && (p.health<75||p.food<20||p.joy<20)) face=art::SAD;
  } else paint.squash=1+sinf(t*2)*.025f;
  if(!choosing && activity!=IDLE) {
    switch(activity) {
      case MEAL: face=((now/220)%2)?art::OPEN:art::HAPPY; px=105+sinf(a*5)*3; paint.tilt=.04f*sinf(a*4); break;
      case BATH: py-=4+sinf(a*6)*4; face=art::HAPPY; wave=variant==2; paint.tilt=sinf(a*5)*.07f; break;
      case MEDICINE: face=a<1.4f?art::SAD:art::HAPPY; wave=a>2; break;
      case CUDDLE: face=variant==0?art::LOVE:art::HAPPY; wave=true; py-=fabsf(sinf(a*5))*12; paint.tilt=sinf(a*5)*.08f; break;
      case WELCOME: case VICTORY: py-=fabsf(sinf(a*4))*18; wave=true; face=art::HAPPY; break;
      case FULL: paint.squash=1.08f; face=art::SURPRISED; px+=sinf(a*8)*3; break;
      default: break;
    }
  }
  canvas.fillEllipse(120,181,37,6,night?art::rgb(40,61,73):art::rgb(139,175,139));
  if(!p.alive && !choosing) {
    cloud(104,151,art::WHITE);
    paint.pet(kind,120,132,.61f,t,art::SLEEPY,0,game::stage(p));
    canvas.drawEllipse(120,83,16,4,GOLD);
    for(int i=0;i<4;++i) paint.star(40+i*55,91+(i%2)*37,4,GOLD);
    resetClip(); return;
  }
  bool egg=!choosing&&activity==WELCOME&&a<.9f;
  if(egg) {
    canvas.fillEllipse(120+sinf(a*30)*4,143,31,38,art::CREAM);
    canvas.drawLine(97,140,110,149,art::rgb(188,164,128));
    canvas.drawLine(110,149,122,138,art::rgb(188,164,128));
    canvas.drawLine(122,138,141,147,art::rgb(188,164,128));
  } else paint.pet(kind,px,py,zoom,t,face,look,choosing?0:game::stage(p),wave);
  if(choosing) {
    paint.star(49,95+sin(t*2)*5,5,GOLD);
    paint.heart(191,128+cos(t*2)*7,6,PINK);
  } else if(night) {
    uint16_t blanket=variant%2?art::rgb(134,145,197):art::rgb(99,159,170);
    panel(83,163,75,28,blanket);
    for(int i=0;i<3;++i) paint.star(98+i*23,176,3,art::CREAM);
    int drift=int(t*15)%35;
    text("z",162,133-drift,2,art::WHITE); text("Z",180,117-drift/2,2,art::CREAM);
    if(activity==BEDTIME&&variant==2) {
      canvas.fillTriangle(44,153,66,162,66,183,art::CREAM);
      canvas.fillTriangle(66,162,87,151,87,177,art::WHITE);
    }
    if(variant==1) {
      cloud(68,174,art::rgb(188,197,225));
      canvas.drawLine(59,76,59,107,GOLD); paint.star(59,110,7,GOLD);
    } else if(variant==3) {
      canvas.drawLine(54,151,88,180,art::CREAM); canvas.drawLine(153,180,191,145,art::CREAM);
      canvas.drawLine(54,151,54,190,art::rgb(127,110,116)); canvas.drawLine(191,145,191,190,art::rgb(127,110,116));
      for(int i=0;i<5;++i) canvas.drawFastHLine(85,167+i*4,70,art::rgb(185,178,214));
    }
  } else if(activity==MEAL) {
    canvas.fillEllipse(169,183,31,5,art::CREAM);
    int fy=169-int(fmaxf(0,sinf(a*3))*22);
    foodProp(169,fy,variant,a);
    for(int i=0;i<4;++i) {
      float q=fmodf(a+i*.23f,1.0f);
      canvas.fillCircle(136+q*26,145+q*23,2,GOLD);
    }
    if(a>1.8f) sparkles(now,3,PINK,true);
  } else if(activity==BATH) {
    panel(69,160,104,32,art::rgb(99,169,202));
    canvas.fillEllipse(121,161,52,8,art::rgb(188,225,239));
    for(int i=0;i<12;++i) {
      float q=fmodf(a*.45f+i*.21f,1.0f);
      int x=54+(i*37)%132,y=188-q*91,r=4+i%5;
      canvas.drawCircle(x,y,r,art::WHITE); canvas.fillCircle(x-1,y-2,1,art::WHITE);
    }
    if(variant==1) {
      cloud(155,87,art::WHITE);
      for(int i=0;i<6;++i) { int y=108+(int(a*90)+i*17)%63; canvas.drawLine(154+i*4,y,151+i*4,y+5,art::rgb(92,153,217)); }
    } else if(variant==2) {
      canvas.fillEllipse(176,173,14,8,GOLD); canvas.fillCircle(181,162,8,GOLD);
      canvas.fillTriangle(187,163,194,166,187,167,art::rgb(232,120,67)); canvas.fillCircle(182,160,1,INK);
    } else if(variant==3) {
      panel(66+sinf(a*7)*12,120,22,14,GOLD);
    }
  } else if(activity==MEDICINE) {
    if(variant==0) {
      panel(170,139,23,34,art::WHITE); canvas.fillRect(171,135,21,7,TEAL);
      canvas.fillRect(178,146,7,18,PINK); canvas.fillRect(172,152,19,6,PINK);
    } else if(variant==1) {
      panel(167,137,31,17,art::rgb(237,187,148)); canvas.fillRect(178,140,9,11,art::CREAM);
    } else if(variant==2) {
      canvas.drawCircle(179,154,14,TEAL); canvas.drawLine(179,169,168,185,TEAL);
      canvas.fillCircle(167,185,5,TEAL);
    } else { paint.star(180,147,12,GOLD); canvas.drawLine(172,157,164,180,INK); }
    if(a>1.5f) sparkles(now,5,PINK,true);
  } else if(activity==CUDDLE) {
    sparkles(now,variant==1?9:5,variant==2?GOLD:PINK,variant!=2);
    if(variant==3) {
      int x=120+sin(a*3)*67,y=102+cos(a*4)*13;
      canvas.fillEllipse(x-5,y,6,8,PINK); canvas.fillEllipse(x+5,y,6,8,GOLD);
    }
  } else if(activity==WELCOME || activity==VICTORY) {
    sparkles(now,10,GOLD);
    for(int i=0;i<12;++i) {
      int x=(i*29+variant*11)%240,y=70+int(a*35+i*19)%119;
      canvas.fillRect(x,y,3,5,i%2?PINK:TEAL);
    }
    if(activity==VICTORY) {
      if(variant==0) {
        canvas.fillRoundRect(174,141,24,22,5,GOLD);
        canvas.fillRect(184,161,5,13,GOLD); canvas.fillRect(175,173,23,4,GOLD);
        canvas.drawCircle(174,149,7,GOLD); canvas.drawCircle(198,149,7,GOLD);
      } else if(variant==1) {
        canvas.drawCircle(53,134,24,PINK); canvas.drawCircle(53,134,20,GOLD); canvas.drawCircle(53,134,16,TEAL);
        cloud(24,146,art::WHITE); cloud(62,146,art::WHITE);
      } else if(variant==2) {
        canvas.fillTriangle(103,80,103,68,113,77,GOLD);
        canvas.fillTriangle(112,80,120,64,128,80,GOLD);
        canvas.fillTriangle(127,80,137,68,137,80,GOLD);
        canvas.fillRect(103,80,34,6,GOLD);
      } else {
        for(int i=0;i<3;++i) {
          int x=173+i*16,y=103+i%2*13+sinf(a*3+i)*5;
          canvas.fillEllipse(x,y,10,13,i%2?PINK:GOLD); canvas.drawLine(x,y+13,187,181,INK);
        }
      }
    }
  } else if(activity==IDLE && (now/8000+kind)%5==3) {
    int x=173+sin(t)*25,y=100+cos(t*2)*12;
    canvas.fillEllipse(x-4,y,5,7,PINK); canvas.fillEllipse(x+4,y,5,7,GOLD);
  }
  resetClip();
}
void meter(const char* label,int x,int y,int value,uint16_t color) {
  text(label,x,y,1,MUTED);
  char amount[8];snprintf(amount,sizeof(amount),"%d%%",value);
  text(amount,x+99,y,1,INK,TR_DATUM);
  canvas.fillRoundRect(x,y+11,99,5,2,art::rgb(222,226,217));
  if(value) canvas.fillRoundRect(x,y+11,value*99/100,5,2,value<25?PINK:color);
}
void drawHome(uint32_t now) {
  auto& p=data.pets[selected];
  text(petName(selected),12,45,4,TABS[selected]);
  button(169,43,64,25,"Menu");
  scene(data.species[selected],p,now);
  const char* status=!p.alive?"Il tuo amico e' tra le stelle":p.sleeping?"Sogni d'oro, piccolo amico":p.health<75?"Oggi ho bisogno di cure":p.food<25?"Sento un certo languorino!":p.energy<25?"Facciamo un sonnellino?":p.clean<25?"Un bagno mi farebbe bene":p.joy<25?"Inventiamo un gioco?":"Toccami per una coccola";
  char sleepStatus[48];
  if(p.alive&&p.sleeping) {
    if(p.energy<100)snprintf(sleepStatus,sizeof(sleepStatus),"Nanna: energia %u/100 (+1 al minuto)",p.energy);
    else snprintf(sleepStatus,sizeof(sleepStatus),"Energia 100/100: riposo completo");
    status=sleepStatus;
  }
  if(messageUntil&&int32_t(messageUntil-now)>0) status=message;
  if(data.vacation)status="Pausa vacanze: nessuna fretta";
  if(cloud::updating())status="Aggiornamento: non spegnere";
  if(!lastSaveOK) status="Errore salvataggio: apri Menu";
  center(status,120,199,1,lastSaveOK?INK:PINK);
  meter("PAPPA",13,211,p.food,GOLD); meter("FELICITA'",128,211,p.joy,PINK);
  meter("PULIZIA",13,229,p.clean,TEAL); meter("ENERGIA",128,229,p.energy,art::rgb(136,163,89));
  if(!p.alive) {
    button(9,258,222,42,"Un nuovo amico",true);
    return;
  }
  button(7,253,70,29,"Pappa"); button(85,253,70,29,"Gioca"); button(163,253,70,29,"Bagno");
  button(7,287,109,28,p.sleeping?"Sveglia":"Nanna",p.sleeping);
  button(124,287,109,28,"Cura",p.health<75);
}
void drawPetChoice(uint32_t now) {
  center("Il tuo nuovo amico",120,46,2,TABS[selected]);
  game::Pet newborn;
  scene(choice,newborn,now,true);
  button(7,204,39,38,"<"); button(194,204,39,38,">");
  center(art::species[choice].label,120,207,4,INK);
  center(art::species[choice].personality,120,246,1,MUTED);
  button(10,265,220,35,"Scelgo te!",true);
  for(int i=0;i<10;++i) canvas.fillCircle(48+i*16,311,i==choice?4:2,i==choice?TABS[selected]:art::rgb(187,195,192));
}
void drawNameChoice(uint32_t now) {
  center("Come lo chiamiamo?",120,46,2,TABS[selected]);
  clip(0,70,240,104);
  landscape(false,data.species[selected],now);
  paint.pet(data.species[selected],120,data.species[selected]==2?127:115,.63f,now/1000.0f,art::HAPPY,0,0,true);
  resetClip();
  for(int i=0;i<4;++i) {
    int name=namePage*4+i;
    button(10+(i%2)*115,183+(i/2)*40,105,33,art::names[name],nameChoice==name);
  }
  char page[16]; snprintf(page,sizeof(page),"Nomi %d / 5",namePage+1); center(page,120,264,1,MUTED);
  button(8,282,35,30,"<"); button(197,282,35,30,">");
  char adoptLabel[32];
  if(nameChoice>=0) snprintf(adoptLabel,sizeof(adoptLabel),"Adotta %s",art::names[nameChoice]);
  else snprintf(adoptLabel,sizeof(adoptLabel),"Scegli un nome");
  button(51,282,138,30,adoptLabel,nameChoice>=0);
}
bool obstacleHit=false;
void nextTarget(uint32_t now) { targetX=random(34,207); targetY=random(104,229); targetTime=now; }
void startGame(int kind) {
  view=PLAYING; gameKind=kind; score=0; gameStart=gameFrame=millis(); jumpStart=0;
  obstacle=250; obstacleHit=false; hitUntil=0; nextTarget(gameStart);
  for(int i=0;i<3;++i) { bubblesX[i]=35+i*78; bubblesY[i]=random(113,221); }
}
void endGame() {
  game::play(data.pets[selected],score>10?10:score);
  view=HOME;
  animate(VICTORY,3300,score>=8?"Sei una superstar!":score?"Che squadra, noi due!":"Riproviamo insieme!");
  saveGame();
}
float jumpHeight(uint32_t now) {
  if(!jumpStart||now-jumpStart>=750) return 0;
  return sinf((now-jumpStart)*M_PI/750.0f)*51;
}
void updateGame(uint32_t now) {
  if(view!=PLAYING) return;
  if(now-gameStart>=20000||!data.pets[selected].alive) { endGame(); return; }
  if(gameKind==0&&now-targetTime>=1900) nextTarget(now);
  if(gameKind==2) {
    float dt=fminf((now-gameFrame)/1000.0f,.10f);
    obstacle-=dt*(92+score*3);
    if(obstacle>49&&obstacle<80&&!obstacleHit&&jumpHeight(now)<23) {
      obstacleHit=true; hitUntil=now+500;
    }
    if(obstacle<-15) {
      if(!obstacleHit) { ++score; sparkTime=now; sparkX=66; sparkY=159; }
      obstacle=258+random(0,40); obstacleHit=false;
    }
  }
  gameFrame=now;
}
void startWalk() {
  const auto& p=data.pets[selected];
  if(data.vacation||!p.alive||p.sleeping||p.energy<15||p.food<10||p.health<25) {
    view=HOME; say("Prima riposo, pappa e cure"); return;
  }
  int style=random(5); if(style>=lastWalkStyle) ++style;
  lastWalkStyle=style; walkTime.start(millis(),style); activity=IDLE; view=WALK;
}
void walkNext(uint32_t now) {
  if(walkTime.next(now)) {
    bool done=!data.vacation&&game::walkPalermo(data.pets[selected]);
    view=HOME;
    if(done) {saveGame();animate(VICTORY,3300,"Che bella Palermo insieme a te!");}
    else say("Prima riposo, pappa e cure");
  }
}
void drawWalk(uint32_t now) {
  const char* places[]={"Quattro Canti","Teatro Massimo","La Cattedrale"};
  const char* captions[]={"Le fontane cantano per noi","Due passi a ritmo di musica","Tra le torri e le palme"};
  int place=walkTime.place(); float t=(now-walkTime.actionAt)/1000.0f;
  center("Usciamo a Palermo",120,46,2,TEAL);
  char title[48];snprintf(title,sizeof(title),"%d/3  %s",walkTime.step+1,places[place]);center(title,120,69,2,INK);
  clip(0,92,240,157);
  uint16_t stone=art::rgb(219,181,138),light=art::rgb(249,221,177),dark=art::rgb(144,110,84);
  canvas.fillRect(0,92,240,157,walkTime.variation%2?art::rgb(244,211,198):art::rgb(191,224,235));
  canvas.fillCircle(205,111,14,GOLD);cloud(int(now/200)%300-30,109,art::WHITE);
  canvas.fillRect(0,206,240,43,art::rgb(223,195,160));
  for(int y=217;y<249;y+=13)canvas.drawFastHLine(0,y,240,stone);
  for(int x=0;x<240;x+=35)canvas.drawLine(120+(x-120)/3,206,x,249,stone);
  if(place==0){
    for(int x: {4,162}){
      canvas.fillRect(x,122,74,83,stone);
      canvas.fillTriangle(x-2,122,x+37,110,x+77,122,light);
      for(int row=0;row<3;row++){
        canvas.fillRect(x-2,132+row*24,78,4,light);
        for(int col=0;col<3;col++){canvas.fillRect(x+7+col*24,137+row*24,4,18,light);canvas.fillRoundRect(x+14+col*22,139+row*24,8,13,4,dark);}
      }
    }
    canvas.fillEllipse(120,204,21,5,light);canvas.fillRect(118,183,4,20,stone);
    for(int i=0;i<5;i++){int x=103+i*8;canvas.drawLine(120,181,x,192+int(sinf(now/200.0f+i)*3),art::rgb(91,172,193));canvas.drawLine(x,192,x,202,art::rgb(91,172,193));}
  }else if(place==1){
    canvas.fillRect(33,161,175,41,stone);canvas.fillCircle(120,146,27,dark);canvas.fillRect(72,150,96,53,stone);
    canvas.fillTriangle(56,163,120,132,184,163,light);
    for(int i=0;i<6;i++)canvas.fillRect(68+i*19,164,6,37,light);
    for(int i=0;i<4;i++)canvas.fillRect(57-i*6,201+i*3,127+i*12,2,light);
    paint.star(45,146+int(sinf(t*2)*4),4,PINK);paint.star(194,145+int(cosf(t*2)*4),4,PINK);
  }else{
    canvas.fillRect(35,160,172,45,stone);canvas.fillCircle(135,149,17,dark);canvas.fillRect(88,154,71,52,light);
    for(int x: {36,63,175,199}){canvas.fillRect(x,131,10,75,stone);canvas.fillTriangle(x-2,132,x+5,112,x+12,132,light);canvas.fillRect(x+3,147,4,12,dark);}
    for(int x=91;x<161;x+=16)canvas.fillRoundRect(x,183,9,23,4,dark);
    for(int x: {18,224}){canvas.fillRect(x-1,180,3,30,dark);for(int n=-2;n<=2;n++)canvas.drawLine(x,182,x+n*7,170+abs(n)*4,TEAL);}
  }
  float progress=fminf(t/8,1.0f);bool walking=t<8;
  paint.pet(data.species[selected],65+int(progress*106),216-(walking?int(fabsf(sinf(t*6))*3):0),.42f,now/1000.0f,art::HAPPY,1,game::stage(data.pets[selected]),!walking);
  resetClip();center(captions[place],120,252,1,INK);
  center("Felicita' +14   Energia -6",120,267,1,TEAL);
  if(walkTime.ready(now))button(8,285,145,29,walkTime.step==2?"Torniamo a casa":"Prossima tappa",true);
  else {char wait[30];snprintf(wait,sizeof(wait),"Passeggiamo... %d",8-int(t));panel(8,285,145,29,light);center(wait,80,292,2,INK);}
  button(161,285,71,29,"Annulla");
}

void drawGameMenu(uint32_t now) {
  center("Giochiamo insieme",120,48,2,TABS[selected]);
  const char* titles[]={"Stelle al volo","Scoppia le bolle","Salta, piccolo!"};
  const char* subtitles[]={"Tocca le stelle prima che volino","Tre bolle, tante piccole sorprese","Tocca per saltare gli ostacoli"};
  for(int i=0;i<3;++i) {
    panel(10,78+i*64,220,55);
    if(i==0) paint.star(37,104,13,GOLD);
    if(i==1) { canvas.drawCircle(33,168,11,TEAL); canvas.drawCircle(43,157,7,PINK); canvas.fillCircle(30,164,2,TEAL); }
    if(i==2) { canvas.drawLine(24,239,51,239,TEAL); canvas.fillCircle(35,220-sinf(now/200.0f)*4,7,PINK); }
    text(titles[i],62,87+i*64,2,INK);
    text(subtitles[i],18,116+i*64,1,MUTED);
  }
  button(10,268,220,26,"Usciamo a Palermo",true);
  button(10,297,220,19,"Torna a casa");
}
void drawGame(uint32_t now) {
  const char* titles[]={"STELLE AL VOLO","SCOPPIA LE BOLLE","SALTA, PICCOLO!"};
  center(titles[gameKind],120,46,2,TABS[selected]);
  char info[32]; int seconds=20-int((now-gameStart)/1000);
  snprintf(info,sizeof(info),"%d punti    %ds",score,seconds>0?seconds:0);
  center(info,120,67,1,MUTED);
  panel(8,82,224,177,art::rgb(226,239,233));
  if(gameKind==0) {
    paint.star(targetX,targetY,17,GOLD);
    canvas.drawCircle(targetX,targetY,25,art::rgb(181,211,194));
    canvas.fillCircle(targetX-5,targetY-5,2,art::WHITE);
  } else if(gameKind==1) {
    for(int i=0;i<3;++i) {
      int x=bubblesX[i]+sinf(now/650.0f+i)*7,y=bubblesY[i]+cosf(now/800.0f+i)*6;
      canvas.fillCircle(x,y,22,i==0?art::rgb(176,213,236):i==1?art::rgb(234,192,211):art::rgb(208,211,245));
      canvas.drawCircle(x,y,22,art::WHITE); canvas.fillCircle(x-7,y-8,4,art::WHITE);
      if(i==1) paint.heart(x,y+3,5,PINK);
    }
  } else {
    cloud(139-int((now-gameStart)/160)%95,117,art::WHITE);
    canvas.fillRect(10,223,220,34,art::rgb(164,197,149));
    canvas.drawFastHLine(10,222,220,TEAL);
    canvas.fillRoundRect(int(obstacle),208,18,15,5,art::rgb(184,143,114));
    paint.pet(data.species[selected],64,(data.species[selected]==2?190:182)-jumpHeight(now),.51f,now/1000.0f,now<hitUntil?art::SURPRISED:art::HAPPY);
    center("TOCCA PER SALTARE",120,240,1,INK);
  }
  if(now-sparkTime<450) {
    float p=(now-sparkTime)/450.0f;
    for(int i=0;i<6;++i) {
      float a=i*M_PI/3;
      paint.star(sparkX+cosf(a)*(10+p*22),sparkY+sinf(a)*(10+p*22),3,GOLD);
    }
  }
  if(gameKind!=2) paint.pet(data.species[selected],46,data.species[selected]==2?294:285,.42f,now/1000.0f,art::HAPPY,0,0,true);
  button(gameKind==2?10:91,280,gameKind==2?220:140,33,"Fine partita");
}
void drawSettings(uint32_t now) {
  center("La tua partita",120,49,4,TABS[selected]);
  char line[48]; snprintf(line,sizeof(line),"%s - cucciolo %d",petName(selected),selected+1);
  center(line,120,84,2,INK);
  panel(10,112,220,103);
  text("Salvataggio automatico",21,124,2,INK);
  text(lastSaveOK?"Memoria interna: OK":"Memoria: errore, riprova",21,149,2,lastSaveOK?TEAL:PINK);
  center("Da spento il gioco e' in pausa",120,176,1,MUTED);
  snprintf(line,sizeof(line),"Eta': %luh   Salute: %u",(unsigned long)(data.pets[selected].minutes/60),data.pets[selected].health);
  center(line,120,196,1,MUTED);
  button(10,215,220,27,"Wi-Fi e controllo remoto",true);
  button(10,250,105,28,"Salva ora"); button(125,250,105,28,"Ricomincia");
  button(10,287,105,26,"Info"); button(125,287,105,26,"Torna");
}
void teaCup(int x,int y,uint16_t color,float fill,float steam,uint32_t now) {
  canvas.fillEllipse(x,y+17,18,4,art::rgb(240,221,198));
  canvas.drawCircle(x+13,y+5,6,color); canvas.drawCircle(x+13,y+5,5,color);
  canvas.fillRoundRect(x-12,y-2,25,19,5,color);
  canvas.fillEllipse(x,y-2,12,4,art::CREAM);
  if(fill>0) canvas.fillEllipse(x,y-2,9,2,art::rgb(168+int(fill*25),112,57));
  canvas.drawFastVLine(x-8,y+3,7,art::WHITE);
  for(int s=0;s<3&&steam>0;++s) {
    int lastX=x-7+s*7,lastY=y-10;
    for(int k=1;k<9;++k) {
      int sy=y-10-k*3;
      int sx=x-7+s*7+sinf(now/480.0f+s+k*.55f)*3+(1-steam)*k*2;
      canvas.drawLine(lastX,lastY,sx,sy,art::rgb(255,238,221)); lastX=sx; lastY=sy;
    }
  }
}
void drawFoodMenu(uint32_t now) {
  center("Pappa e piccoli riti",120,49,2,TABS[selected]);
  center("Scegli un momento insieme",120,73,1,MUTED);
  panel(10,94,220,66);
  foodProp(41,120,0,now/1000.0f);
  text("La pappa",75,105,4,INK);
  text("Un buon boccone",75,138,1,MUTED);
  panel(10,176,220,79,art::rgb(252,223,189));
  canvas.fillCircle(39,198,12,GOLD);
  teaCup(41,218,TEAL,1,1,now);
  text("Te' all'alba",75,185,4,INK);
  text("Due tazze in balcone",75,218,1,INK);
  text("La nostra alba, a ogni ora",75,236,1,MUTED);
  button(10,279,220,34,"Torna al cucciolo");
}
void drawTea(uint32_t now) {
  const auto& p=data.pets[selected];
  float t=(now-teaTime.started)/1000.0f,a=(now-teaTime.actionAt)/1000.0f;
  const int style=teaTime.variation;
  center("Te' all'alba",120,46,4,TABS[selected]);
  char together[48]; snprintf(together,sizeof(together),"Tu e %s, sul balcone",petName(selected));
  center(together,120,73,1,MUTED);
  clip(0,87,240,156);
  float dawn=fminf(t/24,1.0f);
  for(int y=87;y<220;++y) {
    float f=(y-87)/133.0f;
    canvas.drawFastHLine(0,y,240,art::rgb(170+int(f*77+dawn*7),151+int(f*42+dawn*16),186-int(f*35)));
  }
  int sunY=173-int(dawn*61);
  canvas.fillCircle(176,sunY,24,art::rgb(254,207,150));
  canvas.fillCircle(176,sunY,18,art::rgb(255,230,174));
  canvas.fillEllipse(35,199,104,49,art::rgb(163,152,172));
  canvas.fillEllipse(215,199,95,45,art::rgb(187,154,166));
  for(int i=0;i<7;++i) {
    int x=i*38-4,h=12+(i*13)%27;
    canvas.fillRect(x,193-h,30,h,art::rgb(139,136,160));
    canvas.fillTriangle(x-2,193-h,x+15,185-h,x+32,193-h,art::rgb(126,128,150));
    canvas.fillRect(x+7,199-h,4,6,art::rgb(249,206,142));
  }
  for(int i=0;i<2;++i) {
    int x=int(t*9+i*103+style*29)%310-35,y=104+i*15;
    int wing=2+sinf(t*6+i)*3;
    canvas.drawLine(x-5,y-wing,x,y,art::rgb(107,104,132));
    canvas.drawLine(x,y,x+5,y-wing,art::rgb(107,104,132));
  }
  canvas.fillRect(0,214,240,29,art::rgb(191,148,124));
  for(int i=0;i<8;++i) canvas.drawLine(i*40-40,242,i*29,214,art::rgb(172,128,113));
  const uint16_t rail=art::rgb(82,91,111);
  for(int x=7;x<240;x+=29) canvas.fillRect(x,169,3,47,rail);
  canvas.fillRoundRect(0,164,240,6,2,rail);
  canvas.drawFastHLine(0,164,240,art::rgb(119,116,131));
  canvas.fillTriangle(8,223,30,223,25,242,art::rgb(180,105,87));
  canvas.fillTriangle(8,223,14,242,25,242,art::rgb(180,105,87));
  for(int i=0;i<5;++i) {
    int lx=18+(i%2?1:-1)*(6+i),ly=219-i*7;
    lx+=sinf(t*1.7f+i)*2;
    canvas.drawLine(20,224,lx,ly,TEAL);
    canvas.fillEllipse(lx,ly,7,3,i%2?TEAL:art::rgb(92,148,118));
  }
  bool blowing=teaTime.step==tea::COOLING;
  bool toasting=teaTime.step==tea::TOASTING;
  bool done=teaTime.rewarded;
  art::Face face=blowing?art::OPEN:done?art::LOVE:art::HAPPY;
  if(!blowing&&!toasting&&int(t*1000)%4500<160) face=art::SLEEPY;
  float petY=(data.species[selected]==2?178:171)+sinf(t*2.3f)*1.4f;
  paint.tilt=blowing?.05f:sinf(t*1.6f)*.025f;
  paint.pet(data.species[selected],68,petY,.65f,t,face,2,game::stage(p),toasting);
  canvas.fillRect(150,217,6,26,art::rgb(121,92,85));
  canvas.fillEllipse(156,213,73,13,art::rgb(135,97,83));
  canvas.fillEllipse(156,209,73,12,art::rgb(221,178,133));
  float petCupX=114,petCupY=191,userCupX=185,userCupY=197;
  if(toasting) {
    // Lift, clink, sip at the pet's mouth / toward the viewer, then set down.
    const float times[]={0,1.0f,1.45f,2.15f,2.65f,3.2f};
    const float pxs[]={114,134,134,82,82,114},pys[]={191,161,161,petY+5,petY+5,191};
    const float uxs[]={185,165,165,202,202,185},uys[]={197,161,161,228,228,197};
    int k=0; while(k<4&&a>times[k+1]) ++k;
    float f=fmaxf(0,fminf((a-times[k])/(times[k+1]-times[k]),1.0f));
    f=f*f*(3-2*f);
    petCupX=pxs[k]+(pxs[k+1]-pxs[k])*f; petCupY=pys[k]+(pys[k+1]-pys[k])*f;
    userCupX=uxs[k]+(uxs[k+1]-uxs[k])*f; userCupY=uys[k]+(uys[k+1]-uys[k])*f;
    for(int i=0;i<9;++i) {
      float reach=i/8.0f;
      canvas.fillCircle(87+(petCupX-10-87)*reach,187+(petCupY+9-187)*reach,5,art::species[data.species[selected]].coat);
    }
  }
  int px=petCupX,py=petCupY,ux=userCupX,uy=userCupY;
  if(toasting) {
    canvas.fillRoundRect(ux+6,uy+21,22,53,7,TABS[selected]);
    canvas.fillRoundRect(ux+3,uy+8,19,23,7,art::rgb(231,181,148));
  }
  float first=teaTime.step==tea::READY?0:teaTime.step==tea::POURING?fminf(a/1.1f,1.0f):1;
  float second=teaTime.step==tea::READY?0:teaTime.step==tea::POURING?fmaxf(0,fminf((a-1.3f)/1.1f,1.0f)):1;
  float steam=blowing?fmaxf(.15f,1-a/2.4f):teaTime.step>=tea::TOAST_READY?.25f:1;
  teaCup(px,py,TABS[selected],first,first>0?steam:0,now);
  teaCup(ux,uy,art::rgb(242,197,122),second,second>0?steam:0,now+700);
  if(!toasting) { center(petName(selected),112,228,1,INK); center("TU",188,228,1,INK); }
  if(teaTime.step==tea::POURING) {
    int target=a<1.3f?114:185,ky=132+int(sinf(a*4)*2),kx=target-28;
    canvas.drawCircle(kx-17,ky,10,TEAL); canvas.drawCircle(kx-17,ky,8,TEAL);
    canvas.fillEllipse(kx,ky,20,16,TEAL);
    canvas.fillTriangle(kx+9,ky+5,kx+29,ky-3,kx+23,ky+12,TEAL);
    canvas.fillRoundRect(kx-13,ky-20,26,6,3,TEAL); canvas.fillCircle(kx,ky-23,4,GOLD);
    if(fmodf(a,1.3f)<1.1f) {
      canvas.drawLine(kx+27,ky+3,target,a<1.3f?188:194,art::rgb(208,144,74));
      canvas.drawLine(kx+28,ky+3,target+1,a<1.3f?188:194,art::rgb(247,192,106));
    }
  }
  if(blowing) for(int i=0;i<3;++i) {
    int bx=97+int(fmodf(a*48+i*24,109)),by=163+i*5;
    canvas.drawLine(bx,by,bx+11,by-2,art::CREAM);
    canvas.drawLine(bx+11,by-2,bx+16,by-5,art::CREAM);
  }
  if(toasting&&a>.8f&&a<2.5f) {
    paint.heart(149,136-int((a-.8f)*13),6,PINK);
    paint.star(133,152,4,GOLD); paint.star(171,150,4,GOLD);
  }
  if(done&&!toasting) {
    float h=fmodf(t,3.8f)/3.8f;
    paint.heart(85,137-int(h*27),3+int(h*3),PINK);
  }
  resetClip();
  const char* captions[]={"Versiamo una tazza per ciascuno.","Piano piano... che profumo!","Soffiamo insieme: e' ancora caldo.","Fuuu... una brezza sulle tazze!","Adesso un piccolo cin cin!","Alla nostra giornata insieme!",""};
  const char* finishes[]={"Con te anche il sole sorride.","Restiamo qui ancora un pochino?","Il primo raggio e' tutto per noi.","Il mio posto preferito e' con te."};
  center(teaTime.step==tea::FINISHED?finishes[style]:toasting&&a>1.6f?"Mmm... che buon te'!":captions[teaTime.step],120,251,1,INK);
  const char* flavors[]={"Un profumo di menta nell'aria","Una dolce nota di pesca","Il profumo dei fiori di gelsomino","Un piccolo spicchio di limone"};
  center(teaTime.step==tea::FINISHED?"Un momento felice, da ricordare":flavors[style],120,265,1,MUTED);
  const char* actions[]={"Versa il te'","Versando...","Soffia insieme","Fuuu...","Cin cin!","Cin cin!","Un altro sorso"};
  if(teaTime.busy()) {
    panel(8,282,145,31,art::rgb(222,218,211)); center(actions[teaTime.step],80,289,2,MUTED);
  } else button(8,282,145,31,actions[teaTime.step],true);
  button(161,282,71,31,"Casa");
}
void updateTea(uint32_t now) {
  if(view!=TEA) return;
  auto& p=data.pets[selected];
  if(!p.alive||p.sleeping) { view=HOME; return; }
  if(teaTime.update(now)&&game::shareTea(p)) saveGame();
}
void foodTap(int x,int y) {
  (void)x;
  auto& p=data.pets[selected];
  if(y>=279) { view=HOME; return; }
  if(!p.alive||p.sleeping) { view=HOME; say("Prima un riposino, poi insieme"); return; }
  if(y>=94&&y<=160) {
    view=HOME;
    if(game::feed(p)) {
      const char* captions[]={"Gnam! Che profumino!","Un boccone anche per te?","Il mio momento preferito!","Pancino felice, cuore felice"};
      animate(MEAL,3900,captions[random(4)]);
    } else animate(FULL,2000,"Sono pieno... una coccola?");
    saveGame();
  } else if(y>=176&&y<=255) {
    int style=random(3); if(style>=lastTeaStyle) ++style;
    lastTeaStyle=style%4; teaTime.start(millis(),lastTeaStyle); activity=IDLE; view=TEA;
  }
}
void drawNetwork(uint32_t now){
  if(view==WIFI_VIEW){
    center("Collega il Wi-Fi",120,49,4,TEAL);
    center("Dal telefono apri Impostazioni Wi-Fi",120,90,1,INK);
    center(cloud::apName(),120,119,2,TEAL);
    center("Password temporanea",120,149,1,MUTED);
    center(cloud::apPassword(),120,168,2,INK);
    center("Poi apri nel browser:",120,204,1,MUTED);
    center("http://192.168.4.1",120,224,2,TEAL);
    center("Rete a 2,4 GHz. Si chiude in 5 minuti.",120,252,1,MUTED);
    button(10,282,106,31,forgetConfirm?"Confermi?":"Dimentica");button(124,282,106,31,"Chiudi");return;
  }
  if(view==QR_VIEW){
    center(pairRole<0?"Accesso genitore":pairRole==0?"Accesso cucciolo 1":"Accesso cucciolo 2",120,47,2,TEAL);
    if(qrOK){int scale=4,x=(240-(pairingQR.size+8)*scale)/2,y=64;canvas.fillRect(x,y,(pairingQR.size+8)*scale,(pairingQR.size+8)*scale,art::WHITE);
      for(int j=0;j<pairingQR.size;++j)for(int i=0;i<pairingQR.size;++i)if(qrcode_getModule(&pairingQR,i,j))canvas.fillRect(x+(i+4)*scale,y+(j+4)*scale,scale,scale,INK);
    }else center(cloud::connected()?"Preparazione QR...":"Collega prima il Wi-Fi",120,156,2,MUTED);
    if(!pendingPhone.isEmpty()){center(pendingLabel.c_str(),120,266,1,TEAL);button(10,285,220,29,"Conferma questo telefono",true);}
    else button(10,282,220,31,"Indietro (QR valido 5 min)");return;
  }
  center("Rete e famiglia",120,48,4,TEAL);
  center(WiFi.status()!=WL_CONNECTED?"Wi-Fi non connesso":cloud::connected()?"Wi-Fi e server: collegati":"Wi-Fi OK, server non raggiungibile",120,74,1,MUTED);
  button(10,86,220,28,"Configura / cambia Wi-Fi");
  button(10,125,220,28,pairRole<0?"Permessi: genitore":pairRole==0?"Permessi: cucciolo 1":"Permessi: cucciolo 2");
  button(10,166,220,28,"Collega telefono con QR",true);
  button(10,208,220,28,data.vacation?"Riprendi dalle vacanze":"Attiva pausa vacanze");
  if(!pendingPhone.isEmpty())button(10,249,220,28,"Conferma nuovo telefono",true);
  else center(cloud::configured()?cloud::otaStatus():"Connessione cloud da configurare",120,256,1,MUTED);
  button(10,289,220,25,"Torna al cucciolo");
}
void encodeState(JsonObject out){
  out["version"]=TAMA_VERSION;out["otaStatus"]=cloud::otaStatus();out["revision"]=data.sequence;out["vacation"]=data.vacation;
  JsonArray pets=out["pets"].to<JsonArray>();
  for(int i=0;i<2;++i){auto o=pets.add<JsonObject>();const auto& p=data.pets[i];o["species"]=data.species[i];o["name"]=data.names[i];o["generation"]=data.generation[i];o["minutes"]=p.minutes;o["care"]=p.care;o["critical"]=p.critical;o["food"]=p.food;o["joy"]=p.joy;o["clean"]=p.clean;o["energy"]=p.energy;o["health"]=p.health;o["sleeping"]=p.sleeping;o["alive"]=p.alive;o["busy"]=i==selected&&(view==PLAYING||view==TEA||view==WALK||activity!=IDLE);}
}
bool decodeRestore(JsonObject state){
  if(!state["pets"].is<JsonArray>()||state["pets"].size()!=2||!state["vacation"].is<bool>())return false;
  SaveData restored=data;
  for(int i=0;i<2;++i){JsonObject o=state["pets"][i];game::Pet p;
    const char* stats[]={"food","joy","clean","energy","health"};for(auto key:stats)if(!o[key].is<int>()||o[key].as<int>()<0||o[key].as<int>()>100)return false;
    int species=o["species"]|-1,name=o["name"]|-1;if((species!=255&&(species<0||species>=10))||(name!=255&&(name<0||name>=20))||(species==255&&name!=255))return false;
    p.food=o["food"];p.joy=o["joy"];p.clean=o["clean"];p.energy=o["energy"];p.health=o["health"];
    if(!o["minutes"].is<uint32_t>()||!o["care"].is<uint16_t>()||!o["critical"].is<uint16_t>()||!o["alive"].is<bool>()||!o["sleeping"].is<bool>())return false;
    p.minutes=o["minutes"];p.care=o["care"];p.critical=o["critical"];p.alive=o["alive"];p.sleeping=o["sleeping"];if(!game::valid(p))return false;
    restored.pets[i]=p;restored.species[i]=species;restored.names[i]=name;++restored.generation[i];}
  restored.vacation=state["vacation"];data=restored;return true;
}
void remoteCommand(JsonObject c){
  uint32_t id=c["id"]|0;if(!id||id<=data.lastCommand)return;
  if(c["expires"].as<time_t>()<time(nullptr))return;
  SaveData previous=data;int i=c["pet"]|0;String action=c["action"]|"";uint8_t result=0;
  if(i<0||i>1||c["generation"].as<uint32_t>()!=data.generation[i])result=4;
  else if(cloud::updating()||((i==selected||action=="restore"||action=="vacation"||action=="ota")&&(view==PLAYING||view==TEA||view==WALK)))result=2;
  else if(data.vacation&&action!="vacation"&&action!="restore"&&action!="ota")result=3;
  else if(action=="vacation"){data.vacation=c["value"].as<bool>();lastMinute=millis();activity=IDLE;view=HOME;}
  else if(action=="restore"){if(!decodeRestore(c["state"]))result=4;}
  else if(action=="reset")storage::resetProfile(data,i);
  else if(action=="ota"){}
  else if(!adopted(i)||!data.pets[i].alive)result=1;
  else {auto& p=data.pets[i];bool done=false;
    if(action=="feed")done=game::feed(p);
    else if(action=="wash")done=game::wash(p);
    else if(action=="heal")done=game::heal(p);
    else if(action=="sleep"){p.sleeping=c["value"].as<bool>();done=true;}
    else if(action=="tea")done=game::shareTea(p);
    else if(action=="palermo")done=game::walkPalermo(p);
    else if(action=="play")done=game::play(p,constrain(c["score"].as<int>(),0,10));
    else if(action=="cuddle")done=!p.sleeping;
    if(!done)result=1;
  }
  data.lastCommand=id;data.lastResult=result;saveGame();
  if(!lastSaveOK){data=previous;return;}
  if(!result){
    if(action=="restore"||action=="reset"){lastMinute=millis();selectProfile(selected);}
    else if(action=="ota")cloud::requestOTA(id);
    else if(i==selected&&view==HOME&&!data.vacation){
      if(action=="feed")animate(MEAL,3900,"Una pappa arrivata dal telefono!");
      else if(action=="wash")animate(BATH,4200,"Un bagnetto anche da lontano!");
      else if(action=="heal")animate(MEDICINE,3800,"Grazie delle cure a distanza!");
      else if(action=="palermo")animate(VICTORY,3300,"Una passeggiata a Palermo insieme!");
      else if(action=="tea"||action=="play"||action=="cuddle")animate(CUDDLE,3000,"Il tuo telefono mi manda coccole!");
    }
  }
}
uint32_t managedRevision=0,managedFingerprint=0;
bool syncLoaded=false,managedGame=false;
uint32_t gameFingerprint(){
  JsonDocument normalized;encodeState(normalized.to<JsonObject>());
  normalized.remove("version");normalized.remove("otaStatus");normalized.remove("revision");
  for(auto p:normalized["pets"].as<JsonArray>())p.as<JsonObject>().remove("busy");
  String json;serializeJson(normalized,json);return storage::hash(json.c_str(),json.length());
}
void receiveManaged(JsonDocument& doc){
  managedGame=true;
  if(!doc["state"].is<JsonObject>())return;
  uint32_t localFingerprint=gameFingerprint();
  SaveData old=data;
  if(!decodeRestore(doc["state"]))return;
  for(int i=0;i<2;i++)data.generation[i]=doc["state"]["pets"][i]["generation"].as<uint32_t>();
  uint32_t fingerprint=gameFingerprint(),revision=doc["revision"]|0;
  if(!revision){data=old;return;}
  if(doc["echo"].as<String>()!=String(localFingerprint)||view==PLAYING||view==TEA||activity!=IDLE){
    data=old;
    // Acknowledge an accepted earlier snapshot without overwriting newer local care.
    // Its canonical fingerprint must match the echoed request exactly.
    if(doc["echo"].as<String>()==String(fingerprint)&&doc["conflict"]!=true){
      if(managedRevision!=revision||managedFingerprint!=fingerprint){managedRevision=revision;managedFingerprint=fingerprint;if(!dryRun)cloud::saveSync(revision,fingerprint);}
    }
    return;
  }
  if(fingerprint!=managedFingerprint||revision!=managedRevision){
    saveGame();if(!lastSaveOK){data=old;return;}
    managedRevision=revision;managedFingerprint=fingerprint;if(!dryRun)cloud::saveSync(revision,fingerprint);
    lastMinute=millis();
    // A walk applies its reward only at the end, so clock updates can arrive during it.
    // A reset/adoption from another client must cancel the old pet's unfinished trip.
    if(old.species[selected]!=data.species[selected]||old.names[selected]!=data.names[selected]||
       (view==WALK&&old.generation[selected]!=data.generation[selected]))selectProfile(selected);
    if(doc["conflict"]==true)animate(CUDDLE,3500,"Copia locale salvata nei backup web");
  }
}
void cloudLoop(uint32_t now){
  if(!syncLoaded){cloud::loadSync(managedRevision,managedFingerprint);syncLoaded=true;managedGame=managedRevision>0;}
  String incoming;if(cloud::receive(incoming)){JsonDocument doc;if(!deserializeJson(doc,incoming)){
    if(doc["managed"]==true)receiveManaged(doc);
    else if(doc["command"].is<JsonObject>())remoteCommand(doc["command"]);
    pendingPhone=doc["pending"]["id"]|"";pendingLabel=doc["pending"]["label"]|"";
    if(!approvePhone.isEmpty()&&pendingPhone!=approvePhone){approvePhone="";view=NETWORK;}
    String url=doc["pair"]|"";if(url.length()&&url!=pairURL){pairURL=url;qrOK=qrcode_initText(&pairingQR,qrModules,6,ECC_LOW,pairURL.c_str())==0;}
  }}
  if(now-lastCloudPublish<500)return;lastCloudPublish=now;
  if(pairNonce.length()&&now-pairAt>300000){pairNonce="";pairURL="";qrOK=false;}
  JsonDocument out;encodeState(out["state"].to<JsonObject>());
  out["protocol"]=5;out["baseRevision"]=managedRevision;uint32_t tag=gameFingerprint();out["localTag"]=String(tag);out["changed"]=managedRevision>0&&tag!=managedFingerprint;
  out["ack"]=data.lastCommand;const char* results[]={"ok","Azione non disponibile","Cucciolo occupato","Partita in pausa","Partita cambiata o dati non validi","Errore memoria"};out["result"]=results[data.lastResult];
  if(pairNonce.length()){out["pair"]["nonce"]=pairNonce;out["pair"]["role"]=pairRole;}
  if(approvePhone.length())out["approve"]=approvePhone;
  String payload;serializeJson(out,payload);cloud::publish(payload);
}

void renderBand(uint32_t now,int offset,bool push) {
  if(view==INFO) {
    canvas.resetViewport(); canvas.setOrigin(0,0);
    canvas.setSwapBytes(true);
    canvas.pushImage(0,0,240,160,splash::pixels+offset*240);
    canvas.setSwapBytes(false);
    tileY=offset; resetClip();
    if(!bootSplash) {
      canvas.fillRect(0,309,240,11,INK);
      center("Tocca per tornare - v" TAMA_VERSION,120,311,1,art::WHITE);
    }
    canvas.resetViewport();
    if(push) canvas.pushSprite(0,offset);
    return;
  }
  tileY=offset; resetClip(); canvas.fillSprite(BG);
  if(view==PICK_PET) drawPetChoice(now);
  else if(view==PICK_NAME) drawNameChoice(now);
  else if(view==HOME) drawHome(now);
  else if(view==GAME_MENU) drawGameMenu(now);
  else if(view==PLAYING) drawGame(now);
  else if(view==SETTINGS) drawSettings(now);
  else if(view==FOOD_MENU) drawFoodMenu(now);
  else if(view==TEA) drawTea(now);
  else if(view==WALK) drawWalk(now);
  else if(view==NETWORK||view==QR_VIEW||view==WIFI_VIEW) drawNetwork(now);
  else {
    center("Ricominciare da zero?",120,73,2,TABS[selected]);
    center(petName(selected),120,109,4,INK);
    char line[40]; snprintf(line,sizeof(line),"Solo il cucciolo %d ripartira'.",selected+1);
    center(line,120,151,1,MUTED);
    center("Perderai i suoi progressi.",120,175,2,INK);
    center("L'altro cucciolo resta com'e'.",120,202,1,MUTED);
    button(10,246,105,42,"Annulla"); button(125,246,105,42,"Ricomincia",true);
  }
  tabs();
  canvas.resetViewport();
  if(push) canvas.pushSprite(0,offset);
}
void draw(uint32_t now) {
  renderedAt=now;
  renderBand(now,0,true);
  renderBand(now,160,true);
}
void gameTap(int x,int y,uint32_t now) {
  if(y>=280) { endGame(); return; }
  if(y<82||y>259) return;
  bool hit=false;
  if(gameKind==0) {
    if(abs(x-targetX)<27&&abs(y-targetY)<27) { hit=true; nextTarget(now); }
  } else if(gameKind==1) {
    for(int i=0;i<3;++i) {
      int bx=bubblesX[i]+sinf(now/650.0f+i)*7,by=bubblesY[i]+cosf(now/800.0f+i)*6;
      if((x-bx)*(x-bx)+(y-by)*(y-by)<29*29) { hit=true; bubblesY[i]=random(112,229); break; }
    }
  } else if(!jumpStart||now-jumpStart>=750) jumpStart=now;
  if(hit) { ++score; sparkTime=now; sparkX=x; sparkY=y; }
}
void homeTap(int x,int y) {
  auto& p=data.pets[selected];
  if(data.vacation&&!(y>=42&&y<70&&x>=165)){say("Pausa vacanze: apri Menu > Rete");return;}
  if(y>=42&&y<70&&x>=165) { view=SETTINGS; activity=IDLE; messageUntil=0; return; }
  if(!p.alive) { if(y>=258&&y<=300) { restartReturn=HOME; view=REBIRTH; } return; }
  if(y>=253&&y<=282) {
    if(x<81) {
      if(p.sleeping) { say("Prima svegliami, per favore"); return; }
      activity=IDLE; view=FOOD_MENU;
    } else if(x<159) {
      if(p.sleeping) say("Prima svegliami, per favore");
      else if(p.energy<15) say("Un riposino e poi giochiamo");
      else { activity=IDLE; view=GAME_MENU; }
    } else {
      if(p.sleeping) { say("Prima svegliami, per favore"); return; }
      game::wash(p);
      const char* captions[]={"Bolle, bolle dappertutto!","Splash! Adoro l'acqua!","Pulito e profumato!","Mi fai il solletico!"};
      animate(BATH,4200,captions[random(4)]);
    }
    saveGame();
  } else if(y>=287&&y<=316) {
    if(x<120) {
      p.sleeping=!p.sleeping;
      if(p.sleeping) animate(BEDTIME,3800,"Un ultimo sbadiglio... buonanotte");
      else animate(CUDDLE,2700,"Buongiorno! Che si fa oggi?");
    } else {
      if(p.sleeping) { say("Prima svegliami, per favore"); return; }
      bool treated=game::heal(p);
      const char* captions[]={"Un po' di cura fa miracoli","Grazie di pensare a me!","Il dottore dice: tante coccole","Controllino fatto. Tutto bene!"};
      animate(MEDICINE,3800,treated?"Mi sento gia' meglio!":captions[random(4)]);
    }
    saveGame();
  } else if(y>=70&&y<=197) {
    if(p.sleeping) say("Ssshh... sto sognando di te");
    else {
      const char* captions[]={"Ti voglio un mondo di bene!","Ancora una coccola!","Il mio umano preferito!","Con te ogni giorno e' speciale"};
      animate(CUDDLE,3000,captions[random(4)]);
    }
  }
}
void tap(int x,int y) {
  uint32_t now=millis();
  if(cloud::updating()) return;
  if(view==INFO) { view=SETTINGS; return; }
  if(y<40) { if(view==PLAYING) endGame(); selectProfile(x<120?0:1); return; }
  if(data.vacation&&(view==FOOD_MENU||view==GAME_MENU)){view=HOME;return;}
  if(view==PICK_PET) {
    if(y>=204&&y<=243) {
      if(x<48) choice=(choice+9)%10;
      else if(x>191) choice=(choice+1)%10;
    } else if(y>=265&&y<=300) {
      data.species[selected]=choice; data.candidates[selected]=choice;
      view=PICK_NAME; namePage=0; nameChoice=-1;
    } else if(y>=70&&y<197) { choice=(choice+1)%10; }
    saveGame();
  } else if(view==PICK_NAME) {
    if(y>=183&&y<256) {
      int row=(y-183)/40;
      if(row<2 && (y-183)%40<33) nameChoice=namePage*4+row*2+(x<120?0:1);
    } else if(y>=282) {
      if(x<45) namePage=(namePage+4)%5;
      else if(x>194) namePage=(namePage+1)%5;
      else if(nameChoice>=0) {
        data.names[selected]=nameChoice; data.pets[selected]=game::Pet{};
        data.namePages[selected]=namePage; data.nameChoices[selected]=nameChoice;
        view=HOME; animate(WELCOME,4400,"La nostra avventura inizia qui!");
      }
    }
    saveGame();
  } else if(view==HOME) homeTap(x,y);
  else if(view==FOOD_MENU) foodTap(x,y);
  else if(view==TEA) {
    if(y>=282&&y<=313) {
      if(x>=161) view=HOME;
      else if(x>=8&&x<=153) teaTime.act(now);
    }
  }
  else if(view==WALK) {
    if(y>=285&&y<=314) {if(x>=161)view=HOME;else if(x>=8&&x<=153)walkNext(now);}
  }
  else if(view==GAME_MENU) {
    if(y>=268&&y<=294)startWalk();
    else if(y>=78&&y<261) { int kind=(y-78)/64; if(kind<3&&(y-78)%64<55) startGame(kind); }
    else if(y>=290) view=HOME;
  } else if(view==PLAYING) gameTap(x,y,now);
  else if(view==SETTINGS) {
    if(y>=215&&y<=242){view=NETWORK;return;}
    if(y>=250&&y<=278) {
      if(x<120) { saveGame(); say(lastSaveOK?"Partita salvata!":"Salvataggio non riuscito"); }
      else { restartReturn=SETTINGS; view=REBIRTH; }
    } else if(y>=287) view=x<120?INFO:HOME;
  } else if(view==NETWORK) {
    if(y>=83&&y<=112){view=WIFI_VIEW;forgetConfirm=false;cloud::portal(true);}
    else if(y>=123&&y<=153){pairRole=pairRole==1?-1:pairRole+1;}
    else if(y>=165&&y<=195&&cloud::connected()){
      char nonce[40];snprintf(nonce,sizeof(nonce),"%08lx%08lx%08lx",(unsigned long)esp_random(),(unsigned long)esp_random(),(unsigned long)esp_random());
      pairNonce=nonce;pairURL="";qrOK=false;pairAt=now;view=QR_VIEW;
    } else if(y>=207&&y<=237){data.vacation=!data.vacation;lastMinute=now;saveGame();}
    else if(y>=247&&y<=277&&!pendingPhone.isEmpty()){approvePhone=pendingPhone;}
    else if(y>=287)view=HOME;
  } else if(view==QR_VIEW){
    if(y>=277&&y<=315){if(!pendingPhone.isEmpty())approvePhone=pendingPhone;else view=NETWORK;}
  } else if(view==WIFI_VIEW){
    if(y>=282){if(x<120){if(forgetConfirm){cloud::forget();forgetConfirm=false;}else forgetConfirm=true;}else{cloud::portal(false);view=NETWORK;forgetConfirm=false;}}
  } else if(view==REBIRTH&&y>=246&&y<=288) {
    if(x<120) view=restartReturn;
    else {
      SaveData previous=data;
      storage::resetProfile(data,selected); saveGame();
      if(lastSaveOK) selectProfile(selected);
      else { data=previous; view=SETTINGS; say("Riavvio annullato: errore memoria"); }
    }
  }
}
void report() {
  Serial.printf("TAMAGOTCHI " TAMA_VERSION " ready; time=%s; save=%s; heap=%u; view=%d; selected=%d; copy=%c; seq=%lu; off=pause\n",synced?"NTP":"offline",lastSaveOK?"OK":"ERROR",ESP.getFreeHeap(),view,selected+1,activeSlot==0?'A':'B',(unsigned long)data.sequence);
  Serial.printf("wifi=%d cloud=%d version=%s ota=%s\n",int(WiFi.status()),cloud::connected(),TAMA_VERSION,cloud::otaStatus());
  for(int i=0;i<2;++i) {
    const auto& p=data.pets[i];
    Serial.printf("pet=%d species=%s name=%s adopted=%d age_min=%lu food=%u joy=%u clean=%u energy=%u health=%u alive=%d sleeping=%d\n",i+1,data.species[i]<10?art::species[data.species[i]].label:"unselected",petName(i),adopted(i),(unsigned long)p.minutes,p.food,p.joy,p.clean,p.energy,p.health,p.alive,p.sleeping);
  }
}
void captureScreen() {
  // Lossless runs of RGB565 pixels: flat artwork transfers in seconds, not 20s.
  Serial.print("\nFRAME_RLE\n240 320\n");
  uint8_t buffer[512]; size_t used=0;
  auto emit=[&](uint16_t count,uint16_t color) {
    buffer[used++]=count&255; buffer[used++]=count>>8;
    buffer[used++]=color&255; buffer[used++]=color>>8;
    if(used==sizeof(buffer)) { Serial.write(buffer,used); used=0; }
  };
  uint16_t previous=0,count=0;
  uint32_t snapshot=renderedAt;
  for(int band=0;band<2;++band) {
    renderBand(snapshot,band*160,false);
    for(int y=0;y<160;++y) for(int x=0;x<240;++x) {
      uint16_t color=canvas.readPixel(x,y);
      if(!count) { previous=color; count=1; }
      else if(color==previous&&count<65535) ++count;
      else { emit(count,previous); previous=color; count=1; }
    }
  }
  emit(count,previous); if(used) Serial.write(buffer,used);
  Serial.print("\nFRAME_END\n");
}
void preview(int kind,int action,int variation,int phase) {
  // Render-only USB diagnostic. Never changes either child's saved game.
  SaveData saved=data;
  View savedView=view; Activity savedActivity=activity;
  int savedVariant=variant;
  uint32_t savedStart=activityStart,savedUntil=messageUntil;
  const char* savedMessage=message;
  data.species[selected]=constrain(kind,0,9); data.names[selected]=4;
  data.pets[selected]=game::Pet{};
  view=HOME; activity=static_cast<Activity>(constrain(action,0,9));
  if(activity==BEDTIME) data.pets[selected].sleeping=true;
  variant=constrain(variation,0,3); activityStart=100000; messageUntil=0;
  draw(100000+constrain(phase,0,10000)); captureScreen();
  data=saved; view=savedView; activity=savedActivity; variant=savedVariant;
  activityStart=savedStart; messageUntil=savedUntil; message=savedMessage;
  draw(millis());
}
void previewMenu(View target) {
  View previous=view; view=target;
  draw(millis()); captureScreen(); view=previous; draw(millis());
}
void previewTea(int kind,int step,int style,int phase) {
  SaveData saved=data; View oldView=view; tea::Session oldTea=teaTime;
  data.species[selected]=constrain(kind,0,9); data.names[selected]=4;
  data.pets[selected]=game::Pet{};
  view=TEA; teaTime.start(100000,style);
  teaTime.step=static_cast<tea::Step>(constrain(step,0,6));
  teaTime.rewarded=teaTime.step==tea::FINISHED;
  teaTime.actionAt=100000+step*4000;
  draw(teaTime.actionAt+constrain(phase,0,30000)); captureScreen();
  data=saved; view=oldView; teaTime=oldTea; draw(millis());
}
void testRestartFlow() {
  SaveData saved=data;
  int oldSelected=selected,oldChoice=choice,oldNamePage=namePage,oldNameChoice=nameChoice,oldSlot=activeSlot;
  View oldView=view,oldReturn=restartReturn; Activity oldActivity=activity;
  int oldVariant=variant,oldVariants[10]; memcpy(oldVariants,lastVariants,sizeof(oldVariants));
  uint32_t oldStart=activityStart,oldDuration=activityDuration,oldUntil=messageUntil,oldAttempt=lastSaveAttempt,oldMinute=lastMinute;
  const char* oldMessage=message; bool oldSaveOK=lastSaveOK;
  tea::Session oldTea=teaTime; int oldTeaStyle=lastTeaStyle;
  walk::Session oldWalk=walkTime; int oldWalkStyle=lastWalkStyle;
  dryRun=true; selected=0; view=HOME;data.vacation=false;
  tap(200,54); bool ok=view==SETTINGS;
  tap(50,300); ok=ok&&view==INFO;
  tap(20,20); ok=ok&&view==SETTINGS&&selected==0&&memcmp(&data.pets,&saved.pets,sizeof(data.pets))==0;
  tap(176,252); ok=ok&&view==REBIRTH;
  tap(50,265); ok=ok&&view==SETTINGS&&memcmp(&data.pets,&saved.pets,sizeof(data.pets))==0;
  tap(176,252); tap(176,267);
  ok=ok&&view==PICK_PET&&data.species[0]==UNSET&&data.names[0]==UNSET&&data.pets[0].minutes==0;
  ok=ok&&memcmp(&data.pets[1],&saved.pets[1],sizeof(game::Pet))==0&&data.species[1]==saved.species[1]&&data.names[1]==saved.names[1];
  tap(120,279); ok=ok&&view==PICK_NAME;
  tap(60,198); tap(120,295);
  ok=ok&&view==HOME&&data.species[0]<10&&data.names[0]==0&&data.pets[0].minutes==0;
  // Exercise the same touch routes as the screen, with flash writes disabled.
  tap(40,266); ok=ok&&view==FOOD_MENU;
  tap(120,120); ok=ok&&view==HOME&&activity==MEAL&&data.pets[0].food==100;
  tap(40,266); tap(120,205); ok=ok&&view==TEA&&teaTime.step==tea::READY;
  auto beforeTea=data.pets[0];
  tap(70,295); uint32_t pouredAt=teaTime.actionAt;
  tap(70,295); ok=ok&&teaTime.actionAt==pouredAt;
  updateTea(pouredAt+2600); ok=ok&&teaTime.step==tea::COOL_READY;
  tap(70,295); updateTea(teaTime.actionAt+2400); ok=ok&&teaTime.step==tea::TOAST_READY;
  tap(70,295); updateTea(teaTime.actionAt+3200);
  ok=ok&&teaTime.step==tea::FINISHED&&data.pets[0].joy==game::add(beforeTea.joy,8);
  ok=ok&&data.pets[0].food==beforeTea.food&&data.pets[0].care==beforeTea.care+1;
  uint32_t rewardedSeq=data.sequence;
  tap(70,295); updateTea(teaTime.actionAt+3200);
  ok=ok&&data.sequence==rewardedSeq&&data.pets[0].care==beforeTea.care+1;
  tap(197,295); ok=ok&&view==HOME;
  tap(40,266); tap(120,205); tap(70,295); tap(180,22);
  auto other=data.pets[1]; updateTea(teaTime.actionAt+3200);
  ok=ok&&selected==1&&view!=TEA&&memcmp(&other,&data.pets[1],sizeof(other))==0;
  ok=ok&&memcmp(&data.pets[1],&saved.pets[1],sizeof(game::Pet))==0;
  selected=0;view=HOME;data.pets[0]=game::Pet{};data.vacation=false;
  tap(120,266);tap(100,281);ok=ok&&view==WALK;
  auto beforeWalk=data.pets[0];walkNext(walkTime.actionAt+7999);ok=ok&&walkTime.step==0;
  walkNext(walkTime.actionAt+8000);walkNext(walkTime.actionAt+8000);walkNext(walkTime.actionAt+8000);
  ok=ok&&view==HOME&&data.pets[0].energy==beforeWalk.energy-6&&data.pets[0].care==beforeWalk.care+1;
  auto afterWalk=data.pets[0];walkNext(walkTime.actionAt+16000);ok=ok&&memcmp(&afterWalk,&data.pets[0],sizeof(afterWalk))==0;
  tap(120,266);tap(100,281);tap(195,298);ok=ok&&view==HOME&&memcmp(&afterWalk,&data.pets[0],sizeof(afterWalk))==0;
  // Apply remote commands to a RAM-only game: no network or flash side effects.
  selected=0;view=HOME;activity=IDLE;data.vacation=false;data.lastCommand=0;data.species[0]=0;data.names[0]=0;data.pets[0]=game::Pet{};
  JsonDocument command;auto c=command.to<JsonObject>();c["id"]=1;c["pet"]=0;c["generation"]=data.generation[0];c["expires"]=uint32_t(time(nullptr)+100);c["action"]="feed";
  remoteCommand(c);auto fed=data.pets[0];ok=ok&&data.lastCommand==1&&data.lastResult==0&&fed.food==100;
  remoteCommand(c);ok=ok&&memcmp(&fed,&data.pets[0],sizeof(fed))==0;
  c["id"]=2;c["generation"]=data.generation[0]+1;remoteCommand(c);ok=ok&&data.lastResult==4&&memcmp(&fed,&data.pets[0],sizeof(fed))==0;
  c["id"]=3;c["generation"]=data.generation[0];c["action"]="vacation";c["value"]=true;remoteCommand(c);ok=ok&&data.vacation;
  c["id"]=4;c["action"]="wash";remoteCommand(c);ok=ok&&data.lastResult==3;
  c["id"]=5;c["action"]="vacation";c["value"]=false;remoteCommand(c);ok=ok&&!data.vacation;
  // Managed snapshots cannot overwrite an action made while a request was in flight.
  uint32_t oldManagedRevision=managedRevision,oldManagedFingerprint=managedFingerprint;bool oldManagedGame=managedGame;
  view=HOME;activity=IDLE;JsonDocument canonical;encodeState(canonical["state"].to<JsonObject>());
  canonical["revision"]=99;canonical["echo"]=String(gameFingerprint());canonical["state"]["pets"][0]["food"]=42;
  receiveManaged(canonical);ok=ok&&data.pets[0].food==42&&managedRevision==99;
  canonical["echo"]="not-the-current-state";canonical["state"]["pets"][0]["food"]=1;
  receiveManaged(canonical);ok=ok&&data.pets[0].food==42;
  encodeState(canonical["state"].to<JsonObject>());canonical["revision"]=100;canonical["echo"]=String(gameFingerprint());
  data.pets[0].food=30;receiveManaged(canonical);
  ok=ok&&data.pets[0].food==30&&managedRevision==100&&managedFingerprint!=gameFingerprint();
  view=WALK;activity=IDLE;encodeState(canonical["state"].to<JsonObject>());
  canonical["revision"]=101;canonical["echo"]=String(gameFingerprint());canonical["state"]["pets"][0]["energy"]=66;
  receiveManaged(canonical);ok=ok&&view==WALK&&data.pets[0].energy==66&&managedRevision==101;
  encodeState(canonical["state"].to<JsonObject>());canonical["revision"]=102;canonical["echo"]=String(gameFingerprint());
  canonical["state"]["pets"][0]["generation"]=data.generation[0]+1;
  receiveManaged(canonical);ok=ok&&view!=WALK;
  managedRevision=oldManagedRevision;managedFingerprint=oldManagedFingerprint;managedGame=oldManagedGame;
  data=saved; selected=oldSelected; choice=oldChoice; namePage=oldNamePage; nameChoice=oldNameChoice; activeSlot=oldSlot;
  view=oldView; restartReturn=oldReturn; activity=oldActivity; variant=oldVariant;
  memcpy(lastVariants,oldVariants,sizeof(oldVariants));
  activityStart=oldStart; activityDuration=oldDuration; messageUntil=oldUntil; lastSaveAttempt=oldAttempt;lastMinute=oldMinute;
  message=oldMessage; lastSaveOK=oldSaveOK; dryRun=false;
  teaTime=oldTea; lastTeaStyle=oldTeaStyle; walkTime=oldWalk;lastWalkStyle=oldWalkStyle;
  Serial.println(ok?"UI TEST OK: restart, adoption, tea, Palermo walk and cancellation, remote deduplication, managed snapshots, in-flight protection, sequential local care, stale generation, vacation, profile isolation; real saves unchanged":"UI TEST FAILED; real saves unchanged");
}
void serialInput() {
  if(!Serial.available()) return;
  char command=Serial.read();
  if(command=='?') report();
  else if(command=='W') {String line=Serial.readStringUntil('\n');JsonDocument settings;if(!deserializeJson(settings,line)&&settings["ssid"].is<String>()&&settings["password"].is<String>()&&cloud::configureNetwork(settings["ssid"],settings["password"]))Serial.println("Wi-Fi configuration saved");else Serial.println("Wi-Fi configuration rejected");}
  else if(command=='K') {
    String line=Serial.readStringUntil('\n');line.trim();int split=line.indexOf(' ');
    if(split>0&&cloud::provision(line.substring(0,split),line.substring(split+1))){Serial.println("Provisioned. Restarting.");delay(100);ESP.restart();}
  }
  else if(command=='L'){int x=Serial.parseInt(),y=Serial.parseInt();if(x>=0&&x<240&&y>=0&&y<320)tap(x,y);}
  else if(command=='N'){view=NETWORK;draw(millis());captureScreen();}
  else if(command=='T') testRestartFlow();
  else if(command=='M') previewMenu(SETTINGS);
  else if(command=='I') previewMenu(INFO);
  else if(command=='C') previewMenu(REBIRTH);
  else if(command=='F') previewMenu(FOOD_MENU);
  else if(command=='S') captureScreen();
  else if(command=='P') {
    String line=Serial.readStringUntil('\n');
    int kind,action,variation,phase;
    if(sscanf(line.c_str(),"%d %d %d %d",&kind,&action,&variation,&phase)==4) preview(kind,action,variation,phase);
  } else if(command=='Q') {
    String line=Serial.readStringUntil('\n');
    int kind,step,style,phase;
    if(sscanf(line.c_str(),"%d %d %d %d",&kind,&step,&style,&phase)==4) previewTea(kind,step,style,phase);
  }
}
} // namespace

void appSetup() {
  Serial.begin(115200); Serial.setTimeout(80);
  pinMode(21,OUTPUT); analogWrite(21,220);
  tft.init(); tft.setRotation(2); tft.invertDisplay(false);
  canvas.setColorDepth(16);
  if(!canvas.createSprite(240,160)) {
    tft.fillScreen(TFT_BLACK); tft.setTextColor(TFT_WHITE);
    tft.drawString("Memoria insufficiente",10,80,2);
    Serial.println("FATAL sprite allocation"); delay(2000);ESP.restart();
  }
  // Reuse the two-band canvas; the illustration stays in flash.
  bootSplash=true; view=INFO; draw(millis());
  const uint32_t splashShownAt=millis();
  while(uint32_t(millis()-splashShownAt)<splash::durationMs) delay(5);
  Serial.printf("SPLASH duration=%lu ms\n",(unsigned long)(millis()-splashShownAt));
  bootSplash=false;
  touchSPI.begin(25,39,32); pinMode(33,OUTPUT); digitalWrite(33,HIGH);
  touch.begin(touchSPI); touch.setRotation(2);
  storageOK=prefs.begin("tamagotchi",false);
  loadGame();
  WiFi.mode(WIFI_STA); WiFi.begin();
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3","pool.ntp.org","time.google.com");
  lastFrame=lastInput=millis(); lastMinute=millis()-data.minuteRemainder; clockReady=true;
  selectProfile(data.selected);
  saveGame(); // Establish both slots when migrating from the legacy save.
  cloud::begin();
  if(!cloud::hasSavedNetwork()){view=WIFI_VIEW;forgetConfirm=false;cloud::portal(true);}
  draw(millis()); report();
}
void appLoop() {
  uint32_t now=millis();
  uint32_t elapsed=(now-lastMinute)/60000;
  if(data.vacation||cloud::updating()||(managedGame&&cloud::connected())){lastMinute=now;elapsed=0;}
  if(elapsed) {
    for(int i=0;i<2;++i) if(adopted(i)) game::advance(data.pets[i],elapsed);
    lastMinute+=elapsed*60000;
    saveGame();
  }
  time_t epoch=time(nullptr);
  if(!synced&&epoch>1700000000) { synced=true; report(); }
  // Wall-clock time never advances pets while the device is powered off.
  if(!lastSaveOK&&storageOK&&now-lastSaveAttempt>5000) saveGame();
  if(activity!=IDLE&&now-activityStart>=activityDuration) activity=IDLE;
  updateGame(now);
  updateTea(now);
  if(view==WALK&&(!data.pets[selected].alive||data.pets[selected].sleeping||data.vacation))view=HOME;
  cloudLoop(now);
  cloud::process();
  static bool checkedOTA=false;
  if(!checkedOTA&&now>15000&&lastSaveOK&&storageOK){esp_ota_mark_app_valid_cancel_rollback();checkedOTA=true;}
  if(!checkedOTA&&now>30000){esp_ota_img_states_t status;const auto* running=esp_ota_get_running_partition();if(esp_ota_get_state_partition(running,&status)==ESP_OK&&status==ESP_OTA_IMG_PENDING_VERIFY)ESP.restart();}
  bool down=touch.touched();
  static bool consumed=false;
  if(down) {
    TS_Point point=touch.getPoint(); down=point.z>=80&&point.z<=4000;
    if(down) {
      lastX=constrain(map(point.x,562,3604,0,240),0,239);
      lastY=constrain(map(point.y,544,3720,0,320),0,319);
      if(!wasDown) {
        pressX=lastX; pressY=lastY; pressTime=now; consumed=dimmed;
        if(dimmed) { dimmed=false; analogWrite(21,220); }
      }
      lastInput=now;
    }
  }
  if(!down&&wasDown&&!consumed&&now-pressTime>=20) {
    if(view==PICK_PET&&pressY>=70&&pressY<250&&abs(lastX-pressX)>42&&abs(lastY-pressY)<65) { choice=(choice+(lastX<pressX?1:9))%10; saveGame(); }
    else tap(lastX,lastY);
  }
  wasDown=down;
  if(!dimmed&&view!=PLAYING&&now-lastInput>120000) { dimmed=true; analogWrite(21,35); }
  if(now-lastFrame>=45) { draw(now); lastFrame=now; }
  serialInput(); delay(3);
}
