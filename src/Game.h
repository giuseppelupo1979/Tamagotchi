#pragma once
#include <stdint.h>

namespace game {
struct Pet {
  uint32_t minutes = 0;
  uint16_t care = 0;
  uint16_t critical = 0;
  uint8_t food = 85, joy = 85, clean = 95, energy = 90, health = 100;
  bool sleeping = false, alive = true;
};
inline uint8_t add(uint8_t n, int delta) {
  int v = int(n) + delta;
  return v < 0 ? 0 : (v > 100 ? 100 : v);
}
inline bool valid(const Pet& p) {
  return p.food <= 100 && p.joy <= 100 && p.clean <= 100 &&
    p.energy <= 100 && p.health <= 100 && p.critical <= 180;
}
inline int stage(const Pet& p) { return p.minutes < 1440 ? 0 : p.minutes < 4320 ? 1 : 2; }
inline void minute(Pet& p) {
  if (!p.alive) return;
  ++p.minutes;
  if (p.minutes % (p.sleeping ? 18 : 6) == 0) p.food = add(p.food, -1);
  if (p.minutes % (p.sleeping ? 30 : 10) == 0) p.joy = add(p.joy, -1);
  if (p.minutes % 12 == 0) p.clean = add(p.clean, -1);
  if (p.sleeping) p.energy = add(p.energy, 1);
  else if (p.minutes % 12 == 0) p.energy = add(p.energy, -1);
  bool danger = p.food == 0 || p.clean == 0 || p.energy == 0;
  if (danger) {
    if (p.critical < 180) ++p.critical;
    if (p.minutes % 3 == 0) p.health = add(p.health, -2);
  } else {
    p.critical = 0;
    if (p.food > 30 && p.clean > 30 && p.energy > 20 && p.minutes % 10 == 0)
      p.health = add(p.health, 1);
  }
  if (p.health == 0 || p.critical >= 180) { p.alive = false; p.sleeping = false; }
}
inline void advance(Pet& p, uint32_t minutes) {
  // No living pet can survive 30 unattended days; bound corrupt/future timestamps.
  if (minutes > 43200) minutes = 43200;
  for (uint32_t i = 0; i < minutes && p.alive; ++i) minute(p);
}
inline bool feed(Pet& p) {
  if (!p.alive || p.sleeping || p.food > 90) return false;
  p.food = add(p.food, 22); p.clean = add(p.clean, -3); p.energy = add(p.energy, 4); ++p.care; return true;
}
inline bool wash(Pet& p) {
  if (!p.alive || p.sleeping) return false;
  p.clean = 100; p.energy = add(p.energy, -3); ++p.care; return true;
}
inline bool shareTea(Pet& p) {
  if (!p.alive || p.sleeping) return false;
  p.joy = add(p.joy, 8); p.energy = add(p.energy, 3); ++p.care; return true;
}
inline bool walkPalermo(Pet& p) {
  if (!p.alive || p.sleeping || p.energy < 15 || p.food < 10 || p.health < 25) return false;
  p.joy = add(p.joy, 14); p.energy = add(p.energy, -6);
  p.food = add(p.food, -5); p.clean = add(p.clean, -2);
  if (p.care < 65535) ++p.care;
  return true;
}
inline bool heal(Pet& p) {
  if (!p.alive || p.sleeping || p.health >= 75) return false;
  p.health = add(p.health, 25); ++p.care; return true;
}
inline bool play(Pet& p, uint8_t score) {
  if (!p.alive || p.sleeping || p.energy < 15) return false;
  p.joy = add(p.joy, score * 4); p.energy = add(p.energy, -8);
  p.food = add(p.food, -3); if (score) ++p.care; return true;
}
}
