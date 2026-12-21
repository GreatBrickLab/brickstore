// BrickStore Sorting Cockpit — Cloudflare Workers + Durable Objects WebSocket Hibernation Relay
// Hardened per security review (H1-H5, M1-M6):
// - Two distinct secrets: desktopKey (private, never in QR) & pairToken (QR/phone only), stored as SHA-256 hashes
// - Constant-time hash verification; 1 active phone per room; per-socket rate limits; idle & max-session timeouts
// - Edge validation (route, roomId, key/token format, Origin, Content-Length) BEFORE touching any Durable Object
// - Strict security headers + per-response CSP nonces on every response

import { renderPhoneCameraHtml } from "./phone-ui.js";

export const MAX_BINARY_BYTES = 4 * 1024 * 1024;       // 4 MB max JPEG frame
export const MAX_TEXT_BYTES = 64 * 1024;               // 64 KB max JSON command/status
export const MAX_TEXT_PER_SEC = 5;                     // H3: max 5 text cmds/sec per phone
export const MAX_PHOTOS_PER_SEC = 2;                   // H3: max 2 binary photos/sec per phone
export const IDLE_TIMEOUT_MS = 30 * 60 * 1000;         // M6: 30 min idle close
export const MAX_SESSION_MS = 12 * 60 * 60 * 1000;     // M6: 12 hr max session lifetime

const ID_RE = /^[A-Za-z0-9_-]{6,64}$/;
const SECRET_RE = /^[A-Za-z0-9_-]{16,128}$/;

function generateNonce() {
  const bytes = new Uint8Array(16);
  crypto.getRandomValues(bytes);
  let bin = "";
  for (let i = 0; i < bytes.length; i++) bin += String.fromCharCode(bytes[i]);
  return btoa(bin).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/g, "");
}

function securityHeaders(cspNonce = null) {
  const csp = cspNonce
    ? `default-src 'none'; script-src 'nonce-${cspNonce}'; style-src 'nonce-${cspNonce}'; connect-src 'self'; img-src 'self' blob: data:; media-src 'self' blob:; frame-ancestors 'none'; base-uri 'none'; form-action 'none'`
    : "default-src 'none'; frame-ancestors 'none'; base-uri 'none'; form-action 'none'";
  return {
    "content-security-policy": csp,
    "strict-transport-security": "max-age=31536000; includeSubDomains",
    "x-content-type-options": "nosniff",
    "x-frame-options": "DENY",
    "referrer-policy": "no-referrer",
    "permissions-policy": "camera=(self), microphone=(), geolocation=()",
    "x-robots-tag": "noindex, nofollow",
    "cache-control": "no-store",
  };
}

function jsonResponse(obj, status = 200) {
  return new Response(JSON.stringify(obj), {
    status,
    headers: {
      "content-type": "application/json; charset=utf-8",
      ...securityHeaders(null),
    },
  });
}

function validRoomId(id) {
  return typeof id === "string" && ID_RE.test(id);
}

function validSecret(s) {
  return typeof s === "string" && SECRET_RE.test(s);
}

export async function sha256Hex(value) {
  const data = new TextEncoder().encode(value);
  const digest = await crypto.subtle.digest("SHA-256", data);
  const bytes = new Uint8Array(digest);
  let hex = "";
  for (let i = 0; i < bytes.length; i++) hex += bytes[i].toString(16).padStart(2, "0");
  return hex;
}

export function timingSafeEqualHex(a, b) {
  if (typeof a !== "string" || typeof b !== "string" || a.length !== b.length || a.length === 0)
    return false;
  const enc = new TextEncoder();
  const ba = enc.encode(a);
  const bb = enc.encode(b);
  if (typeof crypto !== "undefined" && crypto.subtle && typeof crypto.subtle.timingSafeEqual === "function") {
    return crypto.subtle.timingSafeEqual(ba, bb);
  }
  let diff = 0;
  for (let i = 0; i < ba.length; i++) diff |= ba[i] ^ bb[i];
  return diff === 0;
}

