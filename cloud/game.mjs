// Same rules as src/Game.h. Server time is authoritative for online games.
export const freshPet = () => ({
  species: 255,
  name: 255,
  generation: 1,
  minutes: 0,
  care: 0,
  critical: 0,
  food: 85,
  joy: 85,
  clean: 95,
  energy: 90,
  health: 100,
  sleeping: false,
  alive: true,
  busy: false,
});
export const freshState = () => ({
  version: "5.1.1",
  revision: 1,
  vacation: false,
  pets: [freshPet(), freshPet()],
});
const add = (n, d) => Math.max(0, Math.min(100, n + d));
export function advance(state, minutes) {
  if (state.vacation) return;
  for (const p of state.pets) {
    if (p.species === 255) continue;
    for (let n = 0; n < Math.min(minutes, 43200) && p.alive; n++) {
      p.minutes++;
      if (p.minutes % (p.sleeping ? 18 : 6) === 0) p.food = add(p.food, -1);
      if (p.minutes % (p.sleeping ? 30 : 10) === 0) p.joy = add(p.joy, -1);
      if (p.minutes % 12 === 0) p.clean = add(p.clean, -1);
      if (p.sleeping) p.energy = add(p.energy, 1);
      else if (p.minutes % 12 === 0) p.energy = add(p.energy, -1);
      if (!p.food || !p.clean || !p.energy) {
        p.critical = Math.min(180, p.critical + 1);
        if (p.minutes % 3 === 0) p.health = add(p.health, -2);
      } else {
        p.critical = 0;
        if (
          p.food > 30 &&
          p.clean > 30 &&
          p.energy > 20 &&
          p.minutes % 10 === 0
        )
          p.health = add(p.health, 1);
      }
      if (!p.health || p.critical >= 180) {
        p.alive = false;
        p.sleeping = false;
      }
    }
  }
}
export function act(state, b) {
  const p = state.pets[b.pet || 0];
  if (b.action === "vacation") {
    state.vacation = b.value;
    return;
  }
  if (b.action === "restore") {
    const restored = structuredClone(b.state);
    restored.pets.forEach(
      (p, i) => (p.generation = state.pets[i].generation + 1),
    );
    Object.assign(state, restored);
    return;
  }
  if (b.action === "reset") {
    state.pets[b.pet] = { ...freshPet(), generation: p.generation + 1 };
    return;
  }
  if (b.action === "ota")
    throw Error(
      "Per i dispositivi collegati a un account installa il firmware via USB seguendo la guida",
    );
  if (state.vacation) throw Error("Riprendi la partita dalla pausa vacanze");
  if (b.action === "adopt") {
    if (p.species !== 255) throw Error("Ricomincia prima con questo cucciolo");
    if (
      !Number.isInteger(b.species) ||
      b.species < 0 ||
      b.species > 9 ||
      !Number.isInteger(b.name) ||
      b.name < 0 ||
      b.name > 19
    )
      throw Error("Scegli cucciolo e nome");
    Object.assign(p, freshPet(), {
      species: b.species,
      name: b.name,
      generation: p.generation + 1,
    });
    return;
  }
  if (p.species === 255 || !p.alive) throw Error("Adotta un nuovo cucciolo");
  if (b.action === "sleep") {
    p.sleeping = b.value;
    return;
  }
  if (p.sleeping) throw Error("Sveglia prima il cucciolo");
  if (b.action === "feed") {
    if (p.food > 90) throw Error("Il cucciolo è già sazio");
    p.food = add(p.food, 22);
    p.energy = add(p.energy, 4);
    p.clean = add(p.clean, -3);
    p.care++;
  } else if (b.action === "wash") {
    p.clean = 100;
    p.energy = add(p.energy, -3);
    p.care++;
  } else if (b.action === "heal") {
    if (p.health >= 75) throw Error("Il cucciolo sta bene");
    p.health = add(p.health, 25);
    p.care++;
  } else if (b.action === "tea") {
    p.joy = add(p.joy, 8);
    p.energy = add(p.energy, 3);
    p.care++;
  } else if (b.action === "palermo") {
    if (p.energy < 15 || p.food < 10 || p.health < 25)
      throw Error("Prima di uscire servono riposo, pappa e un po’ di salute");
    p.joy = add(p.joy, 14);
    p.energy = add(p.energy, -6);
    p.food = add(p.food, -5);
    p.clean = add(p.clean, -2);
    p.care++;
  } else if (b.action === "play") {
    if (p.energy < 15) throw Error("Serve un po’ di riposo");
    p.joy = add(p.joy, b.score * 4);
    p.energy = add(p.energy, -8);
    p.food = add(p.food, -3);
    if (b.score) p.care++;
  } else if (b.action !== "cuddle") throw Error("Azione non valida");
  p.care = Math.min(65535, p.care);
}
