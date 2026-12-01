import express from "express";
import { accounts } from "./accounts.mjs";
import { DatabaseSync } from "node:sqlite";
import { randomBytes, createHash, timingSafeEqual } from "node:crypto";
import fs from "node:fs";
import path from "node:path";
import webpush from "web-push";
import { fileURLToPath } from "node:url";
const here = path.dirname(fileURLToPath(import.meta.url));
const token = () => randomBytes(32).toString("base64url");
const hash = (s) => createHash("sha256").update(s).digest("hex");
const now = () => Date.now();
export function createApp(
  dir,
  origin = "https://labs.giuseppelupo.net",
  options = {},
) {
  fs.mkdirSync(dir, { recursive: true, mode: 0o700 });
  const db = new DatabaseSync(path.join(dir, "game.sqlite"));
  db.exec(`PRAGMA journal_mode=WAL; PRAGMA foreign_keys=ON;
 CREATE TABLE IF NOT EXISTS devices(id TEXT PRIMARY KEY,keyhash TEXT NOT NULL,state TEXT,seen INTEGER DEFAULT 0);
 CREATE TABLE IF NOT EXISTS sessions(id TEXT PRIMARY KEY,device TEXT NOT NULL,role INTEGER NOT NULL,label TEXT,expires INTEGER,approved INTEGER DEFAULT 0,prefs TEXT DEFAULT '{}',push TEXT);
 CREATE TABLE IF NOT EXISTS pairs(token TEXT PRIMARY KEY,device TEXT,role INTEGER,expires INTEGER,used INTEGER DEFAULT 0);
 CREATE TABLE IF NOT EXISTS commands(id INTEGER PRIMARY KEY AUTOINCREMENT,device TEXT,body TEXT,expires INTEGER,status TEXT DEFAULT 'pending',result TEXT,session TEXT,created INTEGER);
 CREATE TABLE IF NOT EXISTS backups(id INTEGER PRIMARY KEY AUTOINCREMENT,device TEXT,state TEXT,created INTEGER);
 CREATE TABLE IF NOT EXISTS activities(id TEXT PRIMARY KEY,session TEXT,pet INTEGER,kind TEXT,started INTEGER,used INTEGER DEFAULT 0,generation INTEGER);
 CREATE TABLE IF NOT EXISTS alerts(device TEXT,pet INTEGER,kind TEXT,sent INTEGER,PRIMARY KEY(device,pet,kind));`);
  const vapidFile = path.join(dir, "vapid.json");
  if (!fs.existsSync(vapidFile))
    fs.writeFileSync(vapidFile, JSON.stringify(webpush.generateVAPIDKeys()), {
      mode: 0o600,
    });
  const vapid = JSON.parse(fs.readFileSync(vapidFile));
  webpush.setVapidDetails(
    "https://labs.giuseppelupo.net/tamagotchi/",
    vapid.publicKey,
    vapid.privateKey,
  );
  const get = (s, ...a) => db.prepare(s).get(...a),
    all = (s, ...a) => db.prepare(s).all(...a),
    run = (s, ...a) => db.prepare(s).run(...a);
  const app = express();
  app.disable("x-powered-by");
  app.set("trust proxy", 1);
  app.use((req, res, next) => {
    res.set({
      "X-Content-Type-Options": "nosniff",
      "Referrer-Policy": "no-referrer",
      "Cache-Control": "no-store",
      "Content-Security-Policy":
        "default-src 'self'; script-src 'self'; style-src 'self'; img-src 'self' data:; connect-src 'self'; frame-ancestors 'none'; base-uri 'self'; form-action 'self'",
    });
    next();
  });
  app.use(express.json({ limit: "20kb" }));
  const api = express.Router();
  const fail = (res, status, error) => res.status(status).json({ error });
  const limits = new Map();
  api.use((req, res, next) => {
    const key = req.ip;
    const v = limits.get(key) || { n: 0, t: now() };
    if (now() - v.t > 60000) {
      v.n = 0;
      v.t = now();
    }
    v.n++;
    limits.set(key, v);
    if (v.n > 180) return fail(res, 429, "Attendi un momento");
    next();
  });
  const timer = setInterval(() => {
    for (const [k, v] of limits) if (now() - v.t > 120000) limits.delete(k);
  }, 60000);
  timer.unref();
  function deviceAuth(req, res, next) {
    const d = get(
      "SELECT * FROM devices WHERE id=?",
      req.get("X-Device") || "",
    );
    const raw = req.get("Authorization")?.replace(/^Bearer /, "") || "";
    if (!d || !timingSafeEqual(Buffer.from(d.keyhash), Buffer.from(hash(raw))))
      return fail(res, 401, "Dispositivo non autorizzato");
    req.device = d;
    next();
  }
  function auth(req, res, next) {
    const raw =
      (req.headers.cookie || "")
        .split(";")
        .map((x) => x.trim())
        .find((x) => x.startsWith("tama="))
        ?.slice(5) || "";
    const s = get(
      "SELECT * FROM sessions WHERE id=? AND expires>?",
      hash(raw),
      now(),
    );
    if (!s)
      return fail(
        res,
        401,
        "Accedi al tuo account oppure inquadra il QR sul dispositivo",
      );
    req.session = s;
    next();
  }
  function approved(req, res, next) {
    if (!req.session.approved)
      return fail(res, 403, "Conferma il telefono sul dispositivo");
    next();
  }
  function parent(req, res, next) {
    if (req.session.role !== -1)
      return fail(res, 403, "Funzione riservata al genitore");
    next();
  }
  function permission(s, pet) {
    return (
      Number.isInteger(pet) &&
      pet >= 0 &&
      pet < 2 &&
      (s.role === -1 || s.role === pet)
    );
  }
  function current(s) {
    return portal.tick(s.device);
  }
  function enqueue(s, body) {
    const immediate = portal.execute(s, body);
    if (immediate !== null) return immediate;
    const d = current(s);
    if (!d || now() - d.seen > 15000)
      throw Error("Dispositivo non raggiungibile");
    if (
      get(
        "SELECT id FROM commands WHERE device=? AND status='pending' AND expires>?",
        s.device,
        now(),
      )
    )
      throw Error("Un comando è già in corso");
    const state = JSON.parse(d.state || "null");
    if (!state) throw Error("Stato non disponibile");
    body.generation = state.pets[body.pet || 0].generation;
    const r = run(
      "INSERT INTO commands(device,body,expires,session,created) VALUES(?,?,?,?,?)",
      s.device,
      JSON.stringify(body),
      now() + 20000,
      s.id,
      now(),
    );
    return Number(r.lastInsertRowid);
  }
  function validState(s) {
    return (
      s &&
      typeof s.version === "string" &&
      Number.isSafeInteger(s.revision) &&
      Array.isArray(s.pets) &&
      s.pets.length === 2 &&
      typeof s.vacation === "boolean" &&
      s.pets.every(
        (p) =>
          Number.isInteger(p.species) &&
          (p.species === 255 || (p.species >= 0 && p.species < 10)) &&
          Number.isInteger(p.name) &&
          (p.name === 255 || (p.name >= 0 && p.name < 20)) &&
          ["food", "joy", "clean", "energy", "health"].every(
            (k) => Number.isInteger(p[k]) && p[k] >= 0 && p[k] <= 100,
          ) &&
          ["minutes", "care", "critical", "generation"].every(
            (k) => Number.isInteger(p[k]) && p[k] >= 0 && p[k] <= 4294967295,
          ) &&
          !(p.species === 255 && p.name !== 255) &&
          p.care <= 65535 &&
          p.critical <= 180 &&
          typeof p.alive === "boolean" &&
          typeof p.sleeping === "boolean",
      )
    );
  }
  api.post("/device/sync", deviceAuth, async (req, res) => {
    const b = req.body,
      d = req.device;
    if (!validState(b.state)) return fail(res, 400, "Stato non valido");
    const managed = portal.sync(d, b);
    if (managed) return res.json(managed);
    const stamp = now();
    run("DELETE FROM pairs WHERE expires<?", stamp - 300000);
    run("DELETE FROM sessions WHERE expires<?", stamp);
    run("DELETE FROM activities WHERE started<?", stamp - 300000);
    run("DELETE FROM commands WHERE created<?", stamp - 7 * 86400000);
    run("DELETE FROM alerts WHERE sent<?", stamp - 7 * 86400000);
    run(
      "UPDATE devices SET state=?,seen=? WHERE id=?",
      JSON.stringify(b.state),
      stamp,
      d.id,
    );
    if (Number.isSafeInteger(b.ack) && b.ack > 0)
      run(
        "UPDATE commands SET status='done',result=? WHERE id=? AND device=? AND status IN ('pending','expired')",
        String(b.result || "ok").slice(0, 100),
        b.ack,
        d.id,
      );
    if (b.approve && typeof b.approve === "string")
      run(
        "UPDATE sessions SET approved=1,expires=? WHERE id=? AND device=? AND expires>?",
        stamp + 90 * 86400000,
        b.approve,
        d.id,
        stamp,
      );
    if (
      b.pair &&
      [-1, 0, 1].includes(b.pair.role) &&
      typeof b.pair.nonce === "string" &&
      b.pair.nonce.length >= 16
    ) {
      const code = hash(d.id + ":" + b.pair.nonce);
      run(
        "INSERT OR IGNORE INTO pairs(token,device,role,expires) VALUES(?,?,?,?)",
        code,
        d.id,
        b.pair.role,
        stamp + 300000,
      );
    }
    const last = get(
      "SELECT created FROM backups WHERE device=? ORDER BY id DESC LIMIT 1",
      d.id,
    );
    if (!last || stamp - last.created >= 900000) {
      run(
        "INSERT INTO backups(device,state,created) VALUES(?,?,?)",
        d.id,
        JSON.stringify(b.state),
        stamp,
      );
      run(
        "DELETE FROM backups WHERE device=? AND id NOT IN (SELECT id FROM backups WHERE device=? ORDER BY id DESC LIMIT 192)",
        d.id,
        d.id,
      );
    }
    run(
      "UPDATE commands SET status='expired',result='Nessuna conferma: controlla lo stato aggiornato' WHERE device=? AND status='pending' AND expires<?",
      d.id,
      stamp,
    );
    const cmd = get(
      "SELECT id,body,expires FROM commands WHERE device=? AND status='pending' AND expires>? ORDER BY id LIMIT 1",
      d.id,
      stamp,
    );
    const pending = get(
      "SELECT id,label,role FROM sessions WHERE device=? AND approved=0 AND expires>? LIMIT 1",
      d.id,
      stamp,
    );
    res.json({
      time: Math.floor(stamp / 1000),
      command: cmd
        ? {
            id: cmd.id,
            ...JSON.parse(cmd.body),
            expires: Math.floor(cmd.expires / 1000),
          }
        : null,
      pending: pending || null,
      pair: b.pair
        ? `${origin}/tamagotchi/#pair=${hash(d.id + ":" + b.pair.nonce)}`
        : null,
    });
    notify(d.id, b.state).catch(() => {});
  });
  api.get("/device/firmware", deviceAuth, (req, res) => {
    const manifest = path.join(dir, "firmware.json");
    if (!fs.existsSync(manifest)) return fail(res, 404, "Nessun aggiornamento");
    res.json(JSON.parse(fs.readFileSync(manifest)));
  });
  api.get("/device/firmware.bin", deviceAuth, (req, res) => {
    const f = path.join(dir, "firmware.bin");
    if (!fs.existsSync(f)) return res.sendStatus(404);
    res.sendFile(f);
  });
  api.use((req, res, next) => {
    if (req.method !== "GET" && req.get("Origin") !== origin)
      return fail(res, 403, "Origine non consentita");
    next();
  });
  api.post("/pair", (req, res) => {
    const { code, label } = req.body;
    if (typeof code !== "string") return fail(res, 400, "QR non valido");
    const p = get(
      "SELECT * FROM pairs WHERE token=? AND used=0 AND expires>?",
      code,
      now(),
    );
    if (!p)
      return fail(res, 400, "QR scaduto o già usato. Generane uno nuovo.");
    const raw = token();
    db.exec("BEGIN IMMEDIATE");
    try {
      run("UPDATE pairs SET used=1 WHERE token=?", code);
      run(
        "INSERT INTO sessions(id,device,role,label,expires) VALUES(?,?,?,?,?)",
        hash(raw),
        p.device,
        p.role,
        String(label || "Telefono").slice(0, 35),
        now() + 300000,
      );
      db.exec("COMMIT");
    } catch (e) {
      db.exec("ROLLBACK");
      throw e;
    }
    res.cookie("tama", raw, {
      httpOnly: true,
      secure: true,
      sameSite: "strict",
      path: "/tamagotchi/",
      maxAge: 90 * 86400000,
    });
    res.json({ pending: true });
  });
  const portal = accounts({
    api,
    db,
    get,
    all,
    run,
    auth,
    approved,
    parent,
    fail,
    token,
    hash,
    validState,
    origin,
  });
  const cloudTimer = setInterval(() => {
    portal.maintenance();
    for (const d of all("SELECT id,state FROM devices WHERE mode='cloud'"))
      notify(d.id, JSON.parse(d.state)).catch(() => {});
  }, 60000);
  cloudTimer.unref();
  api.use(auth);
  api.get("/me", (req, res) => {
    const s = req.session;
    res.json({
      account: !!s.account,
      username: portal.account(s)?.username,
      mode: current(s)?.mode,
      approved: !!s.approved,
      role: s.role,
      label: s.label,
      id: s.id,
      vapid: vapid.publicKey,
      prefs: JSON.parse(s.prefs),
    });
  });
  api.post("/logout", (req, res) => {
    run("DELETE FROM sessions WHERE id=?", req.session.id);
    res.clearCookie("tama", { path: "/tamagotchi/" });
    res.json({ ok: true });
  });
  api.use(approved);
  api.get("/state", (req, res) => {
    const d = current(req.session),
      state = JSON.parse(d.state || "null");
    if (state && req.session.role !== -1)
      state.pets = state.pets.map((p, i) =>
        i === req.session.role ? p : null,
      );
    res.json({ state, seen: d.seen, online: now() - d.seen <= 15000 });
  });
  api.get("/commands/:id", (req, res) => {
    const c = get(
      "SELECT status,result FROM commands WHERE id=? AND device=? AND session=?",
      req.params.id,
      req.session.device,
      req.session.id,
    );
    if (!c) return res.sendStatus(404);
    res.json(c);
  });
  api.post("/command", (req, res) => {
    const { action, pet, value } = req.body;
    const s = req.session;
    const basic = ["feed", "wash", "heal", "sleep", "cuddle"];
    if (current(s)?.mode === "cloud") basic.push("adopt");
    const admin = ["vacation", "reset", "restore", "ota"];
    if (![...basic, ...admin].includes(action))
      return fail(res, 400, "Azione non valida");
    if (admin.includes(action) && s.role !== -1)
      return fail(res, 403, "Solo genitore");
    if (!permission(s, pet ?? 0))
      return fail(res, 403, "Cucciolo non autorizzato");
    if (["sleep", "vacation"].includes(action) && typeof value !== "boolean")
      return fail(res, 400, "Valore non valido");
    let body = { action, pet: pet ?? 0, value };
    if (action === "adopt") {
      body.species = req.body.species;
      body.name = req.body.name;
    }
    if (
      ["reset", "restore", "ota"].includes(action) &&
      req.body.confirm !== true
    )
      return fail(res, 400, "Conferma richiesta");
    if (action === "restore") {
      const b = get(
        "SELECT state FROM backups WHERE id=? AND device=?",
        req.body.backup,
        s.device,
      );
      if (!b) return fail(res, 404, "Backup non trovato");
      body.state = JSON.parse(b.state);
    }
    try {
      res.json({ id: enqueue(s, body) });
    } catch (e) {
      fail(res, 409, e.message);
    }
  });
  api.post("/activity/start", (req, res) => {
    const { pet, kind } = req.body,
      s = req.session;
    if (
      !permission(s, pet) ||
      !["stars", "bubbles", "jump", "tea", "palermo"].includes(kind)
    )
      return fail(res, 400, "Attività non valida");
    const d = current(s);
    if (now() - d.seen > 15000)
      return fail(res, 409, "Dispositivo non raggiungibile");
    const p = JSON.parse(d.state).pets[pet];
    if (
      p.species === 255 ||
      !p.alive ||
      p.sleeping ||
      JSON.parse(d.state).vacation
    )
      return fail(res, 409, "Il cucciolo non è disponibile");
    if (kind === "palermo" && (p.energy < 15 || p.food < 10 || p.health < 25))
      return fail(res, 409, "Prima di uscire servono riposo, pappa e un po’ di salute");
    if (
      get(
        "SELECT id FROM activities WHERE session=? AND used=0 AND started>?",
        s.id,
        now() - 120000,
      )
    )
      return fail(res, 409, "Termina prima l’attività in corso");
    const id = token();
    run(
      "INSERT INTO activities VALUES(?,?,?,?,?,0,?)",
      id,
      s.id,
      pet,
      kind,
      now(),
      p.generation,
    );
    res.json({ id });
  });
  api.post("/activity/finish", (req, res) => {
    const a = get(
      "SELECT * FROM activities WHERE id=? AND session=? AND used=0",
      req.body.id,
      req.session.id,
    );
    if (
      !a ||
      now() - a.started > 120000 ||
      now() - a.started < (a.kind === "tea" ? 8000 : a.kind === "palermo" ? 24000 : 18000)
    )
      return fail(res, 400, "Attività non conclusa o scaduta");
    if (
      JSON.parse(current(req.session).state).pets[a.pet].generation !==
      a.generation
    )
      return fail(res, 409, "La partita è cambiata");
    const score = Math.max(
      0,
      Math.min(10, Math.floor(Number(req.body.score) || 0)),
    );
    try {
      const id = enqueue(req.session, {
        action: ["tea", "palermo"].includes(a.kind) ? a.kind : "play",
        pet: a.pet,
        score,
      });
      run("UPDATE activities SET used=1 WHERE id=?", a.id);
      res.json({ id });
    } catch (e) {
      fail(res, 409, e.message);
    }
  });
  api.post("/activity/cancel", (req, res) => {
    run(
      "UPDATE activities SET used=1 WHERE id=? AND session=?",
      String(req.body.id),
      req.session.id,
    );
    res.json({ ok: true });
  });
  api.get("/family", parent, (req, res) =>
    res.json(
      all(
        "SELECT id,label,role,approved FROM sessions WHERE device=? AND expires>?",
        req.session.device,
        now(),
      ),
    ),
  );
  api.delete("/family/:id", parent, (req, res) => {
    run(
      "UPDATE commands SET status='cancelled',result='Accesso revocato' WHERE session=? AND device=? AND status='pending'",
      req.params.id,
      req.session.device,
    );
    run(
      "DELETE FROM sessions WHERE id=? AND device=?",
      req.params.id,
      req.session.device,
    );
    res.json({ ok: true });
  });
  api.get("/backups", parent, (req, res) =>
    res.json(
      all(
        "SELECT id,created FROM backups WHERE device=? ORDER BY id DESC LIMIT 192",
        req.session.device,
      ),
    ),
  );
  api.post("/backups", parent, (req, res) => {
    const d = current(req.session);
    if (!d.state || now() - d.seen > 15000)
      return fail(res, 409, "Dispositivo non raggiungibile");
    run(
      "INSERT INTO backups(device,state,created) VALUES(?,?,?)",
      d.id,
      d.state,
      now(),
    );
    res.json({ ok: true });
  });
  api.post("/backups/import", parent, (req, res) => {
    const b = req.body;
    if (b.format !== "tamagotchi-v4" || !validState(b.state))
      return fail(res, 400, "Backup non valido");
    run(
      "INSERT INTO backups(device,state,created) VALUES(?,?,?)",
      req.session.device,
      JSON.stringify(b.state),
      now(),
    );
    res.json({ ok: true });
  });
  api.get("/backups/:id", parent, (req, res) => {
    const b = get(
      "SELECT state,created FROM backups WHERE id=? AND device=?",
      req.params.id,
      req.session.device,
    );
    if (!b) return res.sendStatus(404);
    res.attachment("tamagotchi-backup.json").json({
      format: "tamagotchi-v4",
      created: b.created,
      state: JSON.parse(b.state),
    });
  });
  api.post("/prefs", (req, res) => {
    const b = req.body;
    for (const [k, lo, hi] of [
      ["threshold", 5, 40],
      ["quietStart", 0, 23],
      ["quietEnd", 0, 23],
    ])
      if (!Number.isInteger(b[k]) || b[k] < lo || b[k] > hi)
        return fail(res, 400, "Preferenze non valide");
    const prefs = {
      enabled: b.enabled === true,
      threshold: Math.max(5, Math.min(40, Number(b.threshold) || 20)),
      quietStart: Math.max(0, Math.min(23, Number(b.quietStart))),
      quietEnd: Math.max(0, Math.min(23, Number(b.quietEnd))),
    };
    run(
      "UPDATE sessions SET prefs=? WHERE id=?",
      JSON.stringify(prefs),
      req.session.id,
    );
    res.json(prefs);
  });
  api.post("/push", (req, res) => {
    const sub = req.body;
    let u;
    try {
      u = new URL(sub.endpoint);
    } catch {
      return fail(res, 400, "Iscrizione non valida");
    }
    const allowed =
      u.hostname === "fcm.googleapis.com" ||
      u.hostname.endsWith(".push.services.mozilla.com") ||
      u.hostname === "updates.push.services.mozilla.com" ||
      u.hostname.endsWith(".notify.windows.com") ||
      u.hostname === "web.push.apple.com";
    if (
      !allowed ||
      u.protocol !== "https:" ||
      u.port ||
      !sub.keys?.auth ||
      !sub.keys?.p256dh
    )
      return fail(res, 400, "Servizio push non supportato");
    run(
      "UPDATE sessions SET push=? WHERE id=?",
      JSON.stringify(sub),
      req.session.id,
    );
    res.json({ ok: true });
  });
  async function notify(device, state) {
    if (state.vacation) return;
    const hour = Number(
      new Intl.DateTimeFormat("en-GB", {
        timeZone: "Europe/Rome",
        hour: "2-digit",
        hourCycle: "h23",
      }).format(new Date()),
    );
    for (const s of all(
      "SELECT * FROM sessions WHERE device=? AND approved=1 AND expires>? AND push IS NOT NULL",
      device,
      now(),
    )) {
      const pref = JSON.parse(s.prefs);
      if (!pref.enabled) continue;
      const quiet =
        pref.quietStart > pref.quietEnd
          ? hour >= pref.quietStart || hour < pref.quietEnd
          : hour >= pref.quietStart && hour < pref.quietEnd;
      if (quiet) continue;
      for (let i = 0; i < 2; i++) {
        if (!permission(s, i)) continue;
        const p = state.pets[i];
        if (!p.alive || p.species === 255 || p.name === 255) continue;
        const need = ["food", "health", "energy"].find(
          (k) => p[k] <= pref.threshold,
        );
        if (!need) continue;
        const key = s.id + ":" + need;
        const last = get(
          "SELECT sent FROM alerts WHERE device=? AND pet=? AND kind=?",
          device,
          i,
          key,
        );
        if (last && now() - last.sent < 6 * 3600000) continue;
        run(
          "INSERT OR REPLACE INTO alerts VALUES(?,?,?,?)",
          device,
          i,
          key,
          now(),
        );
        try {
          await (options.sendPush || webpush.sendNotification.bind(webpush))(
            JSON.parse(s.push),
            JSON.stringify({
              title: "Il tuo Tamagotchi ti aspetta",
              body: "Un cucciolo ha bisogno di cure. Apri il gioco per controllare.",
              url: "/tamagotchi/game.html",
            }),
            { TTL: 900, timeout: 8000 },
          );
        } catch (e) {
          if (e.statusCode === 410 || e.statusCode === 404)
            run("UPDATE sessions SET push=NULL WHERE id=?", s.id);
        }
      }
    }
  }
  app.use("/tamagotchi/api", api);
  app.get("/tamagotchi/qr.svg", auth, approved, (req, res) =>
    res.sendStatus(404),
  );
  app.get("/tamagotchi/download/:file", (req, res) => {
    const allowed = ["tamagotchi-source.zip", "tamagotchi-esp32.bin"];
    if (!allowed.includes(req.params.file)) return res.sendStatus(404);
    const f = path.join(dir, "downloads", req.params.file);
    if (!fs.existsSync(f)) return res.sendStatus(404);
    res.download(f);
  });
  app.use(
    "/tamagotchi/",
    express.static(path.join(here, "public"), {
      index: "index.html",
      maxAge: 0,
    }),
  );
  app.use((err, req, res, next) => {
    if (!res.headersSent)
      fail(res, err.status === 413 ? 413 : 500, "Richiesta non riuscita");
  });
  return {
    app,
    db,
    close() {
      clearInterval(timer);
      clearInterval(cloudTimer);
      db.close();
    },
    register(id, key) {
      run("INSERT INTO devices(id,keyhash) VALUES(?,?)", id, hash(key));
    },
  };
}
if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const dir = process.env.DATA_DIR || path.join(here, "data");
  const { app, register, db } = createApp(dir, process.env.ORIGIN);
  if (process.argv[2] === "register") {
    const id = process.argv[3] || randomBytes(12).toString("hex"),
      key = token();
    register(id, key);
    console.log(JSON.stringify({ id, key }));
    db.close();
    process.exit(0);
  }
  app.listen(
    Number(process.env.PORT || 8788),
    process.env.HOST || "127.0.0.1",
    () => console.log("Tamagotchi service ready"),
  );
}