// Desktop secrets are accepted ONLY via headers (query-string secrets are rejected at the edge).
function extractDesktopSecrets(request) {
  const desktopKey = (request.headers.get("X-BrickStore-Desktop-Key") || "").trim();
  const pairToken = (request.headers.get("X-BrickStore-Pair-Token") || "").trim();
  return { desktopKey, pairToken };
}

const DESKTOP_QUERY_SECRET_KEYS = ["desktopKey", "pairToken", "k", "token"];

function hasDesktopQuerySecret(url) {
  return DESKTOP_QUERY_SECRET_KEYS.some(k => url.searchParams.has(k));
}

async function readStreamWithLimit(request, maxBytes) {
  if (!request.body || typeof request.body.getReader !== "function") {
    const buf = await request.arrayBuffer();
    if (buf.byteLength > maxBytes) return { tooLarge: true, buffer: null };
    return { tooLarge: false, buffer: buf };
  }
  const reader = request.body.getReader();
  const chunks = [];
  let total = 0;
  while (true) {
    const { done, value } = await reader.read();
    if (done) break;
    if (value) {
      total += value.byteLength;
      if (total > maxBytes) {
        try { await reader.cancel(); } catch {}
        return { tooLarge: true, buffer: null };
      }
      chunks.push(value);
    }
  }
  const out = new Uint8Array(total);
  let offset = 0;
  for (const c of chunks) {
    out.set(c, offset);
    offset += c.byteLength;
  }
  return { tooLarge: false, buffer: out.buffer };
}

export class CameraRoom {
  constructor(ctx, env) {
    this.ctx = ctx;
    this.env = env;
    this._rates = new WeakMap();
    if (typeof ctx.setWebSocketAutoResponse === "function" && typeof globalThis.WebSocketRequestResponsePair === "function") {
      ctx.setWebSocketAutoResponse(new globalThis.WebSocketRequestResponsePair("ping", "pong"));
    }
  }

  activeDesktop() {
    const sockets = this.ctx.getWebSockets("desktop") || [];
    return sockets.length ? sockets[sockets.length - 1] : null;
  }

  getAttachment(ws) {
    return ws && typeof ws.deserializeAttachment === "function" ? ws.deserializeAttachment() : null;
  }

  setAttachment(ws, obj) {
    if (ws && typeof ws.serializeAttachment === "function") ws.serializeAttachment(obj);
  }

  // Room session record (hashes only, never plaintext secrets). Survives hibernation and
  // desktop disconnects; deleted only when the session ends (idle_timeout / session_expired).
  async loadSession() {
    const st = this.ctx.storage;
    if (!st || typeof st.get !== "function") return null;
    try { return (await st.get("roomSession")) || null; } catch { return null; }
  }

  async saveSession(session) {
    const st = this.ctx.storage;
    if (!st || typeof st.put !== "function") return;
    try { await st.put("roomSession", session); } catch {}
  }

  async endSession(reason) {
    for (const phone of this.ctx.getWebSockets("phone") || []) {
      try { phone.close(1001, reason); } catch {}
    }
    for (const desk of this.ctx.getWebSockets("desktop") || []) {
      try { desk.close(1001, reason); } catch {}
    }
    const st = this.ctx.storage;
    if (st && typeof st.delete === "function") {
      try { await st.delete("roomSession"); } catch {}
    }
    if (st && typeof st.deleteAlarm === "function") {
      try { await st.deleteAlarm(); } catch {}
    }
  }

  sessionEndReason(session, nowMs) {
    if (!session) return null;
    if (nowMs - session.createdAt >= MAX_SESSION_MS) return "session_expired";
    if (nowMs - session.lastActivityAt >= IDLE_TIMEOUT_MS) return "idle_timeout";
    return null;
  }

