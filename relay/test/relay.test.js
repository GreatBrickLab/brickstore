import test from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import worker, {
  CameraRoom,
  MAX_BINARY_BYTES,
  MAX_TEXT_BYTES,
  IDLE_TIMEOUT_MS,
  MAX_SESSION_MS,
  sha256Hex,
  timingSafeEqualHex,
} from "../src/index.js";

class MockWebSocket {
  constructor() {
    this.sent = [];
    this.closed = null;
    this._attachment = null;
    this.peer = null;
  }
  send(data) { this.sent.push(data); }
  close(code = 1000, reason = "") { this.closed = { code, reason }; }
  serializeAttachment(obj) { this._attachment = structuredClone(obj); }
  deserializeAttachment() { return this._attachment; }
}

class MockWebSocketPair {
  constructor() {
    const client = new MockWebSocket();
    const server = new MockWebSocket();
    client.peer = server;
    server.peer = client;
    this[0] = client;
    this[1] = server;
  }
}

globalThis.WebSocketPair = MockWebSocketPair;
globalThis.WebSocketRequestResponsePair = class {
  constructor(req, res) { this.req = req; this.res = res; }
};

class MockDOState {
  constructor() {
    this.sockets = [];
    this.autoResp = null;
    this.alarmAt = null;
    this.kv = new Map();
    this.storage = {
      setAlarm: async (ts) => { this.alarmAt = ts; },
      deleteAlarm: async () => { this.alarmAt = null; },
      get: async (k) => this.kv.get(k),
      put: async (k, v) => { this.kv.set(k, structuredClone(v)); },
      delete: async (k) => this.kv.delete(k),
    };
  }
  setWebSocketAutoResponse(pair) { this.autoResp = pair; }
  acceptWebSocket(ws, tags = []) {
    ws._tags = tags;
    this.sockets.push(ws);
  }
  getWebSockets(tag) {
    return this.sockets.filter(s => !s.closed && (!tag || (s._tags && s._tags.includes(tag))));
  }
}

function makeEnv() {
  const rooms = new Map();
  let doLookups = 0;
  return {
    rooms,
    get doLookups() { return doLookups; },
    CAMERA_ROOMS: {
      idFromName(name) { doLookups += 1; return name; },
      get(id) {
        if (!rooms.has(id)) {
          const state = new MockDOState();
          rooms.set(id, { state, obj: new CameraRoom(state, {}) });
        }
        return rooms.get(id).obj;
      },
    },
  };
}

const OrigResponse = globalThis.Response;
globalThis.Response = class extends OrigResponse {
  constructor(body, init) {
    if (init && init.status === 101) {
      super(null, { status: 200 });
      this._status = 101;
      this.webSocket = init.webSocket;
    } else {
      super(body, init);
    }
  }
  get status() { return this._status ?? super.status; }
};

function assertSecurityHeaders(res, expectNonce = false) {
  assert.equal(res.headers.get("strict-transport-security"), "max-age=31536000; includeSubDomains");
  assert.equal(res.headers.get("x-content-type-options"), "nosniff");
  assert.equal(res.headers.get("x-frame-options"), "DENY");
  assert.equal(res.headers.get("referrer-policy"), "no-referrer");
  assert.equal(res.headers.get("permissions-policy"), "camera=(self), microphone=(), geolocation=()");
  assert.equal(res.headers.get("x-robots-tag"), "noindex, nofollow");
  assert.equal(res.headers.get("cache-control"), "no-store");
  const csp = res.headers.get("content-security-policy") || "";
  assert.match(csp, /frame-ancestors 'none'/);
  if (expectNonce) {
    assert.match(csp, /script-src 'nonce-[A-Za-z0-9_-]+'/);
    assert.match(csp, /style-src 'nonce-[A-Za-z0-9_-]+'/);
  }
}

