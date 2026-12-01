import { randomBytes, scrypt as derive, timingSafeEqual } from "node:crypto";
import { promisify } from "node:util";
import { freshState, advance, act } from "./game.mjs";
const scrypt = promisify(derive);
const stamp = () => Date.now();
export function accounts({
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
}) {
  for (const [table, col, definition] of [
    ["devices", "mode", "TEXT DEFAULT 'legacy'"],
    ["devices", "game", "TEXT"],
    ["devices", "tick", "INTEGER DEFAULT 0"],
    ["sessions", "account", "TEXT"],
  ]) {
    if (!all(`PRAGMA table_info(${table})`).some((x) => x.name === col))
      db.exec(`ALTER TABLE ${table} ADD COLUMN ${col} ${definition}`);
  }
  db.exec(`CREATE TABLE IF NOT EXISTS accounts(id TEXT PRIMARY KEY,username TEXT UNIQUE NOT NULL,password TEXT NOT NULL,recovery TEXT NOT NULL,game TEXT NOT NULL,created INTEGER NOT NULL);
  CREATE TABLE IF NOT EXISTS auth_limits(key TEXT PRIMARY KEY,count INTEGER NOT NULL,until INTEGER NOT NULL);
  CREATE TABLE IF NOT EXISTS sync_events(id INTEGER PRIMARY KEY,game TEXT,created INTEGER,kind TEXT);
  CREATE TABLE IF NOT EXISTS sync_receipts(device TEXT PRIMARY KEY,tag TEXT,base INTEGER,response TEXT);`);
  let hashing = 0;
  async function passwordHash(
    password,
    salt = randomBytes(16).toString("hex"),
  ) {
    if (hashing >= 3)
      throw Object.assign(Error("Attendi un momento"), { status: 429 });
    hashing++;
    try {
      return (
        salt +
        ":" +
        (
          await scrypt(password, salt, 64, {
            N: 16384,
            r: 8,
            p: 1,
            maxmem: 32 * 1024 * 1024,
          })
        ).toString("hex")
      );
    } finally {
      hashing--;
    }
  }
  async function verify(password, stored) {
    if (typeof password !== "string" || password.length > 128) return false;
    const actual = await passwordHash(password, stored.split(":")[0]);
    return timingSafeEqual(Buffer.from(actual), Buffer.from(stored));
  }
  const goodPassword = (p) =>
    typeof p === "string" && p.length >= 12 && p.length <= 128;
  const username = (v) => (typeof v === "string" ? v.trim().toLowerCase() : "");
  const account = (s) =>
    s.account && get("SELECT * FROM accounts WHERE id=?", s.account);
  function cookie(res, raw) {
    res.cookie("tama", raw, {
      httpOnly: true,
      secure: origin.startsWith("https:"),
      sameSite: "strict",
      path: "/tamagotchi/",
      maxAge: 30 * 86400000,
    });
  }
  function login(res, a) {
    const raw = token();
    run(
      "INSERT INTO sessions(id,device,role,label,expires,approved,account) VALUES(?,?,-1,?,?,1,?)",
      hash(raw),
      a.game,
      a.username,
      stamp() + 30 * 86400000,
      a.id,
    );
    cookie(res, raw);
  }
  function throttle(req, res, next) {
    const keys = ["ip:" + req.ip, "user:" + hash(username(req.body.username))];
    for (const key of keys) {
      const x = get("SELECT * FROM auth_limits WHERE key=?", key);
      if (x && x.until > stamp() && x.count >= 12)
        return fail(res, 429, "Troppi tentativi: riprova tra 15 minuti");
    }
    for (const key of keys)
      run(
        "INSERT INTO auth_limits VALUES(?,1,?) ON CONFLICT(key) DO UPDATE SET count=CASE WHEN until<? THEN 1 ELSE count+1 END,until=CASE WHEN until<? THEN excluded.until ELSE until END",
        key,
        stamp() + 900000,
        stamp(),
        stamp(),
      );
    next();
  }
  const guarded = (fn) => async (req, res) => {
    try {
      await fn(req, res);
    } catch (e) {
      fail(
        res,
        e.status || 500,
        e.status ? e.message : "Richiesta non riuscita",
      );
    }
  };
  api.post(
    "/account/register",
    throttle,
    guarded(async (req, res) => {
      const u = username(req.body.username),
        p = req.body.password;
      if (
        !/^[a-z0-9_-]{3,24}$/.test(u) ||
        !goodPassword(p) ||
        req.body.accept !== true
      )
        return fail(
          res,
          400,
          "Usa un nickname di 3–24 caratteri e una password di almeno 12 caratteri. Conferma le condizioni.",
        );
      if (get("SELECT id FROM accounts WHERE username=?", u))
        return fail(res, 409, "Nickname non disponibile");
      if (get("SELECT count(*) n FROM accounts").n >= 10000)
        return fail(res, 503, "Registrazioni temporaneamente al completo");
      const password = await passwordHash(p),
        id = token(),
        game = "web-" + randomBytes(12).toString("hex"),
        recovery = token();
      db.exec("BEGIN IMMEDIATE");
      try {
        run(
          "INSERT INTO devices(id,keyhash,state,seen,mode,tick) VALUES(?,?,?,?,'cloud',?)",
          game,
          hash(token()),
          JSON.stringify(freshState()),
          stamp(),
          stamp(),
        );
        run(
          "INSERT INTO accounts VALUES(?,?,?,?,?,?)",
          id,
          u,
          password,
          hash(recovery),
          game,
          stamp(),
        );
        db.exec("COMMIT");
      } catch (e) {
        db.exec("ROLLBACK");
        if (get("SELECT id FROM accounts WHERE username=?", u))
          return fail(res, 409, "Nickname non disponibile");
        throw e;
      }
      login(res, { id, game, username: u });
      res.json({ recovery, username: u });
    }),
  );
  api.post(
    "/account/login",
    throttle,
    guarded(async (req, res) => {
      const a = get(
        "SELECT * FROM accounts WHERE username=?",
        username(req.body.username),
      );
      // Same password work for unknown users; no account enumeration in login.
      const ok = await verify(
        req.body.password,
        a?.password || "0".repeat(32) + ":" + "0".repeat(128),
      );
      if (!a || !ok) return fail(res, 401, "Nickname o password non corretti");
      login(res, a);
      res.json({ ok: true });
    }),
  );
  api.post(
    "/account/recover",
    throttle,
    guarded(async (req, res) => {
      const a = get(
        "SELECT * FROM accounts WHERE username=?",
        username(req.body.username),
      );
      if (
        !a ||
        typeof req.body.recovery !== "string" ||
        hash(req.body.recovery) !== a.recovery ||
        !goodPassword(req.body.password)
      )
        return fail(res, 400, "Dati di recupero non validi");
      const password = await passwordHash(req.body.password),
        recovery = token();
      db.exec("BEGIN IMMEDIATE");
      try {
        if (
          get("SELECT recovery FROM accounts WHERE id=?", a.id)?.recovery !==
          a.recovery
        ) {
          db.exec("ROLLBACK");
          return fail(res, 400, "Codice già utilizzato");
        }
        run(
          "UPDATE accounts SET password=?,recovery=? WHERE id=?",
          password,
          hash(recovery),
          a.id,
        );
        run("DELETE FROM sessions WHERE account=?", a.id);
        db.exec("COMMIT");
      } catch (e) {
        db.exec("ROLLBACK");
        throw e;
      }
      login(res, a);
      res.json({ recovery });
    }),
  );
  function save(game, state, resetClock = false) {
    run(
      "UPDATE devices SET state=?,seen=? WHERE id=?",
      JSON.stringify(state),
      stamp(),
      game,
    );
    if (resetClock) run("UPDATE devices SET tick=? WHERE id=?", stamp(), game);
  }
  function backup(game, state) {
    run(
      "INSERT INTO backups(device,state,created) VALUES(?,?,?)",
      game,
      typeof state === "string" ? state : JSON.stringify(state),
      stamp(),
    );
    run(
      "DELETE FROM backups WHERE device=? AND id NOT IN (SELECT id FROM backups WHERE device=? ORDER BY id DESC LIMIT 192)",
      game,
      game,
    );
  }
  function tick(game) {
    let d = get("SELECT * FROM devices WHERE id=?", game);
    if (d?.mode !== "cloud") return d;
    const minutes = Math.floor((stamp() - d.tick) / 60000);
    if (minutes > 0) {
      const s = JSON.parse(d.state);
      const before = JSON.stringify(s);
      advance(s, minutes);
      if (JSON.stringify(s) !== before) s.revision++;
      run(
        "UPDATE devices SET state=?,tick=?,seen=? WHERE id=?",
        JSON.stringify(s),
        d.tick + minutes * 60000,
        stamp(),
        game,
      );
      d = get("SELECT * FROM devices WHERE id=?", game);
    }
    return { ...d, seen: stamp() };
  }
  function execute(s, body) {
    const d = tick(s.device);
    if (d?.mode !== "cloud") return null;
    const state = JSON.parse(d.state),
      revision = state.revision;
    act(state, body);
    state.version = "5.1.1";
    state.revision = revision + 1;
    state.pets.forEach((p) => (p.busy = false));
    save(d.id, state);
    const r = run(
      "INSERT INTO commands(device,body,expires,status,result,session,created) VALUES(?,?,?,'done','ok',?,?)",
      d.id,
      JSON.stringify(body),
      stamp() + 20000,
      s.id,
      stamp(),
    );
    return Number(r.lastInsertRowid);
  }
  function owner(req, res, next) {
    if (!account(req.session))
      return fail(res, 403, "Accedi con un account online");
    next();
  }
  api.get("/account", auth, approved, owner, (req, res) => {
    const a = account(req.session);
    res.json({
      username: a.username,
      hardware: all("SELECT id,seen FROM devices WHERE game=?", a.game),
      events: all(
        "SELECT created,kind FROM sync_events WHERE game=? ORDER BY id DESC LIMIT 10",
        a.game,
      ),
    });
  });
  api.post("/account/hardware", auth, approved, owner, (req, res) => {
    const a = account(req.session);
    if (all("SELECT id FROM devices WHERE game=?", a.game).length)
      return fail(res, 409, "Scollega prima il dispositivo attuale");
    if (req.body.confirm !== true)
      return fail(
        res,
        400,
        "Conferma che la partita online sarà caricata sul dispositivo",
      );
    const id = "esp-" + randomBytes(12).toString("hex"),
      key = token();
    run(
      "INSERT INTO devices(id,keyhash,mode,game) VALUES(?,?,'linked',?)",
      id,
      hash(key),
      a.game,
    );
    res.json({
      format: "tamagotchi-device-v5",
      id,
      key,
      server: origin,
      warning:
        "Credenziale privata. Il collegamento carica la partita online su ESP32; il salvataggio locale precedente sarà conservato nei backup.",
    });
  });
  api.delete("/account/hardware/:id", auth, approved, owner, (req, res) => {
    const a = account(req.session);
    run(
      "DELETE FROM sync_receipts WHERE device IN (SELECT id FROM devices WHERE id=? AND game=?)",
      req.params.id,
      a.game,
    );
    run("DELETE FROM devices WHERE id=? AND game=?", req.params.id, a.game);
    res.json({ ok: true });
  });
  api.delete(
    "/account",
    auth,
    approved,
    owner,
    guarded(async (req, res) => {
      const a = account(req.session);
      if (!(await verify(req.body.password, a.password)))
        return fail(res, 403, "Password non corretta");
      db.exec("BEGIN IMMEDIATE");
      try {
        run(
          "DELETE FROM activities WHERE session IN (SELECT id FROM sessions WHERE device=?)",
          a.game,
        );
        run(
          "DELETE FROM sync_receipts WHERE device IN (SELECT id FROM devices WHERE game=?)",
          a.game,
        );
        for (const table of [
          "sessions",
          "commands",
          "backups",
          "pairs",
          "alerts",
        ])
          run(`DELETE FROM ${table} WHERE device=?`, a.game);
        run("DELETE FROM sync_events WHERE game=?", a.game);
        run("DELETE FROM devices WHERE game=? OR id=?", a.game, a.game);
        run("DELETE FROM accounts WHERE id=?", a.id);
        db.exec("COMMIT");
      } catch (e) {
        db.exec("ROLLBACK");
        throw e;
      }
      res.clearCookie("tama", { path: "/tamagotchi/" });
      res.json({ ok: true });
    }),
  );
  function sync(d, b) {
    if (d.mode !== "linked") return null;
    if (
      b.protocol !== 5 ||
      typeof b.localTag !== "string" ||
      b.localTag.length > 64
    )
      return { error: "Firmware 5 necessario", managed: true };
    if (b.approve && typeof b.approve === "string")
      run(
        "UPDATE sessions SET approved=1,expires=? WHERE id=? AND device=? AND expires>?",
        stamp() + 90 * 86400000,
        b.approve,
        d.game,
        stamp(),
      );
    if (
      b.pair &&
      [-1, 0, 1].includes(b.pair.role) &&
      typeof b.pair.nonce === "string" &&
      b.pair.nonce.length >= 16
    )
      run(
        "INSERT OR IGNORE INTO pairs(token,device,role,expires) VALUES(?,?,?,?)",
        hash(d.id + ":" + b.pair.nonce),
        d.game,
        b.pair.role,
        stamp() + 300000,
      );
    const pairing = {
      pending:
        get(
          "SELECT id,label,role FROM sessions WHERE device=? AND approved=0 AND expires>? LIMIT 1",
          d.game,
          stamp(),
        ) || null,
      pair: b.pair
        ? origin +
          "/tamagotchi/game.html#pair=" +
          hash(d.id + ":" + b.pair.nonce)
        : null,
    };
    const previous = get("SELECT * FROM sync_receipts WHERE device=?", d.id);
    if (
      b.changed === true &&
      previous &&
      previous.tag === b.localTag &&
      previous.base === b.baseRevision
    ) {
      run("UPDATE devices SET seen=? WHERE id=?", stamp(), d.id);
      return { ...JSON.parse(previous.response), ...pairing };
    }
    const canonical = tick(d.game);
    if (!canonical) throw Error("Partita non disponibile");
    let state = JSON.parse(canonical.state),
      conflict = false;
    if (b.changed === true) {
      if (b.baseRevision === state.revision) {
        state = structuredClone(b.state);
        state.version = "5.1.1";
        state.revision = JSON.parse(canonical.state).revision + 1;
        state.pets.forEach((p) => (p.busy = false));
        const includesOfflineTime = state.pets.some(
          (p, i) => p.minutes > JSON.parse(canonical.state).pets[i].minutes,
        );
        save(d.game, state, includesOfflineTime);
      } else {
        backup(d.game, b.state);
        conflict = true;
        run(
          "INSERT INTO sync_events(game,created,kind) VALUES(?,?,?)",
          d.game,
          stamp(),
          "Copia ESP32 conservata: ripristinabile in Backup. La partita online ha priorità.",
        );
      }
    } else if (!b.baseRevision) {
      backup(d.game, b.state);
    }
    run(
      "UPDATE devices SET seen=?,state=? WHERE id=?",
      stamp(),
      JSON.stringify(b.state),
      d.id,
    );
    const response = {
      ...pairing,
      managed: true,
      state,
      revision: state.revision,
      echo: b.localTag,
      conflict,
      time: Math.floor(stamp() / 1000),
    };
    run(
      "INSERT OR REPLACE INTO sync_receipts VALUES(?,?,?,?)",
      d.id,
      b.localTag,
      b.baseRevision,
      JSON.stringify(response),
    );
    return response;
  }
  function maintenance() {
    run("DELETE FROM auth_limits WHERE until<?", stamp());
    run("DELETE FROM sessions WHERE expires<?", stamp());
    run("DELETE FROM activities WHERE started<?", stamp() - 300000);
    run("DELETE FROM pairs WHERE expires<?", stamp() - 300000);
    run("DELETE FROM commands WHERE created<?", stamp() - 7 * 86400000);
    run("DELETE FROM sync_events WHERE created<?", stamp() - 30 * 86400000);
    for (const d of all("SELECT id FROM devices WHERE mode='cloud'")) {
      const updated = tick(d.id),
        last = get(
          "SELECT created FROM backups WHERE device=? ORDER BY id DESC LIMIT 1",
          d.id,
        );
      if (
        JSON.parse(updated.state).pets.some((p) => p.species !== 255) &&
        (!last || stamp() - last.created > 900000)
      )
        backup(d.id, updated.state);
    }
  }
  return { account, tick, execute, sync, maintenance };
}
