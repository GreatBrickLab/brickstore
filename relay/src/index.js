// BrickStore Sorting Cockpit — Cloudflare Workers + Durable Objects WebSocket Hibernation Relay
// Idle connections hibernate at $0 duration. Zero photos or tokens are ever stored on disk/R2/D1.

import { renderPhoneCameraHtml } from "./phone-ui.js";

export const MAX_BINARY_BYTES = 4 * 1024 * 1024; // 4 MB max JPEG frame
export const MAX_TEXT_BYTES = 64 * 1024;         // 64 KB max JSON command/status
const ID_RE = /^[A-Za-z0-9_-]{6,64}$/;
const TOKEN_RE = /^[A-Za-z0-9_-]{12,128}$/;

function jsonResponse(obj, status = 200) {
  return new Response(JSON.stringify(obj), {
    status,
    headers: {
      "content-type": "application/json; charset=utf-8",
      "cache-control": "no-store"
    }
  });
}

function validRoomId(id) {
  return typeof id === "string" && ID_RE.test(id);
}

function validToken(tok) {
  return typeof tok === "string" && TOKEN_RE.test(tok);
}

export class CameraRoom {
  constructor(ctx, env) {
    this.ctx = ctx;
    this.env = env;
    if (typeof ctx.setWebSocketAutoResponse === "function" && typeof globalThis.WebSocketRequestResponsePair === "function") {
      ctx.setWebSocketAutoResponse(new globalThis.WebSocketRequestResponsePair("ping", "pong"));
    }
  }

  activeDesktop() {
    const sockets = this.ctx.getWebSockets("desktop") || [];
    return sockets.length ? sockets[sockets.length - 1] : null;
  }

  roomToken() {
    const desk = this.activeDesktop();
    if (!desk) return null;
    const att = typeof desk.deserializeAttachment === "function" ? desk.deserializeAttachment() : null;
    return att && typeof att.token === "string" ? att.token : null;
  }

  async fetch(request) {
    const url = new URL(request.url);
    const parts = url.pathname.split("/").filter(Boolean);

    // POST /api/v1/snap/:roomId (future-proof native app single snap relay)
    if (request.method === "POST" && parts[0] === "api" && parts[1] === "v1" && parts[2] === "snap") {
      const token = (request.headers.get("X-BrickStore-Token") || url.searchParams.get("token") || "").trim();
      if (!validToken(token))
        return jsonResponse({ ok: false, error: "invalid or missing token" }, 401);
      const desk = this.activeDesktop();
      const expected = this.roomToken();
      if (!desk || !expected)
        return jsonResponse({ ok: false, error: "desktop not connected" }, 404);
      if (token !== expected)
        return jsonResponse({ ok: false, error: "invalid token" }, 403);
      const buf = await request.arrayBuffer();
      if (buf.byteLength === 0)
        return jsonResponse({ ok: false, error: "empty body" }, 400);
      if (buf.byteLength > MAX_BINARY_BYTES)
        return jsonResponse({ ok: false, error: "payload too large" }, 413);
      desk.send(buf);
      return jsonResponse({ ok: true, queued: true }, 200);
    }

    // WebSocket upgrade routes: /ws/desktop/:roomId or /ws/phone/:roomId
    if (parts[0] === "ws" && (parts[1] === "desktop" || parts[1] === "phone")) {
      const role = parts[1];
      const token = (url.searchParams.get("token") || request.headers.get("X-BrickStore-Token") || "").trim();
      if (!validToken(token))
        return jsonResponse({ ok: false, error: "invalid or missing token" }, 401);

      const upgrade = (request.headers.get("Upgrade") || "").toLowerCase();
      if (upgrade !== "websocket")
        return jsonResponse({ ok: false, error: "expected websocket upgrade" }, 426);

      if (role === "desktop") {
        const existing = this.ctx.getWebSockets("desktop") || [];
        const currentToken = this.roomToken();
        if (existing.length > 0 && currentToken && currentToken !== token) {
          return jsonResponse({ ok: false, error: "room token mismatch" }, 403);
        }
        // Replace stale desktop on reconnect with matching token
        for (const stale of existing) {
          try { stale.close(4000, "replaced"); } catch {}
        }
      } else {
        const desk = this.activeDesktop();
        const expected = this.roomToken();
        if (!desk || !expected)
          return jsonResponse({ ok: false, error: "desktop not connected" }, 404);
        if (token !== expected)
          return jsonResponse({ ok: false, error: "invalid token" }, 403);
      }

      const pair = new globalThis.WebSocketPair();
      const client = pair[0];
      const server = pair[1];
      this.ctx.acceptWebSocket(server, [role]);
      if (typeof server.serializeAttachment === "function") {
        server.serializeAttachment({ role, token });
      }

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
    const att = typeof ws.deserializeAttachment === "function" ? ws.deserializeAttachment() : null;
    const role = att && att.role ? att.role : "phone";

    if (typeof message === "string") {
      if (message === "ping") {
        try { ws.send("pong"); } catch {}
        return;
      }
      const byteLen = new TextEncoder().encode(message).byteLength;
      if (byteLen > MAX_TEXT_BYTES) {
        try { ws.send(JSON.stringify({ ok: false, error: "text message too large" })); } catch {}
        try { ws.close(1009, "message too big"); } catch {}
        return;
      }
      if (role === "phone") {
        const desk = this.activeDesktop();
        if (desk) {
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
      const desk = this.activeDesktop();
      if (desk) {
        try { desk.send(message); } catch {}
      }
    }
  }

  async webSocketClose(ws) {
    const att = typeof ws.deserializeAttachment === "function" ? ws.deserializeAttachment() : null;
    const role = att && att.role ? att.role : "phone";
    if (role === "desktop") {
      // Only close phones if no other active desktop replaced this one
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
      return new Response(renderPhoneCameraHtml(roomId), {
        status: 200,
        headers: {
          "content-type": "text/html; charset=utf-8",
          "cache-control": "no-store"
        }
      });
    }

    if (parts.length === 3 && parts[0] === "ws" && (parts[1] === "desktop" || parts[1] === "phone")) {
      const roomId = parts[2];
      if (!validRoomId(roomId))
        return jsonResponse({ ok: false, error: "invalid room id" }, 400);
      const id = env.CAMERA_ROOMS.idFromName(roomId);
      const stub = env.CAMERA_ROOMS.get(id);
      return stub.fetch(request);
    }

    if (request.method === "POST" && parts.length === 4 && parts[0] === "api" && parts[1] === "v1" && parts[2] === "snap") {
      const roomId = parts[3];
      if (!validRoomId(roomId))
        return jsonResponse({ ok: false, error: "invalid room id" }, 400);
      const id = env.CAMERA_ROOMS.idFromName(roomId);
      const stub = env.CAMERA_ROOMS.get(id);
      return stub.fetch(request);
    }

    return jsonResponse({ ok: false, error: "not found" }, 404);
  }
};
