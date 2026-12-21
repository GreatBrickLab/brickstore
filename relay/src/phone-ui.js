// Mobile Phone Camera Web UI served over HTTPS by the Cloudflare Worker relay.
// Strict CSP with per-response cryptographic nonces (no inline style attributes).

export function renderPhoneCameraHtml(roomId, nonce) {
  const safeRoom = String(roomId).replace(/[^A-Za-z0-9_-]/g, "");
  const safeNonce = String(nonce).replace(/[^A-Za-z0-9+/_=-]/g, "");
  return `<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no" />
  <meta name="referrer" content="no-referrer" />
  <title>BrickStore Phone Camera</title>
  <style nonce="${safeNonce}">
    :root { --bg:#0d1117; --card:#161b22; --navy:#033D4F; --gold:#EEAC28; --ok:#22c55e; --err:#f87171; --txt:#e6edf3; --muted:#8b949e; }
    * { box-sizing:border-box; -webkit-tap-highlight-color:transparent; }
    html,body { margin:0; height:100%; background:var(--bg); color:var(--txt); font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif; overflow:hidden; }
    .app { display:flex; flex-direction:column; height:100%; }
    .top { display:flex; align-items:center; justify-content:space-between; gap:8px; padding:8px 12px; background:var(--card); border-bottom:1px solid #30363d; }
    .pill { font-size:12px; font-weight:700; padding:4px 9px; border-radius:999px; background:#21262d; color:var(--muted); }
    .pill.ok { background:#143627; color:#4ade80; }
    .pill.err { background:#3b1619; color:var(--err); }
    .drawer { font-size:12px; font-weight:700; color:var(--gold); }
    .stage { position:relative; flex:1; background:#000; overflow:hidden; display:flex; align-items:center; justify-content:center; }
    video { width:100%; height:100%; object-fit:cover; }
    .flash { position:absolute; inset:0; background:#fff; opacity:0; pointer-events:none; transition:opacity .12s; }
    .flash.on { opacity:.55; }
    #startCamBtn { position:absolute; left:50%; top:50%; transform:translate(-50%,-50%); z-index:3; background:#EEAC28; color:#111827; border:2px solid #fff; border-radius:12px; padding:14px 22px; font-size:16px; font-weight:800; box-shadow:0 4px 18px rgba(0,0,0,.45); }
    .toast { position:absolute; left:12px; right:12px; bottom:12px; background:rgba(13,17,23,.88); border:1px solid #30363d; border-radius:10px; padding:8px 12px; font-size:13px; display:flex; justify-content:space-between; align-items:center; gap:8px; }
    .conf { color:var(--gold); font-weight:700; }
    .hidden { display:none; }
    .controls { background:var(--card); border-top:1px solid #30363d; padding:10px 12px 14px; display:flex; flex-direction:column; gap:8px; }
    .row { display:flex; align-items:center; justify-content:space-between; gap:6px; flex-wrap:wrap; }
    button { background:#21262d; color:var(--txt); border:1px solid #30363d; border-radius:8px; padding:8px 10px; font-size:13px; font-weight:700; cursor:pointer; }
    button.active { background:var(--navy); border-color:var(--gold); color:#fff; }
    .shutter-wrap { display:flex; align-items:center; justify-content:center; gap:14px; }
    #shutterBtn { width:70px; height:70px; border-radius:50%; background:var(--gold); color:#111827; border:4px solid #fff; font-size:14px; font-weight:800; }
    #shutterBtn:active { transform:scale(.94); }
    input[type="range"] { flex:1; accent-color:var(--gold); }
  </style>
</head>
<body>
  <div class="app">
    <div class="top">
      <span id="statusPill" class="pill">Connecting…</span>
      <span id="drawerLbl" class="drawer">Drawer: —</span>
      <span id="queueLbl" class="pill">Queue: 0</span>
      <button id="retryBtn" class="hidden">Retry</button>
    </div>
    <div class="stage" id="stage">
      <video id="video" autoplay playsinline muted></video>
      <div id="flash" class="flash"></div>
      <button id="startCamBtn" class="hidden" type="button">Tap to Start Camera</button>
      <div class="toast" id="resultToast">
        <span id="resultText">Tap Snap or press Volume/Bluetooth shutter</span>
        <span id="confText" class="conf"></span>
      </div>
    </div>
    <div class="controls">
      <div class="row">
        <button data-zoom="1" class="zbtn active">1×</button>
        <button data-zoom="2" class="zbtn">2×</button>
        <button data-zoom="3" class="zbtn">3×</button>
        <input id="zoomSlider" type="range" min="1" max="5" step="0.1" value="1" aria-label="Zoom" />
        <button id="torchBtn">Torch</button>
        <button id="barcodeBtn">Auto-Barcode</button>
      </div>
      <div class="shutter-wrap">
        <button id="plusOneBtn">+1</button>
        <button id="undoBtn">Undo</button>
        <button id="shutterBtn" aria-label="Snap Part">SNAP</button>
        <button id="nextDrawerBtn">Next Drawer</button>
      </div>
    </div>
  </div>
  <canvas id="canvas" class="hidden"></canvas>
  <script nonce="${safeNonce}">
    const ROOM_ID = ${JSON.stringify(safeRoom)};
    const params = new URLSearchParams(location.search);
    const TOKEN = params.get("k") || params.get("token") || (location.hash ? location.hash.slice(1) : "");
    // M1: Strip token from URL and browser history immediately on load
    if (location.search || location.hash) {
      try { history.replaceState(null, "", location.pathname); } catch {}
    }

    const statusPill = document.getElementById("statusPill");
    const drawerLbl = document.getElementById("drawerLbl");
    const queueLbl = document.getElementById("queueLbl");
    const retryBtn = document.getElementById("retryBtn");
    const resultText = document.getElementById("resultText");
    const confText = document.getElementById("confText");
    const video = document.getElementById("video");
    const canvas = document.getElementById("canvas");
    const flash = document.getElementById("flash");
    const zoomSlider = document.getElementById("zoomSlider");
    const torchBtn = document.getElementById("torchBtn");
    const barcodeBtn = document.getElementById("barcodeBtn");
    const startCamBtn = document.getElementById("startCamBtn");

    let ws = null, track = null, torchOn = false, barcodeOn = false, pendingFrames = [];
    let pinchStartDist = 0, pinchStartZoom = 1, lastBarcode = "", lastBarcodeAt = 0;
    let reconnectAttempts = 0, reconnectTimer = null, everOpened = false;
    const MAX_RECONNECT_ATTEMPTS = 5;
    const TERMINAL_CLOSE_CODES = new Set([1001, 1008, 4001, 4003, 4004, 4009]);

    function setStatus(txt, cls) {
      statusPill.textContent = txt;
      statusPill.className = "pill" + (cls ? " " + cls : "");
    }
    function beep(freq) {
      try {
        const ac = new (window.AudioContext || window.webkitAudioContext)();
        const o = ac.createOscillator(), g = ac.createGain();
        o.frequency.value = freq || 880;
        g.gain.value = 0.08;
        o.connect(g); g.connect(ac.destination);
        o.start(); o.stop(ac.currentTime + 0.07);
      } catch {}
    }
    function pulseFeedback() {
      flash.classList.add("on");
      setTimeout(() => flash.classList.remove("on"), 110);
      if (navigator.vibrate) navigator.vibrate(25);
      beep(920);
    }

    async function applyZoom(z) {
      z = Math.max(1, Math.min(5, Number(z) || 1));
      zoomSlider.value = String(z);
      document.querySelectorAll(".zbtn").forEach(b => b.classList.toggle("active", Math.abs(Number(b.dataset.zoom) - z) < 0.15));
      if (!track) return;
      const caps = track.getCapabilities ? track.getCapabilities() : {};
      if (caps.zoom) {
        const clamped = Math.max(caps.zoom.min, Math.min(caps.zoom.max, z));
        try { await track.applyConstraints({ advanced: [{ zoom: clamped }] }); } catch {}
      }
    }

    let cameraStarting = false;
    let cameraAutoRetried = false;

    function stopPreviousTracks() {
      const prev = video.srcObject;
      if (prev && typeof prev.getTracks === "function") {
        prev.getTracks().forEach(t => { try { t.stop(); } catch {} });
      }
      video.srcObject = null;
      track = null;
    }

    function showCameraProblem(errName) {
      // Keep the relay connection pill green; put the camera prompt on the button + toast.
      if (!(ws && ws.readyState === WebSocket.OPEN)) setStatus("Camera not started", "err");
      startCamBtn.textContent = "Tap to Start Camera";
      startCamBtn.classList.remove("hidden");
      resultText.textContent = "Tap Start Camera (" + errName + ")";
      confText.textContent = "";
    }

    async function requestStream() {
      const attempts = [
        { video: { facingMode: { ideal: "environment" }, width: { ideal: 1280 }, height: { ideal: 960 } }, audio: false },
        { video: { facingMode: "environment" }, audio: false },
        { video: true, audio: false }
      ];
      let lastErr = null;
      for (const c of attempts) {
        try {
          return await navigator.mediaDevices.getUserMedia(c);
        } catch (e) {
          lastErr = e;
          const n = e && e.name ? e.name : "";
          if (n === "NotAllowedError" || n === "SecurityError") break;
        }
      }
      throw lastErr || new Error("CameraError");
    }

    async function startCamera(fromUserGesture, isAutoRetry) {
      if (cameraStarting) return false;
      if (!navigator.mediaDevices || !navigator.mediaDevices.getUserMedia) {
        startCamBtn.classList.add("hidden");
        if (!(ws && ws.readyState === WebSocket.OPEN)) setStatus("Camera unavailable", "err");
        resultText.textContent = "Camera API unavailable in this browser. Open in Safari or Chrome.";
        return false;
      }
      cameraStarting = true;
      try {
        stopPreviousTracks();
        const stream = await requestStream();
        video.setAttribute("playsinline", "");
        video.muted = true;
        video.srcObject = stream;
        track = stream.getVideoTracks()[0] || null;
        await video.play().catch(() => {});
        startCamBtn.classList.add("hidden");
        resultText.textContent = "Tap Snap or press Volume/Bluetooth shutter";
        return true;
      } catch (e) {
        const errName = (e && e.name) ? e.name : "CameraError";
        if (!fromUserGesture && !isAutoRetry && !cameraAutoRetried) {
          // iOS Code Scanner may still be releasing the camera during handoff: retry once.
          cameraAutoRetried = true;
          cameraStarting = false;
          await new Promise(r => setTimeout(r, 700));
          return startCamera(false, true);
        }
        showCameraProblem(errName);
        return false;
      } finally {
        cameraStarting = false;
      }
    }

    function stopReconnect(message) {
      if (reconnectTimer) { clearTimeout(reconnectTimer); reconnectTimer = null; }
      setStatus(message, "err");
      retryBtn.classList.remove("hidden");
    }

    function connectWs() {
      if (!TOKEN) { stopReconnect("Missing pairing token"); return; }
      retryBtn.classList.add("hidden");
      const proto = location.protocol === "https:" ? "wss:" : "ws:";
      ws = new WebSocket(proto + "//" + location.host + "/ws/phone/" + encodeURIComponent(ROOM_ID) + "?token=" + encodeURIComponent(TOKEN));
      ws.binaryType = "arraybuffer";
      ws.onopen = () => {
        everOpened = true;
        reconnectAttempts = 0;
        setStatus("Connected (Relay)", "ok");
        flushQueue();
      };
      ws.onclose = (ev) => {
        // M2: Stop retrying on desktop-closed, auth/policy failures, or max attempts
        if (ev.reason === "desktop_disconnected" || ev.reason === "session_expired" || ev.reason === "idle_timeout") {
          stopReconnect("Desktop session ended");
          resultText.textContent = "Scan a new QR code in BrickStore to reconnect.";
          return;
        }
        if (TERMINAL_CLOSE_CODES.has(ev.code) || (!everOpened && reconnectAttempts >= 1)) {
          stopReconnect("Session rejected or expired");
          resultText.textContent = "Scan a fresh QR code in BrickStore.";
          return;
        }
        reconnectAttempts += 1;
        if (reconnectAttempts > MAX_RECONNECT_ATTEMPTS) {
          stopReconnect("Disconnected");
          resultText.textContent = "Connection lost. Tap Retry or scan a new QR code.";
          return;
        }
        const delayMs = Math.min(30000, 2000 * Math.pow(2, reconnectAttempts - 1));
        setStatus("Reconnecting…", "err");
        reconnectTimer = setTimeout(connectWs, delayMs);
      };
      ws.onmessage = (ev) => {
        if (typeof ev.data !== "string" || ev.data === "pong") return;
        try {
          const msg = JSON.parse(ev.data);
          if (msg.activeDrawer !== undefined) drawerLbl.textContent = "Drawer: " + (msg.activeDrawer || "—");
          if (msg.partName || msg.partId) {
            resultText.textContent = (msg.partId ? msg.partId + " — " : "") + (msg.partName || "");
            confText.textContent = msg.confidence ? Math.round(msg.confidence * 100) + "%" : "";
            beep(1180);
          } else if (msg.error) {
            resultText.textContent = msg.error;
          } else if (msg.status) {
            resultText.textContent = msg.status;
          }
        } catch {}
      };
    }

    retryBtn.addEventListener("click", () => {
      reconnectAttempts = 0;
      connectWs();
    });

    function flushQueue() {
      while (ws && ws.readyState === WebSocket.OPEN && pendingFrames.length) {
        ws.send(pendingFrames.shift());
      }
      queueLbl.textContent = "Queue: " + pendingFrames.length;
    }

    function sendCmd(action, extra) {
      if (!ws || ws.readyState !== WebSocket.OPEN) return;
      ws.send(JSON.stringify(Object.assign({ type: "command", action }, extra || {})));
      if (navigator.vibrate) navigator.vibrate(15);
    }

    function snapPhoto() {
      if (!video.videoWidth || !video.videoHeight) return;
      pulseFeedback();
      const maxDim = 1024;
      let w = video.videoWidth, h = video.videoHeight;
      if (Math.max(w, h) > maxDim) {
        const s = maxDim / Math.max(w, h);
        w = Math.round(w * s); h = Math.round(h * s);
      }
      canvas.width = w; canvas.height = h;
      canvas.getContext("2d").drawImage(video, 0, 0, w, h);
      canvas.toBlob(async (blob) => {
        if (!blob) return;
        const buf = await blob.arrayBuffer();
        pendingFrames.push(buf);
        queueLbl.textContent = "Queue: " + pendingFrames.length;
        flushQueue();
      }, "image/jpeg", 0.85);
    }

    startCamBtn.addEventListener("click", () => { startCamera(true); });
    document.getElementById("shutterBtn").addEventListener("click", () => {
      if (!track || !video.videoWidth) { startCamera(true); return; }
      snapPhoto();
    });
    document.getElementById("plusOneBtn").addEventListener("click", () => sendCmd("plus_one"));
    document.getElementById("undoBtn").addEventListener("click", () => sendCmd("undo"));
    document.getElementById("nextDrawerBtn").addEventListener("click", () => sendCmd("next_drawer"));
    document.querySelectorAll(".zbtn").forEach(b => b.addEventListener("click", () => applyZoom(b.dataset.zoom)));
    zoomSlider.addEventListener("input", () => applyZoom(zoomSlider.value));

    torchBtn.addEventListener("click", async () => {
      if (!track) return;
      torchOn = !torchOn;
      torchBtn.classList.toggle("active", torchOn);
      try { await track.applyConstraints({ advanced: [{ torch: torchOn }] }); } catch {}
    });

    barcodeBtn.addEventListener("click", () => {
      barcodeOn = !barcodeOn;
      barcodeBtn.classList.toggle("active", barcodeOn);
    });

    const stage = document.getElementById("stage");
    stage.addEventListener("touchstart", (e) => {
      if (e.touches.length === 2) {
        pinchStartDist = Math.hypot(e.touches[0].clientX - e.touches[1].clientX, e.touches[0].clientY - e.touches[1].clientY);
        pinchStartZoom = Number(zoomSlider.value) || 1;
      }
    }, { passive: true });
    stage.addEventListener("touchmove", (e) => {
      if (e.touches.length === 2 && pinchStartDist > 0) {
        const d = Math.hypot(e.touches[0].clientX - e.touches[1].clientX, e.touches[0].clientY - e.touches[1].clientY);
        applyZoom(pinchStartZoom * (d / pinchStartDist));
      }
    }, { passive: true });

    window.addEventListener("keydown", (e) => {
      if (e.key === "Enter" || e.key === " " || e.key === "AudioVolumeUp" || e.key === "VolumeUp") {
        e.preventDefault();
        snapPhoto();
      }
    });

    setInterval(() => {
      if (ws && ws.readyState === WebSocket.OPEN) ws.send("ping");
    }, 25000);

    // M6: lightweight keepalive every 10 min wakes the DO and refreshes lastActivityAt,
    // so a quiet but connected session is not closed by the 30 min idle timeout.
    setInterval(() => {
      if (ws && ws.readyState === WebSocket.OPEN) ws.send(JSON.stringify({ type: "keepalive" }));
    }, 600000);

    setInterval(async () => {
      if (!barcodeOn || !("BarcodeDetector" in window) || !video.videoWidth) return;
      try {
        const det = new window.BarcodeDetector();
        const codes = await det.detect(video);
        if (codes.length && codes[0].rawValue) {
          const val = codes[0].rawValue.trim();
          if (val && (val !== lastBarcode || Date.now() - lastBarcodeAt > 3000)) {
            lastBarcode = val; lastBarcodeAt = Date.now();
            sendCmd("barcode", { code: val });
          }
        }
      } catch {}
    }, 600);

    startCamera();
    connectWs();
  </script>
</body>
</html>`;
}
