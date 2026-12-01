#pragma once
#include "Game.h"
#include <stddef.h>
#include <string.h>

namespace storage {
constexpr uint8_t UNSET=255;
// Kept byte-compatible with the installed v2 firmware for migration.
struct LegacyV2 {
  uint32_t magic=0x54414D32, epoch=0;
  game::Pet pets[2];
  uint8_t species[2]={UNSET,UNSET}, names[2]={UNSET,UNSET};
  uint32_t checksum=0;
};
struct LegacyV3 {
  uint32_t magic=0x54414D33, sequence=0;
  game::Pet pets[2];
  uint8_t species[2]={UNSET,UNSET}, names[2]={UNSET,UNSET};
  uint8_t selected=0, candidates[2]={0,3}, namePages[2]={0,0};
  int8_t nameChoices[2]={-1,-1};
  uint32_t minuteRemainder=0;
  uint32_t checksum=0;
};
struct State {
  uint32_t magic=0x54414D34, sequence=0;
  game::Pet pets[2];
  uint8_t species[2]={UNSET,UNSET}, names[2]={UNSET,UNSET};
  uint8_t selected=0, candidates[2]={0,3}, namePages[2]={0,0};
  int8_t nameChoices[2]={-1,-1};
  uint32_t minuteRemainder=0;
  uint32_t generation[2]={1,1}, lastCommand=0;
  uint8_t lastResult=0;
  bool vacation=false;
  uint32_t checksum=0;
};
inline uint32_t hash(const void* input,size_t count) {
  const auto* bytes=static_cast<const uint8_t*>(input);
  uint32_t result=2166136261UL;
  for(size_t i=0;i<count;++i) result=(result^bytes[i])*16777619UL;
  return result;
}
template<class T> inline void seal(T& value) { value.checksum=hash(&value,offsetof(T,checksum)); }
template<class T> inline bool intact(const T& value) { return value.checksum==hash(&value,offsetof(T,checksum)); }
template<class T> inline bool validPets(const T& s) {
  for(int i=0;i<2;++i) {
    if(!game::valid(s.pets[i]) || (s.species[i]>=10&&s.species[i]!=UNSET) ||
       (s.names[i]>=20&&s.names[i]!=UNSET) || (s.names[i]!=UNSET&&s.species[i]==UNSET)) return false;
  }
  return true;
}
inline bool valid(const State& s) {
  if(s.magic!=0x54414D34||!intact(s)||!validPets(s)||s.selected>1||s.minuteRemainder>=60000||s.lastResult>5) return false;
  for(int i=0;i<2;++i)
    if(s.candidates[i]>=10||s.namePages[i]>=5||s.nameChoices[i]<-1||s.nameChoices[i]>=20) return false;
  return true;
}
inline bool valid(const LegacyV2& s) { return s.magic==0x54414D32&&intact(s)&&validPets(s); }
inline bool valid(const LegacyV3& s) {
  if(s.magic!=0x54414D33||!intact(s)||!validPets(s)||s.selected>1||s.minuteRemainder>=60000)return false;
  for(int i=0;i<2;++i)if(s.candidates[i]>=10||s.namePages[i]>=5||s.nameChoices[i]<-1||s.nameChoices[i]>=20)return false;
  return true;
}
inline State migrate(const LegacyV3& old) {
  State s; s.sequence=old.sequence; s.selected=old.selected; s.minuteRemainder=old.minuteRemainder;
  for(int i=0;i<2;++i) { s.pets[i]=old.pets[i]; s.species[i]=old.species[i]; s.names[i]=old.names[i];
    s.candidates[i]=old.candidates[i];s.namePages[i]=old.namePages[i];s.nameChoices[i]=old.nameChoices[i]; }
  seal(s);return s;
}
inline bool newer(uint32_t a,uint32_t b) { return int32_t(a-b)>0; }
inline int newest(const State& a,bool aOK,const State& b,bool bOK) {
  if(!aOK) return bOK?1:-1;
  if(!bOK) return 0;
  return newer(b.sequence,a.sequence)?1:0;
}
inline State migrate(const LegacyV2& old) {
  State result;
  for(int i=0;i<2;++i) {
    result.pets[i]=old.pets[i]; result.species[i]=old.species[i]; result.names[i]=old.names[i];
    if(old.species[i]<10) result.candidates[i]=old.species[i];
  }
  seal(result); return result;
}
inline void resetProfile(State& s,int i) {
  if(i<0||i>1) return;
  ++s.generation[i];
  s.pets[i]=game::Pet{}; s.species[i]=s.names[i]=UNSET;
  s.candidates[i]=i?3:0; s.namePages[i]=0; s.nameChoices[i]=-1;
}
}
