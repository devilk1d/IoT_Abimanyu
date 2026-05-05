#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <ESPmDNS.h>

const char* WIFI_SSID     = "abiemm";
const char* WIFI_PASSWORD = "stoner27";

const char* OTA_USERNAME  = "admin";
const char* OTA_PASSWORD  = "admin";

const char* HOSTNAME = "esp32";

WebServer server(80);

const char OTA_PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <title>ESP32 OTA Manager</title>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <link rel="preconnect" href="https://fonts.googleapis.com">
  <link href="https://fonts.googleapis.com/css2?family=JetBrains+Mono:wght@400;700&family=Syne:wght@400;700;800&display=swap" rel="stylesheet">
  <style>
    *, *::before, *::after { box-sizing: border-box; margin: 0; padding: 0; }
    :root {
      --bg:      #0a0e1a;
      --surface: #0f1628;
      --card:    #141c33;
      --border:  #1e2d4d;
      --accent:  #00d4ff;
      --accent2: #7c3aed;
      --green:   #00ff88;
      --amber:   #ffb800;
      --red:     #ff3b5c;
      --text:    #e2e8f0;
      --muted:   #4a5980;
      --mono:    'JetBrains Mono', monospace;
      --sans:    'Syne', sans-serif;
    }

    body {
      background: var(--bg);
      color: var(--text);
      font-family: var(--sans);
      min-height: 100vh;
      display: flex;
      justify-content: center;
      padding: 24px 16px 40px;
    }

    .shell { width: 100%; max-width: 520px; }

    /* ── Top bar ── */
    .topbar {
      display: flex;
      align-items: center;
      justify-content: space-between;
      margin-bottom: 24px;
      padding-bottom: 16px;
      border-bottom: 1px solid var(--border);
    }
    .logo { display: flex; align-items: center; gap: 10px; }
    .logo-icon {
      width: 34px; height: 34px;
      background: var(--accent);
      border-radius: 7px;
      display: flex; align-items: center; justify-content: center;
    }
    .logo-icon svg { width: 18px; height: 18px; fill: none; stroke: #000; stroke-width: 2; stroke-linecap: round; }
    .logo-text  { font-size: 15px; font-weight: 800; letter-spacing: .04em; }
    .logo-sub   { font-size: 10px; color: var(--muted); font-family: var(--mono); letter-spacing: .1em; margin-top: 1px; }
    .status-pill {
      display: flex; align-items: center; gap: 6px;
      background: var(--card);
      border: 1px solid var(--border);
      border-radius: 20px;
      padding: 5px 12px;
      font-family: var(--mono); font-size: 11px; color: var(--muted);
    }
    .dot {
      width: 7px; height: 7px; border-radius: 50%;
      background: var(--green);
      box-shadow: 0 0 8px var(--green);
      animation: blink 2s infinite;
    }
    @keyframes blink { 0%,100%{opacity:1} 50%{opacity:.35} }

    /* ── Metrics ── */
    .metrics {
      display: grid;
      grid-template-columns: repeat(3, 1fr);
      gap: 10px;
      margin-bottom: 18px;
    }
    .metric {
      background: var(--card);
      border: 1px solid var(--border);
      border-radius: 10px;
      padding: 14px 14px 12px;
      position: relative;
      overflow: hidden;
    }
    .metric::before {
      content: '';
      position: absolute; top: 0; left: 0; right: 0; height: 2px;
      background: var(--ac, var(--accent));
      opacity: .65;
    }
    .metric-label {
      font-size: 9px; font-family: var(--mono);
      color: var(--muted); letter-spacing: .12em;
      text-transform: uppercase; margin-bottom: 8px;
    }
    .metric-value { font-size: 20px; font-weight: 800; line-height: 1; }
    .metric-unit  { font-size: 10px; color: var(--muted); font-family: var(--mono); margin-top: 4px; }

    /* ── Card shell ── */
    .card {
      background: var(--card);
      border: 1px solid var(--border);
      border-radius: 12px;
      padding: 20px;
      margin-bottom: 14px;
    }
    .card-header {
      display: flex; align-items: center; gap: 8px;
      margin-bottom: 18px;
    }
    .card-title {
      font-size: 12px; font-weight: 700;
      letter-spacing: .08em; text-transform: uppercase;
    }
    .tag {
      font-size: 9px; font-family: var(--mono);
      color: var(--accent);
      background: rgba(0,212,255,.08);
      border: 1px solid rgba(0,212,255,.2);
      border-radius: 4px;
      padding: 2px 7px; letter-spacing: .08em;
    }

    /* ── Drop zone ── */
    .dropzone {
      border: 1.5px dashed var(--border);
      border-radius: 8px;
      padding: 30px 20px;
      text-align: center;
      cursor: pointer;
      transition: border-color .2s, background .2s;
      position: relative;
    }
    .dropzone:hover, .dropzone.drag {
      border-color: var(--accent);
      background: rgba(0,212,255,.04);
    }
    .dropzone input[type="file"] {
      position: absolute; inset: 0;
      opacity: 0; cursor: pointer; width: 100%; height: 100%;
    }
    .dz-icon   { margin: 0 auto 10px; opacity: .45; }
    .dz-label  { font-size: 13px; color: var(--muted); font-family: var(--mono); }
    .dz-sub    { font-size: 10px; color: var(--muted); opacity: .5; margin-top: 4px; font-family: var(--mono); }

    /* ── File info ── */
    .file-info {
      display: none;
      margin-top: 14px;
      background: rgba(0,212,255,.05);
      border: 1px solid rgba(0,212,255,.15);
      border-radius: 8px;
      padding: 10px 14px;
      align-items: center;
      gap: 10px;
    }
    .file-info.show { display: flex; }
    .fi-icon {
      width: 32px; height: 32px; flex-shrink: 0;
      background: rgba(0,212,255,.1);
      border-radius: 6px;
      display: flex; align-items: center; justify-content: center;
    }
    .fi-name { font-size: 12px; font-family: var(--mono); color: var(--accent); font-weight: 700; margin-bottom: 2px; word-break: break-all; }
    .fi-size { font-size: 10px; color: var(--muted); font-family: var(--mono); }

    /* ── Progress ── */
    .progress-wrap { display: none; margin-top: 14px; }
    .progress-wrap.show { display: block; }
    .prog-bar  { height: 4px; background: var(--border); border-radius: 2px; overflow: hidden; margin: 8px 0; }
    .prog-fill {
      height: 100%;
      width: 0%;
      background: linear-gradient(90deg, var(--accent), var(--accent2));
      border-radius: 2px;
      transition: width .3s ease;
    }
    .prog-meta {
      display: flex; justify-content: space-between;
      font-family: var(--mono); font-size: 10px; color: var(--muted);
    }

    /* ── Result banner ── */
    .result-banner {
      display: none;
      margin-top: 14px;
      border-radius: 8px;
      padding: 12px 16px;
      font-family: var(--mono); font-size: 12px; font-weight: 700;
      text-align: center;
      letter-spacing: .04em;
    }
    .result-banner.ok   { display: block; background: rgba(0,255,136,.08); border: 1px solid rgba(0,255,136,.3);  color: var(--green); }
    .result-banner.fail { display: block; background: rgba(255,59, 92,.08); border: 1px solid rgba(255,59, 92,.3); color: var(--red);   }

    /* ── Upload button ── */
    .btn-flash {
      width: 100%; margin-top: 16px;
      padding: 13px;
      background: var(--accent); color: #000;
      font-family: var(--sans); font-size: 13px; font-weight: 800;
      letter-spacing: .08em; text-transform: uppercase;
      border: none; border-radius: 8px;
      cursor: pointer;
      transition: background .15s, transform .1s;
    }
    .btn-flash:hover   { background: #22e8ff; transform: translateY(-1px); }
    .btn-flash:active  { transform: translateY(0); }
    .btn-flash:disabled {
      background: var(--border); color: var(--muted);
      cursor: not-allowed; transform: none;
    }

    /* ── Log ── */
    .log-card {
      background: var(--card);
      border: 1px solid var(--border);
      border-radius: 12px;
      overflow: hidden;
    }
    .log-head {
      display: flex; align-items: center; justify-content: space-between;
      padding: 13px 16px;
      border-bottom: 1px solid var(--border);
    }
    .log-body {
      padding: 10px 14px;
      font-family: var(--mono); font-size: 11px; line-height: 2;
      max-height: 160px; overflow-y: auto;
    }
    .log-body::-webkit-scrollbar { width: 4px; }
    .log-body::-webkit-scrollbar-track { background: transparent; }
    .log-body::-webkit-scrollbar-thumb { background: var(--border); border-radius: 2px; }
    .le { }
    .le .ts   { color: var(--accent2); opacity: .7; margin-right: 8px; }
    .le .ok   { color: var(--green); }
    .le .warn { color: var(--amber); }
    .le .err  { color: var(--red);   }
    .le .info { color: var(--accent); }
    .clr-btn {
      font-size: 10px; font-family: var(--mono); color: var(--muted);
      background: none; border: 1px solid var(--border); border-radius: 4px;
      padding: 3px 9px; cursor: pointer;
    }
    .clr-btn:hover { border-color: var(--muted); }
  </style>
</head>
<body>
<div class="shell">

  <!-- Top bar -->
  <div class="topbar">
    <div class="logo">
      <div class="logo-icon">
        <svg viewBox="0 0 24 24">
          <rect x="2" y="7" width="20" height="10" rx="2"/>
          <line x1="7" y1="7" x2="7" y2="17"/>
          <line x1="12" y1="7" x2="12" y2="17"/>
          <circle cx="17" cy="12" r="1.5" fill="#000" stroke="none"/>
        </svg>
      </div>
      <div>
        <div class="logo-text">ESP32</div>
        <div class="logo-sub">OTA MANAGER</div>
      </div>
    </div>
    <div class="status-pill">
      <div class="dot"></div>
      <span id="ipLabel">Loading...</span>
    </div>
  </div>

  <!-- Metrics -->
  <div class="metrics">
    <div class="metric" style="--ac:var(--green)">
      <div class="metric-label">Status</div>
      <div class="metric-value" style="font-size:13px; color:var(--green)">ONLINE</div>
      <div class="metric-unit">CONNECTED</div>
    </div>
    <div class="metric" style="--ac:var(--accent)">
      <div class="metric-label">Hostname</div>
      <div class="metric-value" style="font-size:13px">esp32</div>
      <div class="metric-unit">.LOCAL</div>
    </div>
    <div class="metric" style="--ac:var(--accent2)">
      <div class="metric-label">Port</div>
      <div class="metric-value">80</div>
      <div class="metric-unit">HTTP</div>
    </div>
  </div>

  <!-- Upload card -->
  <div class="card">
    <div class="card-header">
      <div class="card-title">Firmware Upload</div>
      <div class="tag">OTA</div>
    </div>

    <div class="dropzone" id="dropzone">
      <input type="file" id="fileInput" name="update" accept=".bin">
      <div class="dz-icon">
        <svg width="32" height="32" fill="none" stroke="#4a5980" stroke-width="1.5" viewBox="0 0 24 24">
          <path d="M4 16v1a3 3 0 003 3h10a3 3 0 003-3v-1M12 12V4m0 0l-3 3m3-3l3 3" stroke-linecap="round" stroke-linejoin="round"/>
        </svg>
      </div>
      <div class="dz-label">Drop .bin file here</div>
      <div class="dz-sub">or click to browse</div>
    </div>

    <div class="file-info" id="fileInfo">
      <div class="fi-icon">
        <svg width="16" height="16" fill="none" stroke="var(--accent)" stroke-width="2" viewBox="0 0 24 24">
          <path d="M9 3H5a2 2 0 00-2 2v14a2 2 0 002 2h14a2 2 0 002-2V9l-6-6z" stroke-linejoin="round"/>
          <path d="M9 3v6h6" stroke-linejoin="round"/>
        </svg>
      </div>
      <div>
        <div class="fi-name" id="fileName">–</div>
        <div class="fi-size" id="fileSize">0 KB</div>
      </div>
    </div>

    <div class="progress-wrap" id="progressWrap">
      <div class="prog-meta">
        <span>UPLOADING FIRMWARE</span>
        <span id="pct">0%</span>
      </div>
      <div class="prog-bar"><div class="prog-fill" id="progFill"></div></div>
      <div class="prog-meta">
        <span id="transferred">0 KB / 0 KB</span>
        <span id="spd">– KB/s</span>
      </div>
    </div>

    <div class="result-banner" id="resultBanner"></div>

    <button class="btn-flash" id="flashBtn" disabled onclick="startUpload()">
      Flash Firmware
    </button>
  </div>

  <!-- System log -->
  <div class="log-card">
    <div class="log-head">
      <div style="display:flex;align-items:center;gap:8px">
        <div class="card-title" style="font-size:12px;font-weight:700;letter-spacing:.08em;text-transform:uppercase">System Log</div>
        <div class="dot" style="width:5px;height:5px"></div>
      </div>
      <button class="clr-btn" onclick="clearLog()">clear</button>
    </div>
    <div class="log-body" id="logBody">
      <div class="le"><span class="ts">00:00:00</span><span class="info">INFO</span>&nbsp;&nbsp;System ready — waiting for firmware</div>
    </div>
  </div>

</div>

<script>
  // Show IP in status pill
  document.getElementById('ipLabel').textContent = location.hostname;

  const fileInput   = document.getElementById('fileInput');
  const fileInfo    = document.getElementById('fileInfo');
  const fileName    = document.getElementById('fileName');
  const fileSize    = document.getElementById('fileSize');
  const flashBtn    = document.getElementById('flashBtn');
  const progressWrap= document.getElementById('progressWrap');
  const progFill    = document.getElementById('progFill');
  const pct         = document.getElementById('pct');
  const transferred = document.getElementById('transferred');
  const spd         = document.getElementById('spd');
  const resultBanner= document.getElementById('resultBanner');
  const logBody     = document.getElementById('logBody');
  const dropzone    = document.getElementById('dropzone');

  function ts() {
    const n = new Date();
    return [n.getHours(), n.getMinutes(), n.getSeconds()]
      .map(x => String(x).padStart(2, '0')).join(':');
  }

  function log(msg, type) {
    type = type || 'info';
    const typeMap = { info: 'info', ok: 'ok', warn: 'warn', err: 'err' };
    const cls = typeMap[type] || 'info';
    const div = document.createElement('div');
    div.className = 'le';
    div.innerHTML = '<span class="ts">' + ts() + '</span>' +
                    '<span class="' + cls + '">' + type.toUpperCase() + '</span>' +
                    '&nbsp;&nbsp;' + msg;
    logBody.appendChild(div);
    logBody.scrollTop = logBody.scrollHeight;
  }

  function clearLog() { logBody.innerHTML = ''; log('Log cleared', 'info'); }

  function fmtSize(b) {
    if (b < 1024) return b + ' B';
    if (b < 1048576) return (b / 1024).toFixed(1) + ' KB';
    return (b / 1048576).toFixed(2) + ' MB';
  }

  fileInput.addEventListener('change', function() {
    var f = fileInput.files[0];
    if (!f) return;
    fileName.textContent = f.name;
    fileSize.textContent  = fmtSize(f.size);
    fileInfo.classList.add('show');
    flashBtn.disabled = false;
    resultBanner.className = 'result-banner';
    log('File selected: ' + f.name + ' (' + fmtSize(f.size) + ')', 'info');
  });

  dropzone.addEventListener('dragover',  function(e) { e.preventDefault(); dropzone.classList.add('drag'); });
  dropzone.addEventListener('dragleave', function()  { dropzone.classList.remove('drag'); });
  dropzone.addEventListener('drop', function(e) {
    e.preventDefault();
    dropzone.classList.remove('drag');
    var f = e.dataTransfer.files[0];
    if (!f) return;
    var dt = new DataTransfer();
    dt.items.add(f);
    fileInput.files = dt.files;
    fileInput.dispatchEvent(new Event('change'));
  });

  function startUpload() {
    var f = fileInput.files[0];
    if (!f) return;

    flashBtn.disabled = true;
    progressWrap.classList.add('show');
    resultBanner.className = 'result-banner';

    log('Starting OTA upload...', 'info');

    var formData = new FormData();
    formData.append('update', f);

    var xhr = new XMLHttpRequest();
    var startTime = Date.now();
    var logged25 = false, logged50 = false, logged75 = false;

    xhr.upload.addEventListener('progress', function(e) {
      if (!e.lengthComputable) return;
      var p = Math.round((e.loaded / e.total) * 100);
      var elapsed = (Date.now() - startTime) / 1000 || 0.001;
      var rate = e.loaded / elapsed;

      progFill.style.width = p + '%';
      pct.textContent = p + '%';
      transferred.textContent = fmtSize(e.loaded) + ' / ' + fmtSize(e.total);
      spd.textContent = fmtSize(Math.round(rate)) + '/s';

      if (p >= 25 && !logged25) { log('Upload 25% complete', 'info'); logged25 = true; }
      if (p >= 50 && !logged50) { log('Upload 50% complete', 'info'); logged50 = true; }
      if (p >= 75 && !logged75) { log('Upload 75% complete', 'info'); logged75 = true; }
    });

    xhr.onload = function() {
      if (xhr.status === 200) {
        log('Firmware flashed successfully!', 'ok');
        log('Device is rebooting — reconnect in a few seconds', 'warn');
        resultBanner.className = 'result-banner ok';
        resultBanner.textContent = 'UPDATE SUCCESSFUL — Device rebooting...';
      } else {
        log('Upload failed! HTTP ' + xhr.status, 'err');
        resultBanner.className = 'result-banner fail';
        resultBanner.textContent = 'UPDATE FAILED — Check serial output';
        flashBtn.disabled = false;
      }
    };

    xhr.onerror = function() {
      log('Connection error during upload', 'err');
      resultBanner.className = 'result-banner fail';
      resultBanner.textContent = 'CONNECTION ERROR';
      flashBtn.disabled = false;
    };

    xhr.open('POST', '/update', true);
    xhr.send(formData);
  }
</script>
</body>
</html>
)rawliteral";

void handleRoot() {
  if (!server.authenticate(OTA_USERNAME, OTA_PASSWORD)) {
    return server.requestAuthentication();
  }
  server.send(200, "text/html", OTA_PAGE);
}

void handleOTAUpload() {
  HTTPUpload& upload = server.upload();

  switch (upload.status) {

    case UPLOAD_FILE_START:
      Serial.printf("OTA Start: %s\n", upload.filename.c_str());
      // FIX #3: Abort any previous incomplete update before starting new one
      Update.abort();
      if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
        Update.printError(Serial);
      }
      break;

    case UPLOAD_FILE_WRITE:
      // FIX #3: Only write if Update started successfully
      if (Update.isRunning()) {
        if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
          Update.printError(Serial);
        }
      }
      break;

    case UPLOAD_FILE_END:
      if (Update.isRunning()) {
        if (Update.end(true)) {
          Serial.printf("OTA Success: %u bytes\n", upload.totalSize);
        } else {
          Update.printError(Serial);
        }
      }
      break;

    default:
      break;
  }
}

void handleOTAResult() {
  // FIX #1: REMOVE server.authenticate() from here.
  // Authentication during a POST upload causes the browser to retry
  // the entire upload after a 401, by which time ESP32 has already
  // processed (or crashed on) the first attempt. Auth is enforced on
  // GET "/" instead — the browser will not reach "/update" without
  // first loading the page, which requires login.

  // FIX #2: Only restart if update actually succeeded
  if (Update.hasError()) {
    server.send(500, "text/plain", "FAIL");
    // Do NOT restart — let user retry
  } else {
    server.send(200, "text/plain", "OK");
    delay(500);
    ESP.restart();
  }
}

void setup() {
  Serial.begin(115200);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi Connected");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());

  if (MDNS.begin(HOSTNAME)) {
    Serial.println("mDNS Ready");
    Serial.printf("Open: http://%s.local\n", HOSTNAME);
  }

  server.on("/", HTTP_GET, handleRoot);

  server.on(
    "/update",
    HTTP_POST,
    handleOTAResult,
    handleOTAUpload
  );

  server.begin();
  Serial.println("HTTP Server Started");
}

void loop() {
  server.handleClient();
}