  async touchSession(nowMs) {
    const session = await this.loadSession();
    if (session) {
      session.lastActivityAt = nowMs;
      await this.saveSession(session);
    }
    await this.scheduleAlarm(nowMs, session);
  }

  async scheduleAlarm(nowMs, session = undefined) {
    const st = this.ctx.storage;
    if (!st || typeof st.setAlarm !== "function") return;
    if (session === undefined) session = await this.loadSession();
    if (!session) return;
    // Wake at the earlier of idle expiry and hard 12 h expiry.
    const next = Math.min(session.lastActivityAt + IDLE_TIMEOUT_MS, session.createdAt + MAX_SESSION_MS);
    try { await st.setAlarm(Math.max(next, nowMs + 1000)); } catch {}
  }

  async checkTimeouts(nowMs = Date.now()) {
    const session = await this.loadSession();
    const reason = this.sessionEndReason(session, nowMs);
    if (reason) {
      await this.endSession(reason);
      return true;
    }
    return false;
  }

  async alarm() {
    const nowMs = Date.now();
    if (await this.checkTimeouts(nowMs)) return;
    // Not expired yet (activity happened after the alarm was set): reschedule.
    await this.scheduleAlarm(nowMs);
  }

  checkRateLimit(ws, isBinary, nowMs) {
    let rec = this._rates.get(ws);
    if (!rec) {
      rec = { textTs: [], binTs: [], violations: 0 };
      this._rates.set(ws, rec);
    }
    const cutoff = nowMs - 1000;
    const arr = isBinary ? rec.binTs : rec.textTs;
    while (arr.length && arr[0] <= cutoff) arr.shift();
    const limit = isBinary ? MAX_PHOTOS_PER_SEC : MAX_TEXT_PER_SEC;
    if (arr.length >= limit) {
      rec.violations += 1;
      return { allowed: false, shouldClose: rec.violations >= 3 };
    }
    arr.push(nowMs);
    return { allowed: true, shouldClose: false };
  }

