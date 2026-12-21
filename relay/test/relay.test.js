import test from "node:test";
import assert from "node:assert/strict";
import worker, { CameraRoom, MAX_BINARY_BYTES, MAX_TEXT_BYTES } from "../src/index.js";

// Lightweight faithful mock of Cloudflare's Durable Object WebSocket Hibernation API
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
  return {
    rooms,
    CAMERA_ROOMS: {
      idFromName(name) { return name; },
      get(id) {
        if (!rooms.has(id)) {
          const state = new MockDOState();
          rooms.set(id, { state, obj: new CameraRoom(state, {}) });
        }
        return rooms.get(id).obj;
      }
    }
  };
}

// Node's Response rejects status 101, so patch Response only for status 101 in test harness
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

test("GET /health returns hibernation mode metadata", async () => {
  const env = makeEnv();
  const res = await worker.fetch(new Request("https://cam.example.com/health"), env);
  assert.equal(res.status, 200);
  const body = await res.json();
  assert.deepEqual(body, { ok: true, version: "1", mode: "websocket-hibernation" });
});

test("GET /s/:roomId serves mobile phone camera HTML UI", async () => {
  const env = makeEnv();
  const res = await worker.fetch(new Request("https://cam.example.com/s/room_abc123?k=secretToken123456"), env);
  assert.equal(res.status, 200);
  assert.match(res.headers.get("content-type"), /text\/html/);
  const html = await res.text();
  assert.match(html, /BrickStore Phone Camera/);
  assert.match(html, /\/ws\/phone\//);
  assert.match(html, /Auto-Barcode/);
  assert.match(html, /Next Drawer/);

  const bad = await worker.fetch(new Request("https://cam.example.com/s/bad"), env);
  assert.equal(bad.status, 400);
});

test("Room pairing, token rejection, binary JPEG & JSON relay, size caps, and desktop disconnect", async () => {
  const env = makeEnv();
  const room = "room_987654";
  const token = "secretToken_987654321";

  // 1) Missing/bad token rejected
  const noTok = await worker.fetch(new Request(`https://cam.example.com/ws/desktop/${room}`, {
    headers: { Upgrade: "websocket" }
  }), env);
  assert.equal(noTok.status, 401);

  // 2) Desktop connects cleanly
  const deskRes = await worker.fetch(new Request(`https://cam.example.com/ws/desktop/${room}?token=${token}`, {
    headers: { Upgrade: "websocket" }
  }), env);
  assert.equal(deskRes.status, 101);
  const deskServer = deskRes.webSocket.peer;
  const doEntry = env.rooms.get(room);
  assert.ok(doEntry.state.autoResp, "WebSocket ping/pong auto-response configured");

  // 3) Phone with wrong token rejected (403)
  const badPhone = await worker.fetch(new Request(`https://cam.example.com/ws/phone/${room}?token=wrongToken_123456`, {
    headers: { Upgrade: "websocket" }
  }), env);
  assert.equal(badPhone.status, 403);

  // 4) Phone with matching token connects & desktop notified
  const phoneRes = await worker.fetch(new Request(`https://cam.example.com/ws/phone/${room}?token=${token}`, {
    headers: { Upgrade: "websocket" }
  }), env);
  assert.equal(phoneRes.status, 101);
  const phoneServer = phoneRes.webSocket.peer;
  assert.equal(deskServer.sent.length, 1);
  assert.deepEqual(JSON.parse(deskServer.sent[0]), { type: "phone_connected" });

  // 5) Binary JPEG frame relayed phone -> desktop byte-for-byte
  const fakeJpeg = new Uint8Array([0xff, 0xd8, 0xff, 0xe0, 1, 2, 3, 4]).buffer;
  await doEntry.obj.webSocketMessage(phoneServer, fakeJpeg);
  assert.equal(deskServer.sent.length, 2);
  assert.deepEqual(new Uint8Array(deskServer.sent[1]), new Uint8Array(fakeJpeg));

  // 6) JSON command phone -> desktop & recognition result desktop -> phone
  const cmd = JSON.stringify({ type: "command", action: "plus_one" });
  await doEntry.obj.webSocketMessage(phoneServer, cmd);
  assert.equal(deskServer.sent[2], cmd);

  const result = JSON.stringify({ partId: "3001", partName: "Brick 2 x 4", confidence: 0.96, activeDrawer: "A0064" });
  await doEntry.obj.webSocketMessage(deskServer, result);
  assert.equal(phoneServer.sent[0], result);

  // 7) POST /api/v1/snap/:roomId relays JPEG and enforces token + size cap
  const snapBad = await worker.fetch(new Request(`https://cam.example.com/api/v1/snap/${room}`, {
    method: "POST",
    headers: { "X-BrickStore-Token": "wrongToken_123456" },
    body: fakeJpeg
  }), env);
  assert.equal(snapBad.status, 403);

  const snapOk = await worker.fetch(new Request(`https://cam.example.com/api/v1/snap/${room}`, {
    method: "POST",
    headers: { "X-BrickStore-Token": token },
    body: fakeJpeg
  }), env);
  assert.equal(snapOk.status, 200);
  assert.deepEqual(await snapOk.json(), { ok: true, queued: true });
  assert.equal(deskServer.sent.length, 4);

  // 8) Oversized binary frame (>4 MB) rejected with 1009 and NOT relayed
  const huge = new Uint8Array(MAX_BINARY_BYTES + 1).buffer;
  const beforeCount = deskServer.sent.length;
  await doEntry.obj.webSocketMessage(phoneServer, huge);
  assert.equal(deskServer.sent.length, beforeCount);
  assert.equal(phoneServer.closed.code, 1009);

  // Reconnect a second phone to test >64 KB text rejection & desktop disconnect cleanup
  const phone2Res = await worker.fetch(new Request(`https://cam.example.com/ws/phone/${room}?token=${token}`, {
    headers: { Upgrade: "websocket" }
  }), env);
  assert.equal(phone2Res.status, 101);
  const phone2Server = phone2Res.webSocket.peer;

  // Oversized text (>64 KB) rejected with 1009
  const phone3Res = await worker.fetch(new Request(`https://cam.example.com/ws/phone/${room}?token=${token}`, {
    headers: { Upgrade: "websocket" }
  }), env);
  const phone3Server = phone3Res.webSocket.peer;
  await doEntry.obj.webSocketMessage(phone3Server, "x".repeat(MAX_TEXT_BYTES + 10));
  assert.equal(phone3Server.closed.code, 1009);

  // 9) Desktop reconnect with matching token replaces stale desktop cleanly (4000)
  const desk2Res = await worker.fetch(new Request(`https://cam.example.com/ws/desktop/${room}?token=${token}`, {
    headers: { Upgrade: "websocket" }
  }), env);
  assert.equal(desk2Res.status, 101);
  assert.equal(deskServer.closed.code, 4000);
  const desk2Server = desk2Res.webSocket.peer;

  // 10) When desktop leaves, connected phones close cleanly with 1001 desktop_disconnected
  desk2Server.close(1000, "bye");
  await doEntry.obj.webSocketClose(desk2Server);
  assert.deepEqual(phone2Server.closed, { code: 1001, reason: "desktop_disconnected" });
});
