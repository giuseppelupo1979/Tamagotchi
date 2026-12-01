#pragma once
#include <stdint.h>

namespace tea {
enum Step { READY, POURING, COOL_READY, COOLING, TOAST_READY, TOASTING, FINISHED };
struct Session {
  Step step=READY;
  uint32_t started=0, actionAt=0;
  uint8_t variation=0;
  bool rewarded=false;
  void start(uint32_t now,uint8_t style) {
    step=READY; started=actionAt=now; variation=style%4; rewarded=false;
  }
  bool busy() const { return step==POURING||step==COOLING||step==TOASTING; }
  void act(uint32_t now) {
    if(step==READY) step=POURING;
    else if(step==COOL_READY) step=COOLING;
    else if(step==TOAST_READY||step==FINISHED) step=TOASTING;
    else return;
    actionAt=now;
  }
  // Only the first completed toast earns affection, even after extra sips.
  bool update(uint32_t now) {
    uint32_t elapsed=now-actionAt;
    if(step==POURING&&elapsed>=2600) step=COOL_READY;
    else if(step==COOLING&&elapsed>=2400) step=TOAST_READY;
    else if(step==TOASTING&&elapsed>=3200) {
      step=FINISHED;
      if(!rewarded) { rewarded=true; return true; }
    }
    return false;
  }
};
}