  async fetch(request) {
    const url = new URL(request.url);
    const parts = url.pathname.split("/").filter(Boolean);
    const nowMs = Date.now();

    // POST /api/v1/snap/:roomId (header X-BrickStore-Token only, M5 streaming cap)
    if (request.method === "POST" && parts[0] === "api" && parts[1] === "v1" && parts[2] === "snap") {
      if (url.searchParams.has("token") || url.searchParams.has("k"))
        return jsonResponse({ ok: false, error: "token query parameter not allowed; use X-BrickStore-Token header" }, 400);
      const token = (request.headers.get("X-BrickStore-Token") || "").trim();
      if (!validSecret(token))
        return jsonResponse({ ok: false, error: "invalid or missing token" }, 401);
      const desk = this.activeDesktop();
      const deskAtt = this.getAttachment(desk);
      if (!desk || !deskAtt || !deskAtt.pairTokenHash)
        return jsonResponse({ ok: false, error: "desktop not connected" }, 404);
      const tokenHash = await sha256Hex(token);
      if (!timingSafeEqualHex(tokenHash, deskAtt.pairTokenHash))
        return jsonResponse({ ok: false, error: "invalid token" }, 403);

      const { tooLarge, buffer } = await readStreamWithLimit(request, MAX_BINARY_BYTES);
      if (tooLarge)
        return jsonResponse({ ok: false, error: "payload too large" }, 413);
      if (!buffer || buffer.byteLength === 0)
        return jsonResponse({ ok: false, error: "empty body" }, 400);

      deskAtt.lastActivityAt = nowMs;
      this.setAttachment(desk, deskAtt);
      await this.touchSession(nowMs);
      desk.send(buffer);
      return jsonResponse({ ok: true, queued: true }, 200);
    }

    // WebSocket upgrade routes: /ws/desktop/:roomId or /ws/phone/:roomId
    if (parts[0] === "ws" && (parts[1] === "desktop" || parts[1] === "phone")) {
      const role = parts[1];
      const upgrade = (request.headers.get("Upgrade") || "").toLowerCase();
      if (upgrade !== "websocket")
        return jsonResponse({ ok: false, error: "expected websocket upgrade" }, 426);

      let attachment;
      if (role === "desktop") {
        if (hasDesktopQuerySecret(url))
          return jsonResponse({ ok: false, error: "desktop secrets must be sent in headers" }, 400);
        const { desktopKey, pairToken } = extractDesktopSecrets(request);
        if (!validSecret(desktopKey) || !validSecret(pairToken))
          return jsonResponse({ ok: false, error: "invalid or missing desktopKey/pairToken" }, 401);
        if (desktopKey === pairToken)
          return jsonResponse({ ok: false, error: "desktopKey and pairToken must be distinct" }, 400);

        const desktopKeyHash = await sha256Hex(desktopKey);
        const pairTokenHash = await sha256Hex(pairToken);

        // Persisted room ownership: survives desktop disconnects until the session ends.
        let session = await this.loadSession();
        if (session && this.sessionEndReason(session, nowMs)) {
          await this.endSession(this.sessionEndReason(session, nowMs));
          session = null;
        }
        if (session && !timingSafeEqualHex(desktopKeyHash, session.desktopKeyHash))
          return jsonResponse({ ok: false, error: "room key mismatch" }, 403);

        const existing = this.ctx.getWebSockets("desktop") || [];
        if (existing.length > 0) {
          const curAtt = this.getAttachment(existing[existing.length - 1]);
          if (!session && (!curAtt || !timingSafeEqualHex(desktopKeyHash, curAtt.desktopKeyHash))) {
            return jsonResponse({ ok: false, error: "room key mismatch" }, 403);
          }
          for (const stale of existing) {
            try { stale.close(4000, "replaced"); } catch {}
          }
        }
        const createdAt = session ? session.createdAt : nowMs;
        await this.saveSession({ desktopKeyHash, pairTokenHash, createdAt, lastActivityAt: nowMs });
        attachment = {
          role: "desktop",
          desktopKeyHash,
          pairTokenHash,
          createdAt,
          lastActivityAt: nowMs,
        };
      } else {
        const token = (url.searchParams.get("token") || request.headers.get("X-BrickStore-Token") || "").trim();
        if (!validSecret(token))
          return jsonResponse({ ok: false, error: "invalid or missing token" }, 401);

        const desk = this.activeDesktop();
        const deskAtt = this.getAttachment(desk);
        if (!desk || !deskAtt || !deskAtt.pairTokenHash)
          return jsonResponse({ ok: false, error: "desktop not connected" }, 404);

        const tokenHash = await sha256Hex(token);
        if (!timingSafeEqualHex(tokenHash, deskAtt.pairTokenHash))
          return jsonResponse({ ok: false, error: "invalid token" }, 403);

        // H3: Cap at 1 active phone per room
        const existingPhones = this.ctx.getWebSockets("phone") || [];
        if (existingPhones.length >= 1)
          return jsonResponse({ ok: false, error: "room already has an active phone" }, 409);

        attachment = {
          role: "phone",
          createdAt: nowMs,
          lastActivityAt: nowMs,
        };
      }

      const pair = new globalThis.WebSocketPair();
      const client = pair[0];
      const server = pair[1];
      this.ctx.acceptWebSocket(server, [role]);
      this.setAttachment(server, attachment);
      await this.scheduleAlarm(nowMs);

      if (role === "phone") {
        const desk = this.activeDesktop();
        if (desk) {
          try { desk.send(JSON.stringify({ type: "phone_connected" })); } catch {}
        }
      }

      return new Response(null, { status: 101, webSocket: client });
    }

    return jsonResponse({ ok: false, error: "not found" }, 404);
  }

