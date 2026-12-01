import { test } from "node:test";
import assert from "node:assert/strict";
import { mkdtempSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { createHash } from "node:crypto";
import { createApp } from "./server.mjs";
const origin = "https://labs.giuseppelupo.net";
test("complete pairing, permissions, command lifecycle, activities and recovery", async () => {
  const sent = [];
  const dir = mkdtempSync(tmpdir() + "/tama-test-"),
    svc = createApp(dir, origin, {
      sendPush: async (sub, payload) => sent.push(JSON.parse(payload)),
    });
  svc.register("test-device", "test-device-key");
  const server = svc.app.listen(0, "127.0.0.1");
  await new Promise((r) => server.once("listening", r));
  const base = `http://127.0.0.1:${server.address().port}/tamagotchi/api`;
  const state = {
    version: "4.0.0",
    revision: 1,
    vacation: false,
    pets: [0, 1].map((i) => ({
      species: i,
      name: i,
      generation: 1,
      minutes: 15,
      care: 3,
      critical: 0,
      food: 85,
      joy: 80,
      clean: 75,
      energy: 70,
      health: 100,
      alive: true,
      sleeping: false,
    })),
  };
  let parent, child;
  const call = async (
    url,
    method = "GET",
    body,
    cookie = parent,
    extra = {},
  ) => {
    const r = await fetch(base + url, {
      method,
      headers: {
        "Content-Type": "application/json",
        Origin: origin,
        ...(cookie ? { Cookie: cookie } : {}),
        ...extra,
      },
      body: body === undefined ? undefined : JSON.stringify(body),
    });
    const text = await r.text();
    let data;
    try {
      data = JSON.parse(text);
    } catch {
      data = text;
    }
    return {
      status: r.status,
      data,
      cookie: r.headers.get("set-cookie")?.split(";")[0],
    };
  };
  const sync = (b) =>
    call("/device/sync", "POST", { state, ...b }, null, {
      "X-Device": "test-device",
      Authorization: "Bearer test-device-key",
    });
  async function pair(role, nonce) {
    let s = await sync({ pair: { role, nonce } });
    assert.equal(s.status, 200);
    const code = new URL(s.data.pair).hash.slice(6);
    const r = await call("/pair", "POST", { code, label: "Test" }, null);
    assert.equal(r.status, 200);
    const cookie = r.cookie;
    assert.equal((await call("/state", "GET", undefined, cookie)).status, 403);
    s = await sync({ pair: { role, nonce } });
    await sync({ approve: s.data.pending.id });
    assert.equal(
      (await call("/me", "GET", undefined, cookie)).data.approved,
      true,
    );
    await sync({ pair: { role, nonce } });
    assert.equal(
      (await call("/pair", "POST", { code }, null)).status,
      400,
      "spent QR cannot be reused after next device poll",
    );
    return cookie;
  }
  try {
    assert.equal(
      (await call("/device/sync", "POST", { state }, null)).status,
      401,
    );
    parent = await pair(-1, "parent-nonce-123456789");
    child = await pair(1, "child-nonce-123456789");
    assert.equal(
      (await call("/state", "GET", undefined, child)).data.state.pets[0],
      null,
    );
    assert.equal(
      (await call("/command", "POST", { action: "feed", pet: 0 }, child))
        .status,
      403,
    );
    assert.equal(
      (
        await call(
          "/command",
          "POST",
          { action: "reset", pet: 1, confirm: true },
          child,
        )
      ).status,
      403,
    );
    assert.equal(
      (
        await call("/command", "POST", { action: "wash", pet: 0 }, parent, {
          Origin: "https://evil.invalid",
        })
      ).status,
      403,
    );
    let c = await call("/command", "POST", { action: "wash", pet: 1 }, child);
    assert.equal(c.status, 200);
    assert.equal(
      (await call("/command", "POST", { action: "wash", pet: 0 })).status,
      409,
    );
    let s = await sync();
    assert.equal(s.data.command.id, c.data.id);
    assert.equal(s.data.command.generation, 1);
    assert.equal(
      (await sync()).data.command.id,
      c.data.id,
      "resends same command until persisted ack",
    );
    state.pets[1].clean = 100;
    await sync({ ack: c.data.id, result: "ok" });
    assert.equal((await sync()).data.command, null);
    assert.equal(
      (await call("/commands/" + c.data.id, "GET", undefined, child)).data
        .status,
      "done",
    );
    c = await call("/command", "POST", { action: "feed", pet: 0 });
    svc.db
      .prepare("UPDATE commands SET expires=? WHERE id=?")
      .run(Date.now() - 100, c.data.id);
    await sync();
    assert.equal((await call("/commands/" + c.data.id)).data.status, "expired");
    await sync({ ack: c.data.id, result: "ok" });
    assert.equal(
      (await call("/commands/" + c.data.id)).data.status,
      "done",
      "late ack resolves uncertainty",
    );
    let a = await call(
      "/activity/start",
      "POST",
      { pet: 1, kind: "tea" },
      child,
    );
    assert.equal(a.status, 200);
    assert.equal(
      (await call("/activity/finish", "POST", { id: a.data.id }, child)).status,
      400,
    );
    await call("/activity/cancel", "POST", { id: a.data.id }, child);
    a = await call("/activity/start", "POST", { pet: 1, kind: "stars" }, child);
    assert.equal(a.status, 200);
    svc.db
      .prepare("UPDATE activities SET started=? WHERE id=?")
      .run(Date.now() - 21000, a.data.id);
    state.pets[1].generation++;
    await sync();
    assert.equal(
      (
        await call(
          "/activity/finish",
          "POST",
          { id: a.data.id, score: 9 },
          child,
        )
      ).status,
      409,
    );
    await call("/activity/cancel", "POST", { id: a.data.id }, child);
    a = await call("/activity/start", "POST", { pet: 1, kind: "stars" }, child);
    svc.db
      .prepare("UPDATE activities SET started=? WHERE id=?")
      .run(Date.now() - 21000, a.data.id);
    c = await call(
      "/activity/finish",
      "POST",
      { id: a.data.id, score: 99 },
      child,
    );
    assert.equal(c.status, 200);
    assert.equal((await sync()).data.command.score, 10);
    await sync({ ack: c.data.id });
    assert.equal(
      (await call("/activity/finish", "POST", { id: a.data.id }, child)).status,
      400,
    );
    assert.equal((await call("/backups", "GET", undefined, child)).status, 403);
    const backups = (await call("/backups")).data;
    assert.ok(backups.length);
    const exported = (await call("/backups/" + backups[0].id)).data;
    assert.equal((await call("/backups/import", "POST", exported)).status, 200);
    const bad = structuredClone(exported);
    bad.state.pets[0].food = 999;
    assert.equal((await call("/backups/import", "POST", bad)).status, 400);
    assert.equal(
      (
        await call("/command", "POST", {
          action: "restore",
          pet: 0,
          backup: backups[0].id,
        })
      ).status,
      400,
    );
    c = await call("/command", "POST", {
      action: "restore",
      pet: 0,
      backup: backups[0].id,
      confirm: true,
    });
    assert.equal((await sync()).data.command.state.pets.length, 2);
    await sync({ ack: c.data.id });
    assert.equal(
      (
        await call("/prefs", "POST", {
          enabled: true,
          threshold: 20,
          quietStart: 0,
          quietEnd: 8,
        })
      ).data.quietStart,
      0,
    );
    assert.equal(
      (
        await call("/push", "POST", {
          endpoint: "https://127.0.0.1/",
          keys: { auth: "a", p256dh: "b" },
        })
      ).status,
      400,
    );
    c = await call("/command", "POST", { action: "wash", pet: 1 }, child);
    const id = (await call("/me", "GET", undefined, child)).data.id;
    await call("/family/" + id, "DELETE", {});
    assert.equal((await sync()).data.command, null);
    assert.equal((await call("/state", "GET", undefined, child)).status, 401);
    await call("/push", "POST", {
      endpoint: "https://fcm.googleapis.com/test",
      keys: { auth: "test", p256dh: "test" },
    });
    await call("/prefs", "POST", {
      enabled: true,
      threshold: 20,
      quietStart: 0,
      quietEnd: 0,
    });
    state.pets[0].food = 10;
    await sync();
    await new Promise((r) => setImmediate(r));
    assert.equal(sent.length, 1, "low need sends one push");
    await sync();
    assert.equal(sent.length, 1, "cooldown prevents repeated alerts");
    state.vacation = true;
    state.pets[1].food = 10;
    await sync();
    assert.equal(sent.length, 1, "vacation suppresses alerts");
    state.vacation = false;
    const hour = Number(
      new Intl.DateTimeFormat("en-GB", {
        timeZone: "Europe/Rome",
        hour: "2-digit",
        hourCycle: "h23",
      }).format(new Date()),
    );
    await call("/prefs", "POST", {
      enabled: true,
      threshold: 20,
      quietStart: hour,
      quietEnd: (hour + 1) % 24,
    });
    await sync();
    assert.equal(sent.length, 1, "quiet hours suppress alerts");
    svc.db.prepare("UPDATE devices SET seen=0").run();
    assert.equal(
      (await call("/command", "POST", { action: "feed", pet: 0 })).status,
      409,
    );
    assert.equal((await call("/state")).data.online, false);
  } finally {
    await new Promise((r) => server.close(r));
    svc.close();
    rmSync(dir, { recursive: true, force: true });
  }
});
