#pragma once
#include <TFT_eSPI.h>
#include <math.h>

namespace art {
inline uint16_t rgb(int r, int g, int b) { return ((r&248)<<8)|((g&252)<<3)|(b>>3); }
const uint16_t INK=rgb(35,48,67), CREAM=rgb(255,246,221), WHITE=rgb(255,255,255);
struct Species { const char* label; const char* personality; uint16_t coat, shade, accent; };
const Species species[] = {
  {"Gatto", "Curioso e un po' birichino", rgb(246,174,81),rgb(196,113,47),rgb(255,217,170)},
  {"Cagnolino", "Un piccolo amico fedele",rgb(183,127,90),rgb(113,76,65),rgb(239,206,163)},
  {"Coniglio", "Saltelli e tanta dolcezza",rgb(245,232,218),rgb(204,178,171),rgb(245,165,181)},
  {"Volpe", "Furba, vivace, avventurosa",rgb(230,113,64),rgb(155,64,44),rgb(255,223,174)},
  {"Panda", "Abbracci morbidi e bamboo",rgb(245,243,231),rgb(50,64,73),rgb(160,210,169)},
  {"Draghetto", "Piccolo, magico, coraggioso",rgb(116,184,149),rgb(63,121,108),rgb(249,208,113)},
  {"Pinguino", "Un buffo esploratore",rgb(66,94,125),rgb(38,63,92),rgb(247,183,67)},
  {"Gufetto", "Sogna stelle e avventure",rgb(178,134,181),rgb(115,82,135),rgb(241,203,233)},
  {"Dinosauro", "Grandi passi, cuore tenero",rgb(133,184,90),rgb(67,130,85),rgb(244,195,96)},
  {"Axolotl", "Sorrisi dal mondo sommerso",rgb(243,161,184),rgb(190,92,141),rgb(250,208,218)}
};
const char* const names[] = {"Pip","Luna","Milo","Nina","Leo","Mia","Kiki","Toto","Coco","Stella","Pepe","Nube","Bobo","Poppy","Mochi","Pixel","Biscotto","Kiwi","Zoe","Nuvola"};
enum Face { HAPPY, OPEN, SLEEPY, SAD, LOVE, SURPRISED };

class Painter {
 public:
  TFT_eSprite& c;
  float ox=120, oy=130, scale=1, squash=1, tilt=0;
  explicit Painter(TFT_eSprite& target): c(target) {}
  int x(float a, float b=0) { return lroundf(ox+(a+b*tilt)*scale); }
  int y(float b) { return lroundf(oy+b*scale*squash); }
  int s(float n) { return fmaxf(1,lroundf(n*scale)); }
  void e(float a,float b,float rx,float ry,uint16_t color) { c.fillEllipse(x(a,b),y(b),s(rx),s(ry*squash),color); }
  void dot(float a,float b,float r,uint16_t color) { e(a,b,r,r,color); }
  void line(float a,float b,float d,float f,uint16_t color) { c.drawLine(x(a,b),y(b),x(d,f),y(f),color); }
  void tri(float a,float b,float d,float f,float g,float h,uint16_t color) { c.fillTriangle(x(a,b),y(b),x(d,f),y(f),x(g,h),y(h),color); }
  void heart(int px,int py,int r,uint16_t color) {
    c.fillCircle(px-r/2,py-r/3,r/2+1,color); c.fillCircle(px+r/2,py-r/3,r/2+1,color);
    c.fillTriangle(px-r,py-r/4,px+r,py-r/4,px,py+r,color);
  }
  void star(int px,int py,int r,uint16_t color) {
    for(int i=0;i<10;++i) {
      float a=-M_PI/2+i*M_PI/5, b=a+M_PI/5;
      float ra=i%2?r*.43f:r, rb=i%2?r:r*.43f;
      c.fillTriangle(px,py,px+cosf(a)*ra,py+sinf(a)*ra,px+cosf(b)*rb,py+sinf(b)*rb,color);
    }
    c.fillTriangle(px,py-r,px-r/3,py+r/3,px+r/3,py+r/3,color);
  }
  void pet(int kind,float px,float py,float zoom,float phase,Face face,int look=0,int stage=0,bool wave=false) {
    if(kind<0 || kind>9) kind=0;
    ox=px; oy=py; scale=zoom;
    const auto& a=species[kind];
    float wag=sinf(phase*4)*8;
    // Every species has its own silhouette, ears, tail and facial details.
    if(kind==0 || kind==3) {
      e(37,25+wag/3,17,25,a.shade); e(42,12+wag/3,13,17,kind==3?CREAM:a.coat);
    }
    if(kind==1) { e(35,26+wag/2,18,8,a.shade); }
    if(kind==5 || kind==8 || kind==9) {
      tri(21,37,65,18+wag,42,48,a.shade); e(35,39,18,10,a.coat);
      if(kind==5) tri(60,23+wag,68,12+wag,70,29+wag,a.accent);
    }
    if(kind==5) {
      tri(-25,2,-59,-17+wag/2,-48,25,a.shade); tri(25,2,59,-17-wag/2,48,25,a.shade);
      tri(-28,4,-51,-9+wag/2,-44,19,a.accent); tri(28,4,51,-9-wag/2,44,19,a.accent);
    }
    if(kind==8) for(int i=0;i<4;++i) tri(25,4+i*10,41,10+i*10,29,17+i*10,a.accent);
    if(kind==9) for(int side=-1;side<=1;side+=2) {
      for(int i=0;i<3;++i) {
        float gy=-29+i*13;
        e(side*42,gy,14,5,a.shade); dot(side*53,gy-4+wag/6,6,a.accent);
      }
    }
    if(kind==7) { e(0,16,37,40,a.coat); }
    else if(kind==6) { e(0,18,31,40,a.coat); }
    else { e(0,25,30,31,a.coat); }
    e(0,28,kind==7?25:21,kind==6?27:22,kind==5||kind==8?a.accent:CREAM);
    if(kind==6 || kind==7) {
      e(-32,19+wag/3,9,25,a.shade); e(32,19-wag/3,9,25,a.shade);
    } else {
      e(-28,28,10,16,kind==4?a.shade:a.coat);
      e(29,wave?5+wag:28,10,16,kind==4?a.shade:a.coat);
    }
    uint16_t foot=(kind==6||kind==7)?a.accent:kind==4?a.shade:a.coat;
    e(-18,53,14,7,foot); e(18,53,14,7,foot);
    if(kind==0||kind==3) {
      tri(-35,-17,-32,-60,-6,-33,a.coat); tri(35,-17,32,-60,6,-33,a.coat);
      tri(-28,-30,-29,-51,-13,-32,a.accent); tri(28,-30,29,-51,13,-32,a.accent);
    }
    if(kind==1) {
      e(-32,-15,15,34+wag/3,a.shade); e(32,-15,15,34-wag/3,a.shade);
    }
    if(kind==2) {
      e(-19,-48,11,34+wag/5,a.coat); e(19,-48,11,34-wag/5,a.coat);
      e(-19,-49,5,24,a.accent); e(19,-49,5,24,a.accent);
    }
    if(kind==4) { dot(-29,-36,16,a.shade); dot(29,-36,16,a.shade); }
    if(kind==5) { tri(-28,-28,-27,-56,-10,-33,a.accent); tri(28,-28,27,-56,10,-33,a.accent); }
    if(kind==7) { tri(-34,-15,-34,-48,-10,-28,a.shade); tri(34,-15,34,-48,10,-28,a.shade); }
    e(0,-10,kind==8?36:38,kind==6?31:32,a.coat);
    if(kind==3) { tri(-33,-8,-5,4,-16,17,CREAM); tri(33,-8,5,4,16,17,CREAM); }
    if(kind==1) { e(16,-12,15,23,a.accent); e(0,9,22,13,CREAM); }
    if(kind==0) { tri(-8,-39,0,-24,7,-39,a.shade); line(-33,-5,-22,0,a.shade); line(33,-5,22,0,a.shade); }
    if(kind==4) { e(-16,-10,12,16,a.shade); e(16,-10,12,16,a.shade); }
    if(kind==6) { e(-15,-6,19,25,CREAM); e(15,-6,19,25,CREAM); }
    if(kind==7) { dot(-16,-11,20,a.accent); dot(16,-11,20,a.accent); }
    if(kind==8) { e(13,5,30,16,a.coat); dot(28,1,2,a.shade); dot(38,2,2,a.shade); }
    if(stage>=1 && kind!=0) { dot(-7,-33,3,a.shade); dot(2,-35,3,a.shade); dot(11,-32,3,a.shade); }
    if(stage>=2) { e(0,17,22,4,a.accent); tri(13,17,23,20,14,33,a.accent); }
    if(face==SLEEPY) {
      for(int side=-1;side<=1;side+=2) { line(side*16-5,-9,side*16+5,-9,INK); line(side*16-5,-8,side*16+5,-8,INK); }
    } else if(face==LOVE) {
      heart(x(-16,-10),y(-10),s(7),rgb(222,91,128)); heart(x(16,-10),y(-10),s(7),rgb(222,91,128));
    } else {
      for(int side=-1;side<=1;side+=2) {
        e(side*16+look,-11,face==SURPRISED?6:4,face==SURPRISED?8:6,INK);
        dot(side*16+look-1,-13,1.5,WHITE);
        if(face==SAD) line(side*16-5,-22,side*16+4,-19,INK);
      }
    }
    if(kind==6||kind==7) tri(-6,0,6,0,0,9,a.accent);
    else {
      if(kind!=8) { e(0,0,4,3,kind==2?rgb(219,130,151):INK); }
      if(face==OPEN||face==SURPRISED) { e(0,10,7,7,INK); e(0,13,4,2,rgb(244,157,178)); }
      else if(face==SAD) { line(-5,12,0,9,INK); line(0,9,5,12,INK); }
      else { line(-6,7,-3,10,INK); line(-3,10,3,10,INK); line(3,10,6,7,INK); }
    }
    if(kind!=4) { e(-27,3,5,3,rgb(242,158,161)); e(27,3,5,3,rgb(242,158,161)); }
    if(kind==0||kind==2) { line(-25,3,-42,0,INK); line(-25,6,-42,9,INK); line(25,3,42,0,INK); line(25,6,42,9,INK); }
    squash=1; tilt=0;
  }
};
}