  async webSocketMessage(ws, message) {
    const nowMs = Date.now();
    if (await this.checkTimeouts(nowMs))
      return;

    const att = this.getAttachment(ws);
    const role = att && att.role ? att.role : "phone";
    if (att) {
      att.lastActivityAt = nowMs;
      this.setAttachment(ws, att);
    }
    await this.touchSession(nowMs);

    if (typeof message === "string") {
      if (message === "ping") {
        try { ws.send("pong"); } catch {}
        return;
      }
      if (message.length <= 64) {
        let parsed = null;
        try { parsed = JSON.parse(message); } catch {}
        if (parsed && typeof parsed === "object" && parsed.type === "keepalive") {
          // Refresh room activity without forwarding to the peer.
          await this.touchSession(nowMs);
          return;
        }
      }
      const byteLen = new TextEncoder().encode(message).byteLength;
      if (byteLen > MAX_TEXT_BYTES) {
        try { ws.send(JSON.stringify({ ok: false, error: "text message too large" })); } catch {}
        try { ws.close(1009, "message too big"); } catch {}
        return;
      }
      if (role === "phone") {
        const rl = this.checkRateLimit(ws, false, nowMs);
        if (!rl.allowed) {
          try { ws.send(JSON.stringify({ ok: false, error: "rate limit exceeded" })); } catch {}
          if (rl.shouldClose) { try { ws.close(1008, "rate_limit"); } catch {} }
          return;
        }
        const desk = this.activeDesktop();
        if (desk) {
          const dAtt = this.getAttachment(desk);
          if (dAtt) { dAtt.lastActivityAt = nowMs; this.setAttachment(desk, dAtt); }
          await this.touchSession(nowMs);
          try { desk.send(message); } catch {}
        }
      } else {
        for (const phone of this.ctx.getWebSockets("phone") || []) {
          try { phone.send(message); } catch {}
        }
      }
      return;
    }

    // Binary frame (JPEG photo from phone -> desktop)
    const byteLen = message instanceof ArrayBuffer ? message.byteLength : (message && message.byteLength) || 0;
    if (byteLen > MAX_BINARY_BYTES) {
      try { ws.send(JSON.stringify({ ok: false, error: "photo exceeds 4 MB limit" })); } catch {}
      try { ws.close(1009, "message too big"); } catch {}
      return;
    }
    if (role === "phone") {
      const rl = this.checkRateLimit(ws, true, nowMs);
      if (!rl.allowed) {
        try { ws.send(JSON.stringify({ ok: false, error: "photo rate limit exceeded" })); } catch {}
        if (rl.shouldClose) { try { ws.close(1008, "rate_limit"); } catch {} }
        return;
      }
      const desk = this.activeDesktop();
      if (desk) {
        const dAtt = this.getAttachment(desk);
        if (dAtt) { dAtt.lastActivityAt = nowMs; this.setAttachment(desk, dAtt); }
        try { desk.send(message); } catch {}
      }
    }
  }

  async webSocketClose(ws) {
    const att = this.getAttachment(ws);
    const role = att && att.role ? att.role : "phone";
    if (role === "desktop") {
      const remaining = (this.ctx.getWebSockets("desktop") || []).filter(s => s !== ws);
      if (remaining.length === 0) {
        for (const phone of this.ctx.getWebSockets("phone") || []) {
          try { phone.close(1001, "desktop_disconnected"); } catch {}
        }
      }
    } else {
      const desk = this.activeDesktop();
      if (desk) {
        try { desk.send(JSON.stringify({ type: "phone_disconnected" })); } catch {}
      }
    }
  }

