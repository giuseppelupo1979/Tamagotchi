#include "../src/Game.h"
#include "../src/Walk.h"
#include <cassert>
#include <cstdio>
int main() {
  for (int style=0;style<6;style++) {
    walk::Session trip;trip.start(100,style);unsigned visited=0;
    assert(!trip.next(8099)&&trip.step==0);
    for (int i=0;i<3;i++) {visited|=1<<trip.place();assert(trip.next(8100+i*8000)==(i==2));}
    assert(visited==7 && trip.finished && !trip.next(50000));
  }
  game::Pet walker;walker.joy=60;
  assert(game::walkPalermo(walker)&&walker.joy==74&&walker.energy==84&&walker.food==80&&walker.clean==93&&walker.care==1);
  walker.energy=14;assert(!game::walkPalermo(walker)&&walker.food==80);
  walker.energy=15;walker.food=9;assert(!game::walkPalermo(walker));
  walker.food=10;walker.health=24;assert(!game::walkPalermo(walker));
  walker.health=25;walker.sleeping=true;assert(!game::walkPalermo(walker));
  walker.sleeping=false;assert(game::walkPalermo(walker)&&walker.energy==9&&walker.food==5);
  walker.alive=false;assert(!game::walkPalermo(walker));
  game::Pet energyPet;
  assert(game::feed(energyPet) && energyPet.energy==94);
  assert(game::wash(energyPet) && energyPet.energy==91);
  assert(game::shareTea(energyPet) && energyPet.energy==94);
  assert(game::play(energyPet,3) && energyPet.energy==86);
  assert(game::wash(energyPet) && energyPet.energy==83);
  assert(game::wash(energyPet) && energyPet.energy==80);
  energyPet.sleeping=true;game::minute(energyPet);assert(energyPet.energy==81);
  game::Pet a, b;
  game::advance(a, 240);
  assert(a.food == 45 && b.food == 85); // Independent pets.
  assert(game::feed(a) && a.food == 67);
  a.sleeping = true;
  auto energy = a.energy;
  game::advance(a, 30);
  assert(a.energy > energy && !game::feed(a));
  game::advance(b, 1440);
  assert(!b.alive && !game::feed(b) && !game::heal(b));
  auto age = b.minutes;
  game::advance(b, UINT32_MAX);
  assert(b.minutes == age);
  b = game::Pet{};
  b.health = 20;
  assert(game::heal(b) && b.health == 45);
  b.food = 0; b.health = 100;
  game::advance(b, 20);
  assert(b.critical == 20 && b.health < 100);
  game::feed(b); game::advance(b, 1);
  assert(b.critical == 0);
  game::Pet c, d;
  game::advance(c, 100);
  for (int i = 0; i < 100; ++i) game::minute(d);
  assert(c.food == d.food && c.health == d.health && c.minutes == d.minutes);
  assert(game::add(99, 22) == 100 && game::add(3, -10) == 0);
  game::Pet school;
  game::advance(school, 8 * 60);
  assert(school.alive && school.food > 0); // A full school day from initial state.
  game::Pet cared;
  for (int day=0; day<7; ++day) {
    for (int hour=0; hour<24; ++hour) {
      cared.sleeping = hour < 8;
      if (!cared.sleeping) {
        while (game::feed(cared)) {}
        game::wash(cared);
        if (hour == 10 || hour == 18) game::play(cared, 10);
      }
      game::advance(cared,60);
      assert(cared.alive && game::valid(cared));
    }
  }
  assert(game::stage(cared) == 2 && cared.minutes == 7*24*60);
  puts("OK: independent pets, care, sleep, illness, death, catch-up and bounds");
}
