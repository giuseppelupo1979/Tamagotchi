import { test } from "node:test";
import assert from "node:assert/strict";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { createApp } from "./server.mjs";
import { freshState, advance, act } from "./game.mjs";
test("online rules: growth, classic death, vacation, care and adoption", () => {
  const s = freshState();
  act(s, { action: "adopt", pet: 0, species: 8, name: 8 });
  advance(s, 60);
  assert.equal(s.pets[0].food, 75);
  assert.equal(s.pets[0].energy, 85);
  assert.equal(s.pets[1].minutes, 0);
  act(s, { action: "feed", pet: 0 });
  assert.equal(s.pets[0].food, 97);
  assert.equal(s.pets[0].energy, 89);
  act(s, { action: "wash", pet: 0 });
  assert.equal(s.pets[0].energy, 86);
  act(s, { action: "tea", pet: 0 });
  assert.equal(s.pets[0].energy, 89);
  act(s, { action: "play", pet: 0, score: 3 });
  assert.equal(s.pets[0].energy, 81);
  act(s,{action:"wash",pet:0});assert.equal(s.pets[0].energy,78);
  act(s,{action:"wash",pet:0});assert.equal(s.pets[0].energy,75);
  const beforeWalk=structuredClone(s.pets[0]);
  act(s,{action:"palermo",pet:0});
  assert.equal(s.pets[0].energy,beforeWalk.energy-6);
  assert.equal(s.pets[0].food,beforeWalk.food-5);
  assert.equal(s.pets[0].clean,beforeWalk.clean-2);
  assert.equal(s.pets[0].joy,Math.min(100,beforeWalk.joy+14));
  for(const [key,value] of [["energy",14],["food",9],["health",24],["sleeping",true]]) {
    const blocked=structuredClone(s);blocked.pets[0][key]=value;
    const before=structuredClone(blocked);assert.throws(()=>act(blocked,{action:"palermo",pet:0}));assert.deepEqual(blocked,before);
  }
  act(s, { action: "vacation", value: true });
  advance(s, 1000);
  assert.equal(s.pets[0].minutes, 60);
  act(s, { action: "vacation", value: false });
  advance(s, 43200);
  assert.equal(s.pets[0].alive, false);
  act(s, { action: "reset", pet: 0 });
  assert.equal(s.pets[0].species, 255);
  assert.equal(s.pets[0].generation, 3);
});
test("public accounts: isolation, recovery, server care, hardware sync, conflicts, revocation and deletion", async () => {
  const dir = mkdtempSync(tmpdir() + "/tama-online-"),
    origin = "https://labs.giuseppelupo.net",
    svc = createApp(dir, origin),
    server = svc.app.listen(0, "127.0.0.1");
  await new Promise((r) => server.once("listening", r));
  const base = `http://127.0.0.1:${server.address().port}/tamagotchi/api`;
  async function call(path, method = "GET", body, cookie, headers = {}) {
    const r = await fetch(base + path, {
      method,
      headers: {
        "Content-Type": "application/json",
        Origin: origin,
        ...(cookie ? { Cookie: cookie } : {}),
        ...headers,
      },
      body: body === undefined ? undefined : JSON.stringify(body),
    });
    const text = await r.text();
    let bodyOut;
    try {
      bodyOut = JSON.parse(text);
    } catch {
      bodyOut = text;
    }
    return {
      status: r.status,
      body: bodyOut,
      cookie: r.headers.get("set-cookie")?.split(";")[0],
    };
  }
  const password = "a long test password";
  try {
    assert.equal(
      (
        await call(
          "/account/register",
          "POST",
          { username: "alice", password, accept: true },
          null,
          { Origin: "https://evil.invalid" },
        )
      ).status,
      403,
    );
    const alice = await call("/account/register", "POST", {
      username: "alice",
      password,
      accept: true,
    });
    assert.equal(alice.status, 200);
    assert.ok(alice.body.recovery);
    const a = alice.cookie;
    const bob = await call("/account/register", "POST", {
      username: "bobby",
      password,
      accept: true,
    });
    const b = bob.cookie;
    assert.equal(bob.status, 200);
    const me = await call("/me", "GET", undefined, a);
    assert.equal(me.body.mode, "cloud");
    assert.equal(me.body.account, true);
    let cmd = await call(
      "/command",
      "POST",
      { action: "adopt", pet: 0, species: 5, name: 14 },
      a,
    );
    assert.equal(cmd.status, 200);
    assert.equal(
      (await call("/commands/" + cmd.body.id, "GET", undefined, b)).status,
      404,
    );
    assert.equal(
      (await call("/state", "GET", undefined, b)).body.state.pets[0].species,
      255,
    );
    assert.equal(
      (
        await call(
          "/command",
          "POST",
          { action: "adopt", pet: 0, species: 88, name: 1 },
          b,
        )
      ).status,
      409,
    );
    assert.equal(
      (await call("/command", "POST", { action: "wash", pet: 0 }, a)).status,
      200,
    );
    assert.equal(
      (await call("/state", "GET", undefined, a)).body.state.pets[0].clean,
      100,
    );
    // A complete walk awards care once; early, cancelled or foreign finishes cannot.
    const beforeWalk=(await call("/state","GET",undefined,a)).body.state.pets[0];
    let trip=await call("/activity/start","POST",{pet:0,kind:"palermo"},a);
    assert.equal(trip.status,200);
    assert.equal((await call("/activity/finish","POST",{id:trip.body.id},a)).status,400);
    assert.equal((await call("/activity/finish","POST",{id:trip.body.id},b)).status,400);
    await call("/activity/cancel","POST",{id:trip.body.id},a);
    svc.db.prepare("UPDATE activities SET started=? WHERE id=?").run(Date.now()-24500,trip.body.id);
    assert.equal((await call("/activity/finish","POST",{id:trip.body.id},a)).status,400);
    assert.deepEqual((await call("/state","GET",undefined,a)).body.state.pets[0],beforeWalk);
    trip=await call("/activity/start","POST",{pet:0,kind:"palermo"},a);
    svc.db.prepare("UPDATE activities SET started=? WHERE id=?").run(Date.now()-24500,trip.body.id);
    assert.equal((await call("/activity/finish","POST",{id:trip.body.id},a)).status,200);
    assert.equal((await call("/activity/finish","POST",{id:trip.body.id},a)).status,400);
    const afterWalk=(await call("/state","GET",undefined,a)).body.state.pets[0];
    assert.equal(afterWalk.energy,beforeWalk.energy-6);assert.equal(afterWalk.food,beforeWalk.food-5);
    assert.equal(afterWalk.joy,Math.min(100,beforeWalk.joy+14));assert.equal(afterWalk.care,beforeWalk.care+1);
    await call("/backups", "POST", {}, a);
    const copies = await call("/backups", "GET", undefined, a);
    assert.ok(copies.body.length);
    assert.equal(
      (await call("/backups/" + copies.body[0].id, "GET", undefined, b)).status,
      404,
    );
    // Repeated care must not reset the server's minute clock and freeze energy.
    const accountRow = svc.db
      .prepare("SELECT game FROM accounts WHERE username='alice'")
      .get();
    const oldTick = Date.now() - 30000;
    svc.db
      .prepare("UPDATE devices SET tick=? WHERE id=?")
      .run(oldTick, accountRow.game);
    await call("/command", "POST", { action: "sleep", pet: 0, value: true }, a);
    assert.equal(
      svc.db.prepare("SELECT tick FROM devices WHERE id=?").get(accountRow.game)
        .tick,
      oldTick,
    );
    const sleepingEnergy = (await call("/state", "GET", undefined, a)).body
      .state.pets[0].energy;
    svc.db
      .prepare("UPDATE devices SET tick=? WHERE id=?")
      .run(Date.now() - 61000, accountRow.game);
    assert.equal(
      (await call("/state", "GET", undefined, a)).body.state.pets[0].energy,
      sleepingEnergy + 1,
    );
    await call(
      "/command",
      "POST",
      { action: "sleep", pet: 0, value: false },
      a,
    );
    const h = await call("/account/hardware", "POST", { confirm: true }, a);
    assert.equal(h.status, 200);
    assert.ok(h.body.key);
    const headers = {
      "X-Device": h.body.id,
      Authorization: "Bearer " + h.body.key,
    };
    const sync = (body) => call("/device/sync", "POST", body, null, headers);
    const initial = freshState();
    initial.pets[0].species = 1;
    initial.pets[0].name = 2;
    let r = await sync({
      state: initial,
      protocol: 5,
      baseRevision: 0,
      localTag: "first",
      changed: false,
    });
    assert.equal(r.body.managed, true);
    assert.equal(r.body.state.pets[0].species, 5);
    let state = r.body.state,
      rev = r.body.revision;
    state.pets[0].food = 70;
    const beforeHardwareTick=svc.db.prepare('SELECT tick FROM devices WHERE id=?').get(accountRow.game).tick;
    r = await sync({
      state,
      protocol: 5,
      baseRevision: rev,
      localTag: "local-feed",
      changed: true,
    });
    assert.equal(r.body.state.pets[0].food, 70);
    const accepted = r.body.revision;
    assert.equal(svc.db.prepare('SELECT tick FROM devices WHERE id=?').get(accountRow.game).tick,beforeHardwareTick,'local hardware care must not reset the server clock');
    const retry = await sync({
      state,
      protocol: 5,
      baseRevision: rev,
      localTag: "local-feed",
      changed: true,
    });
    assert.equal(retry.body.revision, accepted, "retries are idempotent");
    await call("/command", "POST", { action: "feed", pet: 0 }, a);
    const pull = await sync({
      state: r.body.state,
      protocol: 5,
      baseRevision: accepted,
      localTag: "pull",
      changed: false,
    });
    assert.equal(pull.body.state.pets[0].food, 92, "web updates reach device");
    state.pets[0].food = 20;
    r = await sync({
      state,
      protocol: 5,
      baseRevision: rev,
      localTag: "offline-conflict",
      changed: true,
    });
    assert.equal(r.body.conflict, true);
    assert.equal(
      r.body.state.pets[0].food,
      92,
      "stale snapshot never overwrites cloud",
    );
    assert.ok((await call("/account", "GET", undefined, a)).body.events.length);
    const n = (await call("/backups", "GET", undefined, a)).body.length;
    await sync({
      state,
      protocol: 5,
      baseRevision: rev,
      localTag: "offline-conflict",
      changed: true,
    });
    assert.equal(
      (await call("/backups", "GET", undefined, a)).body.length,
      n,
      "retries do not multiply backups",
    );
    const pair = await sync({
      state,
      protocol: 5,
      baseRevision: r.body.revision,
      localTag: "pair",
      changed: false,
      pair: { role: 0, nonce: "01234567890123456789" },
    });
    assert.ok(pair.body.pair);
    const paired = await call("/pair", "POST", {
      code: new URL(pair.body.pair).hash.slice(6),
      label: "child",
    });
    const pending = await sync({
      state,
      protocol: 5,
      baseRevision: r.body.revision,
      localTag: "pair2",
      changed: false,
    });
    await sync({
      state,
      protocol: 5,
      baseRevision: r.body.revision,
      localTag: "pair3",
      changed: false,
      approve: pending.body.pending.id,
    });
    assert.equal(
      (await call("/state", "GET", undefined, paired.cookie)).body.state
        .pets[1],
      null,
    );
    assert.equal(
      (
        await call(
          "/account/hardware",
          "POST",
          { confirm: true },
          paired.cookie,
        )
      ).status,
      403,
    );
    await call("/account/hardware/" + h.body.id, "DELETE", {}, b);
    assert.equal(
      (
        await sync({
          state,
          protocol: 5,
          baseRevision: r.body.revision,
          localTag: "stillvalid",
          changed: false,
        })
      ).status,
      200,
    );
    await call("/account/hardware/" + h.body.id, "DELETE", {}, a);
    assert.equal((await sync({ state })).status, 401);
    const recovered = await call("/account/recover", "POST", {
      username: "alice",
      recovery: alice.body.recovery,
      password: "new secure passphrase",
    });
    assert.equal(recovered.status, 200);
    assert.equal((await call("/me", "GET", undefined, a)).status, 401);
    assert.equal(
      (
        await call("/account/recover", "POST", {
          username: "alice",
          recovery: alice.body.recovery,
          password,
        })
      ).status,
      400,
    );
    assert.equal(
      (
        await call("/account/login", "POST", {
          username: "alice",
          password: "wrong",
        })
      ).status,
      401,
    );
    const logged = await call("/account/login", "POST", {
      username: "alice",
      password: "new secure passphrase",
    });
    assert.equal(logged.status, 200);
    assert.equal(
      (await call("/state", "GET", undefined, logged.cookie)).body.state.pets[0]
        .food,
      92,
    );
    assert.equal(
      (await call("/account", "DELETE", { password: "wrong" }, logged.cookie))
        .status,
      403,
    );
    assert.equal(
      (
        await call(
          "/account",
          "DELETE",
          { password: "new secure passphrase" },
          logged.cookie,
        )
      ).status,
      200,
    );
    assert.equal(
      (await call("/state", "GET", undefined, logged.cookie)).status,
      401,
    );
    assert.equal(
      (await call("/state", "GET", undefined, paired.cookie)).status,
      401,
    );
    assert.equal((await call("/state", "GET", undefined, b)).status, 200);
  } finally {
    await new Promise((r) => server.close(r));
    svc.close();
    rmSync(dir, { recursive: true, force: true });
  }
});
