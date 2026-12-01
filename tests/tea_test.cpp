#include "../src/Tea.h"
#include "../src/Game.h"
#include <cassert>
#include <cstdio>

void ritual(uint32_t start) {
  tea::Session s; s.start(start,3);
  assert(!s.update(start+90000)); // Waiting never skips an interaction.
  s.act(start); s.act(start+1000);
  assert(s.actionAt==start && !s.update(start+2599));
  assert(!s.update(start+2600) && s.step==tea::COOL_READY);
  s.act(start+3000);
  assert(!s.update(start+5399) && s.busy());
  assert(!s.update(start+5400) && s.step==tea::TOAST_READY);
  s.act(start+6000);
  assert(!s.update(start+9199));
  assert(s.update(start+9200) && s.step==tea::FINISHED);
  assert(!s.update(start+10000));
  s.act(start+11000);
  assert(!s.update(start+14200) && s.step==tea::FINISHED);
  s.start(start+15000,1);
  assert(!s.rewarded && s.step==tea::READY && s.variation==1);
}
int main() {
  ritual(1000); ritual(UINT32_MAX-4000); // millis() rollover during the ritual.
  game::Pet p,other;
  p.joy=97; auto food=p.food;
  assert(game::shareTea(p) && p.joy==100 && p.care==1 && p.food==food);
  assert(other.joy==85 && other.care==0);
  p.sleeping=true; assert(!game::shareTea(p) && p.care==1);
  p.sleeping=false; p.alive=false; assert(!game::shareTea(p) && p.care==1);
  puts("OK: tea timing, repeated taps, reward once, rollover, reset and pet guards");
}