  async webSocketError(ws) {
    await this.webSocketClose(ws);
  }
}

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    const parts = url.pathname.split("/").filter(Boolean);

    if (request.method === "GET" && url.pathname === "/health") {
      return jsonResponse({ ok: true, version: "1", mode: "websocket-hibernation" });
    }

    if (request.method === "GET" && parts.length === 2 && parts[0] === "s") {
      const roomId = parts[1];
      if (!validRoomId(roomId))
        return jsonResponse({ ok: false, error: "invalid room id" }, 400);
      const nonce = generateNonce();
      return new Response(renderPhoneCameraHtml(roomId, nonce), {
        status: 200,
        headers: {
          "content-type": "text/html; charset=utf-8",
          ...securityHeaders(nonce),
        },
      });
    }

    // H4 + M3: Validate route, roomId, Upgrade, secrets, and Origin at the edge BEFORE touching DO
    if (request.method === "GET" && parts.length === 3 && parts[0] === "ws" && (parts[1] === "desktop" || parts[1] === "phone")) {
      const role = parts[1];
      const roomId = parts[2];
      if (!validRoomId(roomId))
        return jsonResponse({ ok: false, error: "invalid room id" }, 400);

      const upgrade = (request.headers.get("Upgrade") || "").toLowerCase();
      if (upgrade !== "websocket")
        return jsonResponse({ ok: false, error: "expected websocket upgrade" }, 426);

      const origin = request.headers.get("Origin");
      if (role === "desktop") {
        if (hasDesktopQuerySecret(url))
          return jsonResponse({ ok: false, error: "desktop secrets must be sent in headers" }, 400);
        // Desktop (Qt) sends no Origin; reject cross-site browser Origins
        if (origin !== null && origin !== "")
          return jsonResponse({ ok: false, error: "browser origin not allowed on desktop route" }, 403);
        const { desktopKey, pairToken } = extractDesktopSecrets(request);
        if (!validSecret(desktopKey) || !validSecret(pairToken))
          return jsonResponse({ ok: false, error: "invalid or missing desktopKey/pairToken" }, 401);
        if (desktopKey === pairToken)
          return jsonResponse({ ok: false, error: "desktopKey and pairToken must be distinct" }, 400);
      } else {
        // M3: Phone connections must carry exact same-origin header
        if (!origin || origin !== url.origin)
          return jsonResponse({ ok: false, error: "invalid or missing origin" }, 403);
        const token = (url.searchParams.get("token") || request.headers.get("X-BrickStore-Token") || "").trim();
        if (!validSecret(token))
          return jsonResponse({ ok: false, error: "invalid or missing token" }, 401);
      }

      const id = env.CAMERA_ROOMS.idFromName(roomId);
      const stub = env.CAMERA_ROOMS.get(id);
      return stub.fetch(request);
    }

    // H4 + M5: Validate roomId, header-only token, and Content-Length BEFORE touching DO
    if (request.method === "POST" && parts.length === 4 && parts[0] === "api" && parts[1] === "v1" && parts[2] === "snap") {
      const roomId = parts[3];
      if (!validRoomId(roomId))
        return jsonResponse({ ok: false, error: "invalid room id" }, 400);
      if (url.searchParams.has("token") || url.searchParams.has("k"))
        return jsonResponse({ ok: false, error: "token query parameter not allowed; use X-BrickStore-Token header" }, 400);
      const token = (request.headers.get("X-BrickStore-Token") || "").trim();
      if (!validSecret(token))
        return jsonResponse({ ok: false, error: "invalid or missing token" }, 401);
      const clHeader = request.headers.get("Content-Length");
      if (clHeader === null || !/^\d+$/.test(clHeader.trim()))
        return jsonResponse({ ok: false, error: "Content-Length header required" }, 411);
      const cl = Number(clHeader.trim());
      if (cl <= 0)
        return jsonResponse({ ok: false, error: "empty body" }, 400);
      if (cl > MAX_BINARY_BYTES)
        return jsonResponse({ ok: false, error: "payload too large" }, 413);

      const id = env.CAMERA_ROOMS.idFromName(roomId);
      const stub = env.CAMERA_ROOMS.get(id);
      return stub.fetch(request);
    }

    return jsonResponse({ ok: false, error: "not found" }, 404);
  },
};
