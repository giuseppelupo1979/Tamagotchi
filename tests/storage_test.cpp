#include "../src/Storage.h"
#include <cassert>
#include <cstdio>

int main() {
  storage::LegacyV3 v3;v3.species[0]=8;v3.names[0]=8;v3.pets[0].food=57;v3.minuteRemainder=12345;v3.sequence=88;
  storage::seal(v3);assert(storage::valid(v3));auto migrated=storage::migrate(v3);
  assert(storage::valid(migrated)&&migrated.pets[0].food==57&&migrated.minuteRemainder==12345&&migrated.sequence==88);
  migrated.lastCommand=123;migrated.lastResult=2;migrated.vacation=true;storage::seal(migrated);assert(storage::valid(migrated));
  auto generation=migrated.generation[0];storage::resetProfile(migrated,0);storage::seal(migrated);
  assert(storage::valid(migrated)&&migrated.generation[0]==generation+1&&migrated.lastCommand==123&&migrated.vacation);

  storage::LegacyV2 old;
  old.species[0]=9; old.names[0]=14; old.species[1]=3; old.names[1]=1;
  old.pets[0].minutes=321; old.pets[0].food=43; old.pets[1].sleeping=true;
  old.epoch=1700000000; storage::seal(old);
  assert(storage::valid(old));
  auto a=storage::migrate(old);
  assert(storage::valid(a));
  assert(a.species[0]==9&&a.names[0]==14&&a.pets[0].minutes==321&&a.pets[0].food==43);
  // An arbitrarily old wall clock is intentionally not used on resume.
  assert(a.pets[1].sleeping&&a.pets[1].minutes==old.pets[1].minutes);
  a.selected=1; a.minuteRemainder=42300; a.nameChoices[1]=12; storage::seal(a);
  auto b=a; b.sequence=1; b.pets[0].food=65; storage::seal(b);
  assert(storage::newest(a,true,b,true)==1);
  b.pets[0].food=99; // Simulate damaged or interrupted latest record.
  assert(!storage::valid(b));
  assert(storage::newest(a,storage::valid(a),b,storage::valid(b))==0);
  assert(storage::newest(a,false,b,false)==-1);
  auto second=a.pets[1];
  storage::resetProfile(a,0); storage::seal(a);
  assert(storage::valid(a)&&a.species[0]==255&&a.names[0]==255&&a.pets[0].minutes==0);
  assert(a.selected==1&&a.species[1]==3&&a.names[1]==1);
  assert(memcmp(&second,&a.pets[1],sizeof(second))==0);
  assert(a.minuteRemainder==42300&&a.nameChoices[1]==12);
  b=a; b.selected=2; storage::seal(b); assert(!storage::valid(b));
  b=a; b.minuteRemainder=60000; storage::seal(b); assert(!storage::valid(b));
  assert(storage::newer(0,UINT32_MAX)&&!storage::newer(UINT32_MAX,0));
  puts("OK: v2 migration, saved choices, paused time, isolated restart, corrupt-copy recovery, sequence wrap");
}