test("H5 + M1 + M2: Security headers, per-response CSP nonces, history.replaceState, bounded reconnect", async () => {
  const env = makeEnv();
  const h = await worker.fetch(new Request("https://brickstore-cam-staging.gbl.rocks/health"), env);
  assert.equal(h.status, 200);
  assertSecurityHeaders(h, false);

  const r1 = await worker.fetch(new Request("https://brickstore-cam-staging.gbl.rocks/s/room_abc123?k=pair_aaaaaaaaaaaaaaaa"), env);
  const r2 = await worker.fetch(new Request("https://brickstore-cam-staging.gbl.rocks/s/room_abc123?k=pair_aaaaaaaaaaaaaaaa"), env);
  assert.equal(r1.status, 200);
  assertSecurityHeaders(r1, true);
  assertSecurityHeaders(r2, true);

  const csp1 = r1.headers.get("content-security-policy");
  const csp2 = r2.headers.get("content-security-policy");
  assert.notEqual(csp1, csp2, "CSP nonces must be unique per response");

  const html = await r1.text();
  assert.match(html, /history\.replaceState/);
  assert.match(html, /TERMINAL_CLOSE_CODES/);
  assert.match(html, /MAX_RECONNECT_ATTEMPTS/);
  assert.doesNotMatch(html, /style="/, "No inline style attributes under strict style-src nonce CSP");

  // Error responses also carry security headers
  const bad = await worker.fetch(new Request("https://brickstore-cam-staging.gbl.rocks/s/bad"), env);
  assert.equal(bad.status, 400);
  assertSecurityHeaders(bad, false);
});

test("H4 + M3 + M5: Edge validation blocks bad/anonymous requests BEFORE touching any Durable Object", async () => {
  const env = makeEnv();
  const host = "https://brickstore-cam-staging.gbl.rocks";

  // Missing desktop secrets -> 401, 0 DO lookups
  const noAuth = await worker.fetch(new Request(`${host}/ws/desktop/room_123456`, {
    headers: { Upgrade: "websocket" },
  }), env);
  assert.equal(noAuth.status, 401);
  assertSecurityHeaders(noAuth);

  // Desktop with browser Origin -> 403, 0 DO lookups
  const crossDesk = await worker.fetch(new Request(`${host}/ws/desktop/room_123456`, {
    headers: {
      Upgrade: "websocket",
      Origin: "https://evil.example",
      "X-BrickStore-Desktop-Key": "desk_aaaaaaaaaaaaaaaa",
      "X-BrickStore-Pair-Token": "pair_bbbbbbbbbbbbbbbb",
    },
  }), env);
  assert.equal(crossDesk.status, 403);

  // Phone with missing or wrong Origin -> 403, 0 DO lookups
  const badOrigin = await worker.fetch(new Request(`${host}/ws/phone/room_123456?token=pair_bbbbbbbbbbbbbbbb`, {
    headers: { Upgrade: "websocket", Origin: "https://evil.example" },
  }), env);
  assert.equal(badOrigin.status, 403);

  // Snap with ?token= query param -> 400, 0 DO lookups
  const snapQuery = await worker.fetch(new Request(`${host}/api/v1/snap/room_123456?token=pair_bbbbbbbbbbbbbbbb`, {
    method: "POST",
    headers: { "Content-Length": "4" },
    body: new Uint8Array([1, 2, 3, 4]),
  }), env);
  assert.equal(snapQuery.status, 400);

  // Snap missing Content-Length -> 411, 0 DO lookups
  const snapNoCl = await worker.fetch(new Request(`${host}/api/v1/snap/room_123456`, {
    method: "POST",
    headers: { "X-BrickStore-Token": "pair_bbbbbbbbbbbbbbbb" },
  }), env);
  assert.equal(snapNoCl.status, 411);

  // Snap >4 MB Content-Length -> 413, 0 DO lookups
  const snapHugeCl = await worker.fetch(new Request(`${host}/api/v1/snap/room_123456`, {
    method: "POST",
    headers: {
      "X-BrickStore-Token": "pair_bbbbbbbbbbbbbbbb",
      "Content-Length": String(MAX_BINARY_BYTES + 1),
    },
  }), env);
  assert.equal(snapHugeCl.status, 413);

  assert.equal(env.doLookups, 0, "Invalid requests must never instantiate a Durable Object");
});

test("H1 + H2 + H3 + M5 + M6: Two secrets, hashed/constant-time auth, 1-phone cap, rate limits, streaming cap, timeouts", async () => {
  const env = makeEnv();
  const host = "https://brickstore-cam-staging.gbl.rocks";
  const room = "room_987654";
  const deskKey = "desk_aaaaaaaaaaaaaaaa";
  const pairTok = "pair_bbbbbbbbbbbbbbbb";

  // Verify constant-time hash helpers
  const h1 = await sha256Hex(deskKey);
  const h2 = await sha256Hex(pairTok);
  assert.equal(timingSafeEqualHex(h1, h1), true);
  assert.equal(timingSafeEqualHex(h1, h2), false);

  // 1) Desktop connects with distinct desktopKey + pairToken
  const deskRes = await worker.fetch(new Request(`${host}/ws/desktop/${room}`, {
    headers: {
      Upgrade: "websocket",
      "X-BrickStore-Desktop-Key": deskKey,
      "X-BrickStore-Pair-Token": pairTok,
    },
  }), env);
  assert.equal(deskRes.status, 101);
  const deskServer = deskRes.webSocket.peer;
  const doEntry = env.rooms.get(room);

  // Attachment stores ONLY SHA-256 hashes, never plaintext secrets
  const att = deskServer.deserializeAttachment();
  assert.equal(att.desktopKeyHash, h1);
  assert.equal(att.pairTokenHash, h2);
  assert.equal(att.desktopKey, undefined);
  assert.equal(att.pairToken, undefined);

  // 2) H2: QR holder tries to claim desktop using pairToken -> 403!
  const hijackRes = await worker.fetch(new Request(`${host}/ws/desktop/${room}`, {
    headers: {
      Upgrade: "websocket",
      "X-BrickStore-Desktop-Key": pairTok,
      "X-BrickStore-Pair-Token": "pair_cccccccccccccccc",
    },
  }), env);
  assert.equal(hijackRes.status, 403);
  assert.equal(deskServer.closed, null, "Real desktop must not be kicked by QR holder");

  // 3) Phone with valid pairToken & matching Origin connects
  const phoneRes = await worker.fetch(new Request(`${host}/ws/phone/${room}?token=${pairTok}`, {
    headers: { Upgrade: "websocket", Origin: host },
  }), env);
  assert.equal(phoneRes.status, 101);
  const phoneServer = phoneRes.webSocket.peer;
  assert.deepEqual(JSON.parse(deskServer.sent[0]), { type: "phone_connected" });

  // 4) H3: Second phone in same room rejected with 409 Conflict
  const phone2Res = await worker.fetch(new Request(`${host}/ws/phone/${room}?token=${pairTok}`, {
    headers: { Upgrade: "websocket", Origin: host },
  }), env);
  assert.equal(phone2Res.status, 409);

  // 5) Binary JPEG relay + H3 photo rate limit (max 2/sec)
  const fakeJpeg = new Uint8Array([0xff, 0xd8, 0xff, 0xe0, 1, 2, 3, 4]).buffer;
  await doEntry.obj.webSocketMessage(phoneServer, fakeJpeg);
  await doEntry.obj.webSocketMessage(phoneServer, fakeJpeg);
  const countAfterTwo = deskServer.sent.length;
  await doEntry.obj.webSocketMessage(phoneServer, fakeJpeg); // 3rd in same second -> rate-limited!
  assert.equal(deskServer.sent.length, countAfterTwo);
  assert.match(phoneServer.sent[phoneServer.sent.length - 1], /rate limit/);

  // 6) Text command relay + H3 text rate limit (max 5/sec)
  for (let i = 0; i < 5; i++) {
    await doEntry.obj.webSocketMessage(phoneServer, JSON.stringify({ type: "command", action: "plus_one" }));
  }
  const countAfterFive = deskServer.sent.length;
  await doEntry.obj.webSocketMessage(phoneServer, JSON.stringify({ type: "command", action: "plus_one" }));
  assert.equal(deskServer.sent.length, countAfterFive);

  // 7) M5: POST /api/v1/snap/:roomId with header token + Content-Length works
  const snapOk = await worker.fetch(new Request(`${host}/api/v1/snap/${room}`, {
    method: "POST",
    headers: { "X-BrickStore-Token": pairTok, "Content-Length": "8" },
    body: fakeJpeg,
  }), env);
  assert.equal(snapOk.status, 200);
  assertSecurityHeaders(snapOk);

  // 8) M6: Idle timeout closes both desktop & phone with 1001 idle_timeout
  const futureIdle = doEntry.state.kv.get("roomSession").lastActivityAt + IDLE_TIMEOUT_MS + 1000;
  const closed = await doEntry.obj.checkTimeouts(futureIdle);
  assert.equal(closed, true);
  assert.deepEqual(deskServer.closed, { code: 1001, reason: "idle_timeout" });
  assert.deepEqual(phoneServer.closed, { code: 1001, reason: "idle_timeout" });

  // 9) M6: Max session lifetime (12h) closes active room with session_expired
  const env2 = makeEnv();
  const d2 = await worker.fetch(new Request(`${host}/ws/desktop/${room}`, {
    headers: {
      Upgrade: "websocket",
      "X-BrickStore-Desktop-Key": deskKey,
      "X-BrickStore-Pair-Token": pairTok,
    },
  }), env2);
  const d2Server = d2.webSocket.peer;
  const sess2 = env2.rooms.get(room).state.kv.get("roomSession");
  sess2.lastActivityAt = sess2.createdAt + MAX_SESSION_MS; // active, but >12h old
  env2.rooms.get(room).state.kv.set("roomSession", sess2);
  const expired = await env2.rooms.get(room).obj.checkTimeouts(sess2.createdAt + MAX_SESSION_MS + 1000);
  assert.equal(expired, true);
  assert.deepEqual(d2Server.closed, { code: 1001, reason: "session_expired" });
});

test("M4: wrangler.toml disables workers_dev and preview_urls and defines staging route", () => {
  const toml = readFileSync(new URL("../wrangler.toml", import.meta.url), "utf8");
  assert.match(toml, /workers_dev\s*=\s*false/);
  assert.match(toml, /preview_urls\s*=\s*false/);
  assert.match(toml, /brickstore-cam-staging\.gbl\.rocks/);
});

const HOST = "https://brickstore-cam-staging.gbl.rocks";
const DK = "desk_aaaaaaaaaaaaaaaa";
const PT = "pair_bbbbbbbbbbbbbbbb";

function desktopReq(room, key = DK, pair = PT, query = "") {
  return new Request(`${HOST}/ws/desktop/${room}${query}`, {
    headers: { Upgrade: "websocket", "X-BrickStore-Desktop-Key": key, "X-BrickStore-Pair-Token": pair },
  });
}

test("iOS camera: phone UI renders startCamBtn, no inline style, strict nonce CSP; camera fallbacks + play()", async () => {
  const env = makeEnv();
  const res = await worker.fetch(new Request(`${HOST}/s/room_abc123?k=${PT}`), env);
  assert.equal(res.status, 200);
  const html = await res.text();
  assert.match(html, /<button id="startCamBtn" class="hidden" type="button">Tap to Start Camera<\/button>/);
  assert.doesNotMatch(html, /\sstyle="/);
  const nonce = (res.headers.get("content-security-policy").match(/script-src 'nonce-([A-Za-z0-9_-]+)'/) || [])[1];
  assert.ok(nonce);
  assert.match(html, new RegExp(`<style nonce="${nonce}">`));
  assert.match(html, new RegExp(`<script nonce="${nonce}">`));
  assert.match(html, /#startCamBtn \{/);
  assert.equal(res.headers.get("permissions-policy"), "camera=(self), microphone=(), geolocation=()");

  assert.match(html, /if \(!navigator\.mediaDevices \|\| !navigator\.mediaDevices\.getUserMedia\)/);
  assert.match(html, /Camera API unavailable in this browser\. Open in Safari or Chrome\./);
  assert.match(html, /\{ video: \{ facingMode: "environment" \}, audio: false \}/);
  assert.match(html, /\{ video: true, audio: false \}/);
  assert.match(html, /await video\.play\(\)\.catch\(\(\) => \{\}\)/);
  assert.match(html, /stopPreviousTracks\(\)/);
  assert.match(html, /setTimeout\(r, 700\)/);
  assert.match(html, /"Tap Start Camera \(" \+ errName \+ "\)"/);
  assert.match(html, /startCamBtn\.addEventListener\("click", \(\) => \{ startCamera\(true\); \}\)/);
  assert.match(html, /if \(!track \|\| !video\.videoWidth\) \{ startCamera\(true\); return; \}/);
  assert.match(html, /JSON\.stringify\(\{ type: "keepalive" \}\)/);
});

test("Pre-prod 3: desktop WS rejects secrets in the query string with 400 before any DO lookup", async () => {
  const env = makeEnv();
  for (const q of [`?desktopKey=${DK}`, `?pairToken=${PT}`, `?k=${PT}`, `?token=${PT}`]) {
    const res = await worker.fetch(desktopReq("room_q_12345", DK, PT, q), env);
    assert.equal(res.status, 400, q);
  }
  assert.equal(env.doLookups, 0);
  const ok = await worker.fetch(desktopReq("room_q_12345"), env);
  assert.equal(ok.status, 101);
});

test("Pre-prod 2: desktop key hash persists across desktop disconnect; other key rejected until session end", async () => {
  const env = makeEnv();
  const room = "room_persist1";
  const d1 = await worker.fetch(desktopReq(room), env);
  assert.equal(d1.status, 101);
  const d1s = d1.webSocket.peer;
  const stored = env.rooms.get(room).state.kv.get("roomSession");
  assert.equal(stored.desktopKeyHash, await sha256Hex(DK));
  assert.equal(JSON.stringify(stored).includes(DK), false, "plaintext key never stored");

  d1s.close(1006, "network");
  await env.rooms.get(room).obj.webSocketClose(d1s);
  assert.ok(env.rooms.get(room).state.kv.get("roomSession"));

  const attacker = await worker.fetch(desktopReq(room, "desk_zzzzzzzzzzzzzzzz", "pair_yyyyyyyyyyyyyyyy"), env);
  assert.equal(attacker.status, 403);

  const again = await worker.fetch(desktopReq(room), env);
  assert.equal(again.status, 101);

  const sess = env.rooms.get(room).state.kv.get("roomSession");
  assert.equal(await env.rooms.get(room).obj.checkTimeouts(sess.lastActivityAt + IDLE_TIMEOUT_MS + 1), true);
  assert.equal(env.rooms.get(room).state.kv.has("roomSession"), false);
  const fresh = await worker.fetch(desktopReq(room, "desk_zzzzzzzzzzzzzzzz", "pair_yyyyyyyyyyyyyyyy"), env);
  assert.equal(fresh.status, 101);
});

test("Pre-prod 1: keepalive refreshes lastActivityAt without forwarding; 12 h max lifetime still enforced", async () => {
  const env = makeEnv();
  const room = "room_keepalive";
  const d = await worker.fetch(desktopReq(room), env);
  const ds = d.webSocket.peer;
  const ph = await worker.fetch(new Request(`${HOST}/ws/phone/${room}?token=${PT}`, {
    headers: { Upgrade: "websocket", Origin: HOST },
  }), env);
  assert.equal(ph.status, 101);
  const ps = ph.webSocket.peer;
  const entry = env.rooms.get(room);

  const before = entry.state.kv.get("roomSession");
  const quietAt = before.createdAt - 20 * 60 * 1000;
  before.lastActivityAt = quietAt;
  entry.state.kv.set("roomSession", before);
  const deskSent = ds.sent.length;
  await entry.obj.webSocketMessage(ps, JSON.stringify({ type: "keepalive" }));
  const after = entry.state.kv.get("roomSession");
  assert.ok(after.lastActivityAt > quietAt);
  assert.equal(ds.sent.length, deskSent, "keepalive not forwarded to desktop");
  assert.equal(await entry.obj.checkTimeouts(after.lastActivityAt + IDLE_TIMEOUT_MS - 1000), false);

  const aged = entry.state.kv.get("roomSession");
  aged.createdAt = Date.now() - MAX_SESSION_MS - 1000;
  aged.lastActivityAt = Date.now();
  entry.state.kv.set("roomSession", aged);
  await entry.obj.webSocketMessage(ps, JSON.stringify({ type: "keepalive" }));
  assert.equal(ds.closed && ds.closed.reason, "session_expired");
  assert.equal(ps.closed && ps.closed.reason, "session_expired");
});
