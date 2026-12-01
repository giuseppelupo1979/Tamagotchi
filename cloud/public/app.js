import { pet } from "./pets.js";
import { drawPalermo, places, moments } from "./palermo.js";
let lastWalkVariation = -1;
const $ = (id) => document.getElementById(id),
  names = [
    "Pip",
    "Luna",
    "Milo",
    "Nina",
    "Leo",
    "Mia",
    "Kiki",
    "Toto",
    "Coco",
    "Stella",
    "Pepe",
    "Nube",
    "Bobo",
    "Poppy",
    "Mochi",
    "Pixel",
    "Biscotto",
    "Kiwi",
    "Zoe",
    "Nuvola",
  ],
  species = [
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
let reaction = null;
let me,
  state,
  selected = 0,
  online = false,
  active = null,
  pending = false,
  pairCode = new URLSearchParams(location.hash.slice(1)).get("pair");
if (pairCode) history.replaceState(null, "", location.pathname);
const api = async (url, method = "GET", body) => {
  const r = await fetch("api" + url, {
    method,
    credentials: "same-origin",
    headers: body ? { "Content-Type": "application/json" } : {},
    body: body ? JSON.stringify(body) : undefined,
  });
  const x = await r.json();
  if (!r.ok)
    throw Object.assign(Error(x.error || "Richiesta non riuscita"), {
      status: r.status,
    });
  return x;
};
function toast(message) {
  $("toast").textContent = message;
  $("toast").style.display = "block";
  clearTimeout(toast.timer);
  toast.timer = setTimeout(() => ($("toast").style.display = "none"), 5000);
}
async function refresh() {
  if (pairCode) return;
  try {
    if (!me || !me.approved) {
      me = await api("/me");
      if (!me.approved) {
        $("pairStatus").textContent =
          "Sul dispositivo premi “Conferma questo telefono”.";
        return;
      }
      init();
    }
    const x = await api("/state");
    state = x.state;
    online = x.online;
    $("welcome").hidden = true;
    $("game").hidden = false;
    render(x.seen);
  } catch (e) {
    online = false;
    if (e.status === 401) {
      me = null;
      $("welcome").hidden = false;
      $("game").hidden = true;
    } else {
      $("online").textContent = "Connessione interrotta";
      document.querySelector(".connection").classList.add("off");
    }
    disable();
  }
}
function init() {
  selected = me.role === -1 ? 0 : me.role;
  $("parent").hidden = me.role !== -1;
  const p = me.prefs;
  $("notifyEnabled").checked = !!p.enabled;
  for (const [id, fallback] of [
    ["threshold", 20],
    ["quietStart", 22],
    ["quietEnd", 8],
  ])
    $(id).value = p[id] ?? fallback;
  if (me.role === -1) admin();
  $("accountSettings").hidden = !me.account;
  $("ota").hidden = me.mode === "cloud";
  if (me.account) loadAccount();
}
function disable() {
  document
    .querySelectorAll("#actions button,.minigames button")
    .forEach(
      (b) =>
        (b.disabled =
          !online ||
          pending ||
          !state ||
          state.vacation ||
          !state.pets[selected]?.alive ||
          state.pets[selected]?.species === 255),
    );
}
function render(seen) {
  if (!state) return;
  document.body.classList.toggle("paused", state.vacation);
  $("online").textContent = online
    ? me.mode === "cloud"
      ? "● Partita online · salvata"
      : "● Collegato"
    : "○ Non raggiungibile";
  document.querySelector(".connection").classList.toggle("off", !online);
  $("updated").textContent =
    "Aggiornato " +
    new Date(seen).toLocaleTimeString("it-IT", {
      hour: "2-digit",
      minute: "2-digit",
    });
  $("profiles").replaceChildren();
  state.pets.forEach((p, i) => {
    if (!p) return;
    $("adoption").hidden = !(me.mode === "cloud" && p.species === 255);
    document.querySelector(".petcard").hidden =
      p.species === 255 && me.mode === "cloud";
    $("adoptSubmit").disabled = state.vacation || pending;
    const b = document.createElement("button");
    b.textContent = names[p.name] || `Cucciolo ${i + 1}`;
    b.className = i === selected ? "selected" : "";
    b.onclick = () => {
      selected = i;
      render(seen);
    };
    $("profiles").append(b);
  });
  const p = state.pets[selected];
  if (!p) return;
  $("adoption").hidden = !(me.mode === "cloud" && p.species === 255);
  document.querySelector(".petcard").hidden =
    p.species === 255 && me.mode === "cloud";
  $("adoptSubmit").disabled = state.vacation || pending;
  $("petname").textContent = names[p.name] || "Nuovo amico";
  $("species").textContent =
    species[p.species] || "Da adottare sul dispositivo";
  $("age").textContent = Math.floor(p.minutes / 60) + " ore insieme";
  $("sleep").textContent = p.sleeping ? "☀️ Sveglia" : "🌙 Nanna";
  $("mood").textContent = state.vacation
    ? "In pausa vacanze. Nessun bisogno diminuisce."
    : !p.alive
      ? "Il suo ricordo resta. Puoi adottare un nuovo amico."
      : p.sleeping
        ? "Ssshh… sta riposando."
        : p.busy
          ? "Sta facendo qualcosa sul dispositivo."
          : !online
            ? "Questa è l’ultima situazione ricevuta."
            : "Un piccolo gesto, anche da lontano.";
  $("stats").replaceChildren();
  for (const [k, label] of [
    ["food", "Pappa"],
    ["joy", "Felicità"],
    ["clean", "Pulizia"],
    ["energy", "Energia"],
    ["health", "Salute"],
  ]) {
    const l = document.createElement("label");
    l.textContent = `${label} · ${p[k]}`;
    const meter = document.createElement("meter");
    meter.min = 0;
    meter.max = 100;
    meter.value = p[k];
    l.append(meter);
    $("stats").append(l);
  }
  $("vacation").textContent = state.vacation
    ? "Riprendi la partita"
    : "Attiva pausa vacanze";
  $("firmware").textContent =
    (me.mode === "cloud"
      ? "Partita online · versione "
      : "Versione sul dispositivo: ") +
    state.version +
    " · " +
    (state.otaStatus || "");
  disable();
}
async function waitCommand(id) {
  const beforeEnergy = state?.pets[selected]?.energy;
  for (let n = 0; n < 16; n++) {
    if (me.mode !== "cloud" || n > 0)
      await new Promise((r) => setTimeout(r, 1800));
    const x = await api("/commands/" + id);
    if (x.status !== "pending") {
      await refresh();
      if (x.status === "done" && x.result === "ok") {
        const energy = state?.pets[selected]?.energy;
        toast(
          energy !== beforeEnergy
            ? `Salvato · Energia ${beforeEnergy} → ${energy} (${energy > beforeEnergy ? "+" : ""}${energy - beforeEnergy})`
            : me.mode === "cloud"
              ? "Fatto. La tua partita è salvata ♡"
              : "Fatto e salvato sul dispositivo",
        );
        return true;
      }
      throw Error(x.result || "Richiesta scaduta");
    }
  }
  throw Error("Conferma non ricevuta. Controlla lo stato prima di riprovare.");
}
async function command(action, extra = {}) {
  if (pending) return;
  pending = true;
  disable();
  try {
    toast(me.mode === "cloud" ? "Un momento…" : "Invio al dispositivo…");
    const x = await api("/command", "POST", {
      action,
      pet: selected,
      ...extra,
    });
    if (await waitCommand(x.id)) {
      if (action === "ota")
        toast(
          "Aggiornamento avviato: attendi il riavvio e controlla la versione.",
        );
      reaction = {
        action,
        start: performance.now(),
        variant: Math.floor(Math.random() * 3),
      };
    }
  } catch (e) {
    toast(e.message);
  } finally {
    pending = false;
    disable();
  }
}
addEventListener("hashchange", () => {
  const code = new URLSearchParams(location.hash.slice(1)).get("pair");
  if (code) {
    pairCode = code;
    history.replaceState(null, "", location.pathname);
    $("pairform").hidden = false;
    $("accountWelcome").hidden = true;
    $("welcome").hidden = false;
    $("game").hidden = true;
  }
});
$("pairform").hidden = !pairCode;
$("accountWelcome").hidden = !!pairCode;
$("pairform").onsubmit = async (e) => {
  e.preventDefault();
  try {
    await api("/pair", "POST", { code: pairCode, label: $("phoneName").value });
    pairCode = null;
    me = null;
    $("pairform").hidden = true;
    await refresh();
  } catch (e) {
    toast(e.message);
  }
};
document
  .querySelectorAll("[data-action]")
  .forEach(
    (b) =>
      (b.onclick = () =>
        command(
          b.dataset.action,
          b.dataset.action === "sleep"
            ? { value: !state.pets[selected].sleeping }
            : {},
        )),
  );
$("vacation").onclick = () => command("vacation", { value: !state.vacation });
$("reset").onclick = () => {
  if (
    confirm(
      "Ricominciare da zero SOLO con " +
        (names[state.pets[selected].name] || "questo cucciolo") +
        (me.mode === "cloud"
          ? "? Potrai scegliere un nuovo amico qui."
          : "? La nuova adozione si farà sul dispositivo."),
    )
  )
    command("reset", { confirm: true });
};
$("ota").onclick = () => {
  if (
    confirm(
      "Controllare e installare il firmware disponibile? Lascia il dispositivo alimentato.",
    )
  )
    command("ota", { confirm: true });
};
async function admin() {
  try {
    const [family, backups] = await Promise.all([
      api("/family"),
      api("/backups"),
    ]);
    $("family").replaceChildren();
    for (const member of family) {
      const div = document.createElement("div");
      div.className = "member";
      const label = document.createElement("span");
      label.textContent =
        member.label +
        " · " +
        (member.role < 0 ? "genitore" : "cucciolo " + (member.role + 1)) +
        (member.approved ? "" : " · da confermare");
      const b = document.createElement("button");
      b.textContent = "Revoca";
      b.onclick = async () => {
        if (confirm("Revocare questo accesso?")) {
          await api("/family/" + member.id, "DELETE");
          await admin();
          await refresh();
        }
      };
      div.append(label, b);
      $("family").append(div);
    }
    $("backups").replaceChildren();
    for (const b of backups) {
      const o = document.createElement("option");
      o.value = b.id;
      o.textContent = new Date(b.created).toLocaleString("it-IT");
      $("backups").append(o);
    }
  } catch (e) {
    toast(e.message);
  }
}
$("backup").onclick = async () => {
  try {
    await api("/backups", "POST", {});
    await admin();
    toast("Copia salvata sul server");
  } catch (e) {
    toast(e.message);
  }
};
$("download").onclick = () => {
  if ($("backups").value) location.href = "api/backups/" + $("backups").value;
};
$("restore").onclick = () => {
  if (
    $("backups").value &&
    confirm(
      "Ripristinare entrambi i cuccioli da questa copia? I progressi successivi saranno sostituiti.",
    )
  )
    command("restore", { backup: Number($("backups").value), confirm: true });
};
$("import").onchange = async (e) => {
  const file = e.target.files[0];
  if (!file) return;
  try {
    if (file.size > 20000) throw Error("File troppo grande");
    const b = JSON.parse(await file.text());
    await api("/backups/import", "POST", b);
    await admin();
    toast("Backup importato. Selezionalo per ripristinarlo.");
  } catch (e) {
    toast(e.message);
  }
  e.target.value = "";
};
$("logout").onclick = async () => {
  await api("/logout", "POST", {});
  location.reload();
};
$("prefs").onsubmit = async (e) => {
  e.preventDefault();
  try {
    await api("/prefs", "POST", {
      enabled: $("notifyEnabled").checked,
      threshold: Number($("threshold").value),
      quietStart: Number($("quietStart").value),
      quietEnd: Number($("quietEnd").value),
    });
    toast("Preferenze salvate");
  } catch (e) {
    toast(e.message);
  }
};
$("push").onclick = async () => {
  try {
    if (!("serviceWorker" in navigator) || !("PushManager" in window))
      throw Error(
        "Apri la pagina dalla schermata Home o usa un browser con notifiche web.",
      );
    const reg = await navigator.serviceWorker.register("sw.js", {
      scope: "/tamagotchi/",
    });
    await navigator.serviceWorker.ready;
    const permission = await Notification.requestPermission();
    if (permission !== "granted")
      throw Error("Le notifiche non sono state autorizzate");
    const key = Uint8Array.from(
      atob(me.vapid.replace(/-/g, "+").replace(/_/g, "/")),
      (c) => c.charCodeAt(0),
    );
    const sub =
      (await reg.pushManager.getSubscription()) ||
      (await reg.pushManager.subscribe({
        userVisibleOnly: true,
        applicationServerKey: key,
      }));
    await api("/push", "POST", sub.toJSON());
    $("notifyEnabled").checked = true;
    $("prefs").requestSubmit();
    toast("Notifiche attive su questo telefono");
  } catch (e) {
    toast(e.message);
  }
};
function landscape(ctx, t, dawn = false) {
  const g = ctx.createLinearGradient(0, 0, 0, 330);
  g.addColorStop(0, dawn ? "#b5a5be" : "#d6e9df");
  g.addColorStop(1, dawn ? "#ffd4a3" : "#e5edd4");
  ctx.fillStyle = g;
  ctx.fillRect(0, 0, 480, 360);
  ctx.fillStyle = "#ffe2a3";
  ctx.beginPath();
  ctx.arc(380, dawn ? 180 - Math.min(t * 3, 100) : 65, 32, 0, 7);
  ctx.fill();
  ctx.fillStyle = "#abc2a4";
  ctx.beginPath();
  ctx.ellipse(100, 350, 360, 110, 0, 0, 7);
  ctx.fill();
  if (dawn) {
    ctx.strokeStyle = "#667181";
    ctx.lineWidth = 6;
    ctx.beginPath();
    ctx.moveTo(0, 215);
    ctx.lineTo(480, 215);
    for (let x = 10; x < 480; x += 45) {
      ctx.moveTo(x, 215);
      ctx.lineTo(x, 310);
    }
    ctx.stroke();
    ctx.fillStyle = "#c29174";
    ctx.fillRect(0, 310, 480, 50);
  }
}
const ctx = $("pet").getContext("2d");
function draw(t) {
  t /= 1000;
  landscape(ctx, t);
  pet(ctx, state?.pets[selected], 240, 180, 1.6, t);
  if (reaction) {
    const age = (performance.now() - reaction.start) / 1000;
    if (age > 4) reaction = null;
    else {
      ctx.textAlign = "center";
      ctx.font = "32px system-ui";
      const glyph =
        reaction.action === "feed"
          ? ["🍎", "🥕", "🍓"][reaction.variant]
          : reaction.action === "wash"
            ? "🫧"
            : reaction.action === "heal"
              ? "✚"
              : reaction.action === "sleep"
                ? "✦"
                : "♡";
      ctx.fillStyle = ["#e28aa3", "#287775", "#eab94c"][reaction.variant];
      for (let n = 0; n < 7; n++)
        ctx.fillText(
          glyph,
          80 + n * 53 + Math.sin(age * 3 + n) * 14,
          280 - ((age * 60 + n * 28) % 240),
        );
    }
  }
  if (state?.vacation) {
    ctx.fillStyle = "#fff8";
    ctx.fillRect(0, 0, 480, 330);
    ctx.fillStyle = "#4d616a";
    ctx.font = "22px system-ui";
    ctx.textAlign = "center";
    ctx.fillText("In vacanza insieme", 240, 165);
  }
  requestAnimationFrame(draw);
}
requestAnimationFrame(draw);
async function start(kind) {
  if (!online || active) return;
  try {
    const x = await api("/activity/start", "POST", { pet: selected, kind });
    let walkVariation = Math.floor(Math.random() * 5);
    if (walkVariation >= lastWalkVariation) walkVariation++;
    lastWalkVariation = walkVariation;
    active = {
      walkVariation,
      id: x.id,
      kind,
      start: performance.now(),
      score: 0,
      pet: state.pets[selected],
      target: { x: 240, y: 150 },
      step: 0,
      actionAt: performance.now(),
      jump: 0,
      obstacle: 480,
      hit: false,
      last: performance.now(),
    };
    $("activityTitle").textContent = {
      tea: "Tè all’alba",
      palermo: "Una passeggiata a Palermo",
      stars: "Stelle al volo",
      bubbles: "Scoppia le bolle",
      jump: "Salta, piccolo!",
    }[kind];
    $("activity").showModal();
    $("activityAction").hidden = !["tea", "palermo"].includes(kind);
    $("walkPlace").hidden = kind !== "palermo";
    $("activityAction").disabled = false;
    $("activityAction").textContent = kind === "palermo" ? "Passeggiamo…" : "Versa il tè";
    requestAnimationFrame(activityFrame);
  } catch (e) {
    toast(e.message);
  }
}
$("tea").onclick = () => start("tea");
$("palermo").onclick = () => start("palermo");
document
  .querySelectorAll("[data-game]")
  .forEach((b) => (b.onclick = () => start(b.dataset.game)));
function cancelActivity() {
  if (active && !active.finishing)
    api("/activity/cancel", "POST", { id: active.id }).catch(() => {});
  active = null;
}
$("activityClose").onclick = () => {
  cancelActivity();
  $("activity").close();
};
$("activity").addEventListener("cancel", cancelActivity);
async function finish() {
  const a = active;
  if (!a || a.finishing) return;
  a.finishing = true;
  try {
    const x = await api("/activity/finish", "POST", {
      id: a.id,
      score: a.score,
    });
    $("activityStatus").textContent = me.mode === "cloud" ? "Salvataggio della partita…" : "Salvataggio sul dispositivo…";
    await waitCommand(x.id);
    $("activityStatus").textContent =
      a.kind === "palermo"
        ? "Di nuovo a casa! Felicità +14 · Energia −6 · Pappa −5 · Pulizia −2 (entro i limiti 0–100). Partita salvata."
        : "Un momento felice, salvato nella tua partita.";
  } catch (e) {
    $("activityStatus").textContent = e.message;
  }
  a.finished = true;
}
$("activityAction").onclick = () => {
  if (active?.kind === "palermo") {
    if (active.finishing || performance.now() - active.actionAt < 8000) return;
    if (active.step === 2) { $("activityAction").hidden = true; finish(); }
    else { active.step++; active.actionAt = performance.now(); }
    return;
  }
  if (!active || active.step % 2) return;
  active.step++;
  active.actionAt = performance.now();
  $("activityAction").disabled = true;
};
$("play").onclick = (e) => {
  if (!active || ["tea", "palermo"].includes(active.kind) || active.finishing) return;
  const r = $("play").getBoundingClientRect(),
    x = ((e.clientX - r.left) * 480) / r.width,
    y = ((e.clientY - r.top) * 360) / r.height;
  if (active.kind === "jump") {
    if (!active.jump) active.jump = performance.now();
  } else if (Math.hypot(x - active.target.x, y - active.target.y) < 45) {
    active.score++;
    active.target = {
      x: 50 + Math.random() * 380,
      y: 55 + Math.random() * 210,
    };
  }
};
function activityFrame(now) {
  const a = active;
  if (!a) return;
  const c = $("play").getContext("2d"),
    t = (now - a.start) / 1000,
    dt = Math.min((now - a.last) / 1000, 0.05);
  a.last = now;
  landscape(c, t, a.kind === "tea");
  if (a.kind === "palermo") {
    const place = (a.walkVariation % 3 + a.step * (a.walkVariation < 3 ? 1 : 2)) % 3;
    const phase = (now - a.actionAt) / 1000;
    const reduced = matchMedia("(prefers-reduced-motion: reduce)").matches;
    drawPalermo(c, place, reduced ? 0 : t, a.walkVariation);
    const walking = phase < 8 && !a.finishing;
    pet(c, a.pet, reduced ? 240 : 135 + Math.min(phase / 8, 1) * 190,
      267 - (walking && !reduced ? Math.abs(Math.sin(phase * 6)) * 6 : 0), .86, reduced ? 0 : t);
    $("walkPlace").textContent = `${a.step + 1} / 3 · ${places[place]}`;
    if (!a.finishing) {
      $("activityAction").disabled = phase < 8;
      $("activityAction").textContent = phase < 8 ? `Passeggiamo… ${Math.ceil(8-phase)} s` : a.step === 2 ? "Torniamo a casa" : "Alla prossima tappa →";
      $("activityStatus").textContent = moments[place][a.walkVariation % 2] + " Completa le tre tappe per salvare la passeggiata. Se chiudi prima, nessun premio o consumo per l’uscita.";
    }
  } else if (a.kind === "tea") {
    pet(c, a.pet, 115, 236, 0.95, t);
    c.fillStyle = "#d8aa7c";
    c.beginPath();
    c.ellipse(300, 296, 145, 23, 0, 0, 7);
    c.fill();
    const phase = (now - a.actionAt) / 1000;
    let lift =
      a.step === 5 ? Math.sin(Math.min(phase / 3.2, 1) * Math.PI) * 45 : 0;
    for (let i = 0; i < 2; i++) {
      const x = 220 + i * 130,
        y = 260 - lift;
      c.fillStyle = i ? "#efbf74" : "#8464a8";
      c.fillRect(x - 22, y, 44, 31);
      c.strokeStyle = c.fillStyle;
      c.lineWidth = 4;
      c.beginPath();
      c.arc(x + 26, y + 14, 10, 0, 7);
      c.stroke();
      c.fillStyle = "#fff1d8";
      c.beginPath();
      c.ellipse(x, y, 22, 6, 0, 0, 7);
      c.fill();
      if (a.step > 0) {
        c.fillStyle = "#b37b44";
        c.beginPath();
        c.ellipse(x, y, 17, 3, 0, 0, 7);
        c.fill();
        c.strokeStyle = "#fff5e8";
        c.lineWidth = 2;
        for (let s = 0; s < 3; s++) {
          c.beginPath();
          c.moveTo(x - 12 + s * 12, y - 13);
          c.quadraticCurveTo(
            x + s * 12 + Math.sin(t * 4 + s) * 8,
            y - 32,
            x - 10 + s * 12 + (a.step === 3 ? phase * 10 : 0),
            y - 49,
          );
          c.stroke();
        }
      }
    }
    if (a.step === 1) {
      c.fillStyle = "#287775";
      c.beginPath();
      c.ellipse(275, 150, 34, 25, 0, 0, 7);
      c.fill();
      c.beginPath();
      c.moveTo(294, 145);
      c.lineTo(330, 158);
      c.lineTo(297, 166);
      c.fill();
      c.strokeStyle = "#d7aa62";
      c.beginPath();
      c.moveTo(325, 160);
      c.lineTo(phase < 1.3 ? 220 : 350, 258);
      c.stroke();
    }
    if (
      [1, 3, 5].includes(a.step) &&
      phase > { 1: 2.6, 3: 2.4, 5: 3.2 }[a.step]
    ) {
      a.step++;
      $("activityAction").disabled = false;
      $("activityAction").textContent =
        a.step === 2
          ? "Soffia insieme"
          : a.step === 4
            ? "Cin cin!"
            : "Un momento insieme";
      if (a.step === 6) {
        $("activityAction").hidden = true;
        finish();
      }
    }
    if (!a.finishing)
      $("activityStatus").textContent =
        [
          "Due tazze, una per ciascuno.",
          "Versiamo piano…",
          "È ancora caldo. Soffiamo?",
          "Fuuu…",
          "Facciamo cin cin!",
          "Alla nostra giornata insieme!",
        ][a.step] || "Godiamoci l’alba.";
  } else {
    if (a.kind === "jump") {
      a.obstacle -= dt * 180;
      const jump = a.jump
        ? Math.sin(Math.min((now - a.jump) / 750, 1) * Math.PI) * 85
        : 0;
      if (a.jump && now - a.jump > 750) a.jump = 0;
      pet(c, a.pet, 90, 255 - jump, 0.8, t);
      c.fillStyle = "#aa8669";
      c.fillRect(a.obstacle, 290, 27, 30);
      if (a.obstacle > 65 && a.obstacle < 115 && jump < 28) a.hit = true;
      if (a.obstacle < -30) {
        if (!a.hit) a.score++;
        a.hit = false;
        a.obstacle = 490;
      }
    } else {
      const { x, y } = a.target;
      c.fillStyle = a.kind === "stars" ? "#edb846" : "#a7cde2";
      c.beginPath();
      if (a.kind === "stars")
        for (let i = 0; i < 10; i++) {
          let rad = i % 2 ? 15 : 33,
            angle = (i * Math.PI) / 5 - Math.PI / 2;
          c.lineTo(x + Math.cos(angle) * rad, y + Math.sin(angle) * rad);
        }
      else c.arc(x, y, 35, 0, 7);
      c.fill();
      pet(c, a.pet, 80, 295, 0.5, t);
    }
    if (!a.finishing)
      $("activityStatus").textContent =
        a.score + " punti · " + Math.max(0, 20 - Math.floor(t)) + " secondi";
    if (t >= 20) finish();
  }
  requestAnimationFrame(activityFrame);
}
setupOnline();
refresh();
setInterval(() => {
  if (me) refresh();
}, 3000);

function downloadJSON(value, name) {
  const url = URL.createObjectURL(
    new Blob([JSON.stringify(value, null, 2)], { type: "application/json" }),
  );
  const a = document.createElement("a");
  a.href = url;
  a.download = name;
  a.click();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}
function setupOnline() {
  let mode = location.hash === "#register" ? "register" : "login";
  function choose(value) {
    mode = value;
    document.querySelectorAll("[data-auth]").forEach((b) => {
      b.classList.toggle("selected", b.dataset.auth === mode);
      b.setAttribute(
        "aria-pressed",
        b.dataset.auth === mode ? "true" : "false",
      );
    });
    $("termsLabel").hidden = mode !== "register";
    $("terms").required = mode === "register";
    $("recoveryInputLabel").hidden = mode !== "recover";
    $("recoveryInput").required = mode === "recover";
    $("password").minLength = mode === "login" ? 1 : 12;
    $("password").autocomplete =
      mode === "login" ? "current-password" : "new-password";
    $("passwordHint").textContent =
      mode === "login" ? "" : "· almeno 12 caratteri";
    $("authSubmit").textContent =
      mode === "register"
        ? "Crea il tuo piccolo mondo ↗"
        : mode === "recover"
          ? "Imposta la nuova password"
          : "Entra nel tuo mondo ↗";
    $("authError").textContent = "";
  }
  document
    .querySelectorAll("[data-auth]")
    .forEach((b) => (b.onclick = () => choose(b.dataset.auth)));
  choose(mode);
  $("authForm").onsubmit = async (e) => {
    e.preventDefault();
    $("authSubmit").disabled = true;
    try {
      const x = await api("/account/" + mode, "POST", {
        username: $("username").value,
        password: $("password").value,
        accept: $("terms").checked,
        recovery: $("recoveryInput").value,
      });
      $("password").value = "";
      $("recoveryInput").value = "";
      me = null;
      if (x.recovery) {
        $("recoveryCode").textContent = x.recovery;
        $("recoveryDialog").showModal();
        $("downloadRecovery").onclick = () =>
          downloadJSON(
            { username: $("username").value, recovery: x.recovery },
            "tamagotchi-recupero-PRIVATO.json",
          );
        $("savedRecovery").onclick = () => {
          $("recoveryDialog").close();
          $("recoveryCode").textContent = "";
          $("downloadRecovery").onclick = null;
          refresh();
        };
      } else await refresh();
    } catch (error) {
      $("authError").textContent = error.message;
    } finally {
      $("authSubmit").disabled = false;
    }
  };
  let adoptSpecies = 0;
  species.forEach((name, i) => {
    const b = document.createElement("button");
    b.type = "button";
    b.className = "adopt-choice" + (i === 0 ? " selected" : "");
    b.setAttribute("aria-pressed", i === 0 ? "true" : "false");
    const canvas = document.createElement("canvas");
    canvas.width = 160;
    canvas.height = 140;
    canvas.setAttribute("aria-hidden", "true");
    pet(canvas.getContext("2d"), { species: i }, 80, 87, 0.67, 1);
    const span = document.createElement("span");
    span.textContent = name;
    b.append(canvas, span);
    b.onclick = () => {
      adoptSpecies = i;
      document.querySelectorAll(".adopt-choice").forEach((x, j) => {
        x.classList.toggle("selected", i === j);
        x.setAttribute("aria-pressed", i === j ? "true" : "false");
      });
    };
    $("adoptSpecies").append(b);
  });
  names.forEach((n, i) => {
    const option = document.createElement("option");
    option.value = i;
    option.textContent = n;
    $("adoptName").append(option);
  });
  $("adoptForm").onsubmit = async (e) => {
    e.preventDefault();
    await command("adopt", {
      species: adoptSpecies,
      name: Number($("adoptName").value),
    });
  };
  $("createHardware").onclick = async () => {
    if (
      !confirm(
        "Collegando il dispositivo, la partita online sarà caricata su ESP32. La sua partita precedente sarà conservata nei backup al primo collegamento. Continuare?",
      )
    )
      return;
    try {
      const config = await api("/account/hardware", "POST", { confirm: true });
      downloadJSON(config, "tamagotchi-dispositivo-PRIVATO.json");
      toast("Credenziale scaricata. Segui la guida ESP32 per installarla.");
      await loadAccount();
    } catch (e) {
      toast(e.message);
    }
  };
  $("deleteAccount").onclick = () => {
    $("deletePassword").value = "";
    $("deleteError").textContent = "";
    $("deleteDialog").showModal();
  };
  $("cancelDelete").onclick = () => {
    $("deleteDialog").close();
    $("deletePassword").value = "";
  };
  $("deleteForm").onsubmit = async (e) => {
    e.preventDefault();
    const button = e.submitter;
    button.disabled = true;
    try {
      await api("/account", "DELETE", { password: $("deletePassword").value });
      $("deletePassword").value = "";
      location.reload();
    } catch (error) {
      $("deleteError").textContent = error.message;
    } finally {
      button.disabled = false;
    }
  };
}
async function loadAccount() {
  try {
    const x = await api("/account");
    $("accountName").textContent = "Il tuo nickname: " + x.username;
    $("hardwareList").replaceChildren();
    for (const d of x.hardware) {
      const row = document.createElement("div");
      row.className = "member";
      const label = document.createElement("span");
      label.textContent =
        "ESP32 · " +
        (Date.now() - d.seen < 15000
          ? "collegato"
          : "in attesa di collegamento");
      const b = document.createElement("button");
      b.textContent = "Scollega";
      b.onclick = async () => {
        if (
          confirm(
            "Revocare il collegamento di questo ESP32? La partita online resta salvata.",
          )
        ) {
          await api("/account/hardware/" + d.id, "DELETE");
          await loadAccount();
        }
      };
      row.append(label, b);
      $("hardwareList").append(row);
    }
    $("createHardware").hidden = x.hardware.length > 0;
    $("syncNotice").textContent =
      x.events[0]?.kind ||
      "Un dispositivo per account. Le credenziali sono personali: non condividerle.";
  } catch (e) {
    toast(e.message);
  }
}
