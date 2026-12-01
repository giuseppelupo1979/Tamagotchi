#pragma once
#include <stdint.h>
namespace walk {
// Three visited places; a double tap or early return never awards care.
struct Session {
  uint8_t step=0, variation=0;
  uint32_t actionAt=0;
  bool finished=false;
  void start(uint32_t now,uint8_t style) { step=0; variation=style%6; actionAt=now; finished=false; }
  uint8_t place() const { return (variation%3+step*(variation<3?1:2))%3; }
  bool ready(uint32_t now) const { return !finished && uint32_t(now-actionAt)>=8000; }
  bool next(uint32_t now) {
    if(!ready(now)) return false;
    if(step==2) { finished=true; return true; }
    ++step; actionAt=now; return false;
  }
};
}
