import { pet } from "./pets.js";
import { drawPalermo } from "./palermo.js";
if (location.hash.startsWith("#pair="))
  location.replace("game.html" + location.hash);
const species = [
  "Gatto",
  "Cagnolino",
  "Coniglio",
  "Volpe",
  "Panda",
  "Draghetto",
  "Pinguino",
  "Gufetto",
  "Dinosauro",
  "Axolotl",
];
let chosen = 5,
  joy = 85,
  lastCuddle = 0;
const reduced = matchMedia("(prefers-reduced-motion: reduce)").matches;
const grid = document.querySelector("#pet-grid"),
  cards = [];
for (let i = 0; i < 10; i++) {
  const b = document.createElement("button");
  b.className = "friend" + (i === chosen ? " active" : "");
  b.setAttribute("aria-pressed", i === chosen ? "true" : "false");
  const c = document.createElement("canvas");
  c.width = 250;
  c.height = 215;
  c.setAttribute("aria-hidden", "true");
  const label = document.createElement("span");
  label.textContent = species[i];
  b.append(c, label);
  grid.append(b);
  cards.push({ b, c });
  b.onclick = () => {
    chosen = i;
    document.querySelector("#demo-species").textContent =
      species[i] + " · pronto a conoscerti";
    cards.forEach(({ b }, j) => {
      b.classList.toggle("active", j === i);
      b.setAttribute("aria-pressed", j === i ? "true" : "false");
    });
    draw(performance.now());
  };
}
document.querySelector("#demo").onclick = () => {
  joy = Math.min(100, joy + 5);
  lastCuddle = performance.now();
  document.querySelector("#happiness").textContent = joy + "%";
  document.querySelector("#happiness-bar").style.width = joy + "%";
  draw(performance.now());
};
function draw(ms) {
  const t = reduced ? 1 : ms / 1000;
  for (const [{ c }, i] of cards.map((x, i) => [x, i])) {
    const ctx = c.getContext("2d");
    ctx.clearRect(0, 0, c.width, c.height);
    pet(ctx, { species: i }, 125, 126, 0.98, t + i);
  }
  const palermo = document.getElementById("palermo-preview").getContext("2d");
  drawPalermo(palermo, 0, t);
  pet(palermo, { species: chosen }, 240 + (reduced ? 0 : Math.sin(t / 3) * 65), 267, .86, t);
  const hero = document.querySelector("#hero-pet"),
    ctx = hero.getContext("2d");
  ctx.fillStyle = "#d9e9c7";
  ctx.fillRect(0, 0, 640, 620);
  ctx.fillStyle = "#f9e89e";
  ctx.beginPath();
  ctx.arc(510, 105, 55, 0, 7);
  ctx.fill();
  ctx.fillStyle = "#c2d9af";
  ctx.beginPath();
  ctx.ellipse(320, 650, 480, 205, 0, 0, 7);
  ctx.fill();
  pet(ctx, { species: chosen }, 320, 330, 3, t);
  if (performance.now() - lastCuddle < 1600) {
    ctx.fillStyle = "#d46e95";
    ctx.font = "50px system-ui";
    ctx.fillText("♡", 440, 220 - (performance.now() - lastCuddle) / 15);
  }
  for (const id of ["web-pet", "esp-pet"]) {
    const c = document.getElementById(id),
      x = c.getContext("2d");
    x.clearRect(0, 0, c.width, c.height);
    pet(x, { species: chosen }, c.width / 2, 155, 1.15, t);
  }
}
function frame(t) {
  if (!document.hidden) draw(t);
  if (!reduced) requestAnimationFrame(frame);
}
frame(1000);
