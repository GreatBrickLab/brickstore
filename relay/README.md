# BrickStore Phone Camera Relay (Cloudflare Workers + Durable Objects)

Zero-firewall, HTTPS-native WebSocket relay for BrickStore Sorting Cockpit's Phone Camera.
Uses the **Durable Objects WebSocket Hibernation API** so idle rooms cost **$0 duration**, stores **zero** photos or plaintext tokens on disk/R2/D1, and separates the desktop private key from the phone QR pairing token.

## Security Model
- **Two secrets (H1/H2):** Desktop generates a private `desktopKey` (never in the QR) and a `pairToken` (in the QR). Only SHA-256 hashes are held in DO memory and compared in constant time.
- **1 phone per room + rate limits (H3):** Second phone gets `409 Conflict`; phone messages capped at 5/sec and binary photos at 2/sec.
- **Edge checks before DO (H4):** Route, room ID, secret format, Origin, and Content-Length are validated in the Worker before any Durable Object is instantiated.
- **Strict security headers (H5):** Per-response CSP nonces, HSTS, `X-Content-Type-Options: nosniff`, `X-Frame-Options: DENY`, `Referrer-Policy: no-referrer`, `Permissions-Policy`, and `X-Robots-Tag: noindex, nofollow`.
- **Timeouts (M6):** 30-minute idle close and 12-hour max session lifetime.

## Run Tests Locally
```bash
cd relay
npm test
```

## Deploying Later (When Approved)
1. Install Wrangler (`npm i -g wrangler`) and authenticate (`wrangler login`).
2. Before going public, review spend controls in Cloudflare **Dashboard → Billing → Spend Management → Edit the spending limit** (on both the Workers row and the Durable Objects row).
   - **Important:** Cloudflare spending limits are **account-wide** (not per Worker — hitting a limit pauses every Worker/DO on the account) and do **not** stop messages on WebSockets that are already open.
3. Deploy to **staging first** (`brickstore-cam-staging.gbl.rocks`):
   ```bash
   wrangler deploy --env staging
   ```
4. Enter `https://brickstore-cam-staging.gbl.rocks` in BrickStore's **Phone QR → Cloud Relay** URL field to test. Only deploy `--env production` (`cam.paidtosort.com`) after explicit owner approval.
