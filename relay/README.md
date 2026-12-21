# BrickStore Phone Camera Relay (Cloudflare Workers + Durable Objects)

Zero-firewall, HTTPS-native WebSocket relay for BrickStore Sorting Cockpit's Phone Camera.
Uses the **Durable Objects WebSocket Hibernation API** so idle rooms cost **$0 duration**, and stores **zero** photos or pairing tokens on disk/R2/D1.

## Endpoints
- `GET /health` — health check (`{ ok: true, version: "1", mode: "websocket-hibernation" }`)
- `GET /s/:roomId?k=<token>` — HTTPS mobile phone camera web UI
- `GET /ws/desktop/:roomId?token=<token>` — desktop WebSocket
- `GET /ws/phone/:roomId?token=<token>` — phone WebSocket
- `POST /api/v1/snap/:roomId` (`X-BrickStore-Token`) — optional single-JPEG snap relay

## Run Tests Locally
```bash
cd relay
npm test
```

## Deploying Later (When Approved)
1. Install Wrangler (`npm i -g wrangler`) and authenticate (`wrangler login`).
2. In the Cloudflare Dashboard → **Billing → Spend limits**, set a monthly spend cap on Workers & Durable Objects before going public.
3. Deploy from `relay/`:
   ```bash
   wrangler deploy
   ```
4. Point a custom domain (e.g. `cam.paidtosort.com`) to the Worker in Cloudflare Workers → Settings → Domains & Routes, then enter `https://cam.paidtosort.com` in BrickStore's **Phone QR → Relay URL**.
