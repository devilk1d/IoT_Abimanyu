/*
 * ============================================================
 *  Tugas 3 – Simulasi Traffic Light Perempatan + OTA Update
 * ============================================================
 *
 *  PIN MAPPING (semua GPIO output-capable):
 *  ┌─────────┬───────┬────────┬───────┐
 *  │  Arah   │ Merah │ Kuning │ Hijau │
 *  ├─────────┼───────┼────────┼───────┤
 *  │ Utara   │  25   │   26   │  27   │
 *  │ Selatan │  14   │   12   │  13   │
 *  │ Timur   │  33   │   23   │  22   │
 *  │ Barat   │  18   │   19   │  21   │
 *  └─────────┴───────┴────────┴───────┘
 *
 *  LOGIKA FASE:
 *  Fase 1 (NS_GREEN) : Utara+Selatan HIJAU,  Timur+Barat MERAH
 *  Fase 2 (NS_YELLOW): Utara+Selatan KUNING, Timur+Barat MERAH
 *  Fase 3 (EW_GREEN) : Timur+Barat HIJAU,   Utara+Selatan MERAH
 *  Fase 4 (EW_YELLOW): Timur+Barat KUNING,  Utara+Selatan MERAH
 *
 *  MODUL LED TRAFFIC LIGHT:
 *  Pin modul: GND → GND ESP32
 *             R   → pin Merah sesuai tabel
 *             Y   → pin Kuning sesuai tabel
 *             G   → pin Hijau sesuai tabel
 *  (Tidak perlu resistor tambahan, sudah ada di dalam modul)
 *
 *  DURASI DEFAULT  : Merah=2s, Kuning=1s, Hijau=2s
 *  (bisa diubah langsung dari dashboard tanpa OTA)
 * ============================================================
 */

#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>   // Install via Library Manager: ArduinoJson by Benoit Blanchon

// ── WiFi ──────────────────────────────────────────────────────
const char* WIFI_SSID     = "abiemm";
const char* WIFI_PASSWORD = "stoner27";

// ── OTA Auth ──────────────────────────────────────────────────
const char* OTA_USERNAME = "admin";
const char* OTA_PASSWORD = "admin";
const char* HOSTNAME     = "trafficlight";

// ── Pin Mapping ───────────────────────────────────────────────
// Utara
#define PIN_U_RED  25
#define PIN_U_YEL  26
#define PIN_U_GRN  27

// Selatan
#define PIN_S_RED  14
#define PIN_S_YEL  12
#define PIN_S_GRN  13

// Timur  (GPIO 35 adalah INPUT ONLY — diganti ke 22 & 23)
#define PIN_T_RED  33
#define PIN_T_YEL  23
#define PIN_T_GRN  22

// Barat
#define PIN_B_RED  18
#define PIN_B_YEL  19
#define PIN_B_GRN  21

// ── Durasi (ms) — bisa diubah dari dashboard ──────────────────
volatile unsigned long DUR_RED = 2000;
volatile unsigned long DUR_YEL = 1000;
volatile unsigned long DUR_GRN = 2000;

// ── State Machine ─────────────────────────────────────────────
enum Phase { PHASE_NS_GREEN, PHASE_NS_YELLOW, PHASE_EW_GREEN, PHASE_EW_YELLOW };
Phase currentPhase = PHASE_NS_GREEN;
unsigned long phaseStart = 0;

// ── Web Server ────────────────────────────────────────────────
WebServer server(80);

// ─────────────────────────────────────────────────────────────
//  OTA + Control Dashboard
// ─────────────────────────────────────────────────────────────
const char OTA_PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<title>Traffic Light OTA</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<link href="https://fonts.googleapis.com/css2?family=Share+Tech+Mono&family=Orbitron:wght@400;700;900&display=swap" rel="stylesheet">
<style>
*,*::before,*::after{box-sizing:border-box;margin:0;padding:0}
:root{
  --bg:#050810;--panel:#090d1a;--border:#162040;
  --glow:#00ffe0;--glow2:#0088ff;--warn:#ff9500;
  --err:#ff2d55;--ok:#00ff88;--text:#c8deff;--muted:#3a5080;
  --red:#ff3b3b;--yellow:#ffd000;--green:#00ff88;
  --mono:'Share Tech Mono',monospace;--head:'Orbitron',sans-serif;
}
body{
  background:var(--bg);color:var(--text);font-family:var(--mono);
  min-height:100vh;display:flex;align-items:flex-start;justify-content:center;
  padding:20px;
  background-image:repeating-linear-gradient(0deg,transparent,transparent 2px,rgba(0,255,224,.012) 2px,rgba(0,255,224,.012) 4px);
}
body::before{
  content:'';position:fixed;inset:0;
  background-image:linear-gradient(rgba(0,136,255,.04) 1px,transparent 1px),linear-gradient(90deg,rgba(0,136,255,.04) 1px,transparent 1px);
  background-size:40px 40px;pointer-events:none;z-index:0;
}
.wrap{position:relative;z-index:1;width:100%;max-width:520px;}

/* Header */
.hdr{display:flex;align-items:center;justify-content:space-between;margin-bottom:20px;}
.brand{font-family:var(--head);font-size:11px;font-weight:900;letter-spacing:.2em;color:var(--glow);text-shadow:0 0 12px var(--glow);}
.brand span{color:var(--glow2);}
.online{display:flex;align-items:center;gap:6px;font-size:10px;color:var(--muted);}
.pulse{width:8px;height:8px;border-radius:50%;background:var(--ok);box-shadow:0 0 10px var(--ok);animation:pulse 1.8s ease-in-out infinite;}
@keyframes pulse{0%,100%{opacity:1;transform:scale(1)}50%{opacity:.4;transform:scale(.85)}}

/* Panel */
.panel{
  background:var(--panel);border:1px solid var(--border);border-radius:4px;
  overflow:hidden;margin-bottom:12px;position:relative;
}
.panel::before{
  content:'';position:absolute;top:0;left:0;right:0;height:1px;
  background:linear-gradient(90deg,transparent,var(--glow),transparent);opacity:.5;
}
.panel-title{
  font-family:var(--head);font-size:9px;font-weight:700;letter-spacing:.2em;color:var(--muted);
  padding:12px 16px 10px;border-bottom:1px solid var(--border);
  display:flex;align-items:center;justify-content:space-between;
}
.badge{
  background:rgba(0,255,224,.08);border:1px solid rgba(0,255,224,.2);
  color:var(--glow);font-size:8px;letter-spacing:.15em;padding:2px 8px;border-radius:2px;
}

/* Traffic light visualizer */
.tl-grid{
  display:grid;grid-template-columns:1fr 1fr;
  gap:12px;padding:16px;
}
.tl-box{
  background:#0a0f1e;border:1px solid var(--border);border-radius:6px;
  padding:12px 10px;text-align:center;
}
.tl-label{font-size:9px;color:var(--muted);letter-spacing:.15em;margin-bottom:10px;}
.lights{display:flex;flex-direction:column;gap:6px;align-items:center;}
.bulb{
  width:24px;height:24px;border-radius:50%;
  border:1px solid rgba(255,255,255,.08);
  transition:background .3s,box-shadow .3s;
}
.bulb.r-off{background:#2a0a0a;}
.bulb.y-off{background:#2a1f00;}
.bulb.g-off{background:#002a14;}
.bulb.r-on{background:var(--red);box-shadow:0 0 14px var(--red);}
.bulb.y-on{background:var(--yellow);box-shadow:0 0 14px var(--yellow);}
.bulb.g-on{background:var(--green);box-shadow:0 0 14px var(--green);}

/* Phase info */
.phase-bar{
  margin:0 16px 14px;
  background:#0a0f1e;border:1px solid var(--border);border-radius:4px;
  padding:10px 14px;display:flex;justify-content:space-between;align-items:center;
}
.phase-name{font-family:var(--head);font-size:10px;color:var(--glow);letter-spacing:.1em;}
.phase-timer{font-size:18px;font-family:var(--head);font-weight:700;color:var(--text);}
.phase-prog-track{height:3px;background:var(--border);border-radius:2px;margin:8px 16px;}
.phase-prog-fill{height:100%;border-radius:2px;background:linear-gradient(90deg,var(--glow2),var(--glow));transition:width .5s linear;}

/* Duration control */
.dur-grid{display:grid;grid-template-columns:repeat(3,1fr);gap:10px;padding:16px;}
.dur-item{text-align:center;}
.dur-label{font-size:9px;color:var(--muted);letter-spacing:.12em;margin-bottom:8px;}
.dur-val{
  font-family:var(--head);font-size:22px;font-weight:700;
  margin-bottom:8px;transition:opacity .2s;
}
.dur-val.red{color:var(--red);}
.dur-val.yel{color:var(--yellow);}
.dur-val.grn{color:var(--green);}
/* Visual indicator saat sedang dalam mode edit */
.dur-val.editing-mode{opacity:1;text-shadow:0 0 10px currentColor;}
.dur-controls{display:flex;gap:6px;justify-content:center;}
.dur-btn{
  width:28px;height:28px;
  background:rgba(255,255,255,.04);border:1px solid var(--border);
  color:var(--text);border-radius:3px;cursor:pointer;
  font-size:16px;display:flex;align-items:center;justify-content:center;
  transition:background .15s,border-color .15s;font-family:var(--mono);
}
.dur-btn:hover{background:rgba(0,255,224,.08);border-color:var(--glow);}

/* Badge editing indicator */
.edit-indicator{
  display:none;margin:0 16px 6px;padding:6px 12px;
  background:rgba(255,149,0,.07);border:1px solid rgba(255,149,0,.25);
  border-radius:3px;font-size:10px;color:var(--warn);letter-spacing:.08em;
  text-align:center;
}
.edit-indicator.show{display:block;}

.btn-apply{
  width:calc(100% - 32px);margin:0 16px 16px;
  padding:12px;font-family:var(--head);font-size:10px;font-weight:700;
  letter-spacing:.18em;border:1px solid var(--ok);background:rgba(0,255,136,.07);
  color:var(--ok);border-radius:3px;cursor:pointer;
  transition:background .15s,box-shadow .15s;
}
.btn-apply:hover{background:rgba(0,255,136,.14);box-shadow:0 0 16px rgba(0,255,136,.2);}
/* Highlight button apply saat sedang edit */
.btn-apply.has-changes{
  border-color:var(--warn);background:rgba(255,149,0,.1);color:var(--warn);
  box-shadow:0 0 12px rgba(255,149,0,.15);animation:pulse-warn 1.5s ease-in-out infinite;
}
@keyframes pulse-warn{0%,100%{box-shadow:0 0 8px rgba(255,149,0,.15)}50%{box-shadow:0 0 20px rgba(255,149,0,.35)}}

.apply-msg{
  display:none;text-align:center;font-size:10px;
  margin:-4px 16px 12px;letter-spacing:.08em;
}
.apply-msg.ok{display:block;color:var(--ok);}
.apply-msg.err{display:block;color:var(--err);}

/* File input */
#fileInput{position:absolute;width:1px;height:1px;margin:-1px;padding:0;border:0;clip:rect(0,0,0,0);overflow:hidden;white-space:nowrap;}
.dropzone-wrap{padding:16px 16px 12px;}
.dropzone{
  border:1px dashed var(--border);border-radius:3px;padding:24px 20px;
  text-align:center;cursor:pointer;transition:border-color .2s,background .2s;
}
.dropzone.drag-over{border-color:var(--glow);background:rgba(0,255,224,.04);}
.dropzone.has-file{border-color:rgba(0,255,136,.3);background:rgba(0,255,136,.03);}
.dz-icon{width:30px;height:30px;margin:0 auto 8px;opacity:.35;display:block;}
.dz-text{font-size:11px;color:var(--muted);display:block;margin-bottom:3px;}
.dz-click{font-size:10px;color:var(--glow);opacity:.7;letter-spacing:.1em;text-decoration:underline;text-decoration-color:rgba(0,255,224,.3);}
.file-row{display:none;align-items:center;gap:10px;background:rgba(0,255,136,.05);border:1px solid rgba(0,255,136,.15);border-radius:3px;padding:8px 12px;margin-top:10px;}
.file-row.show{display:flex;}
.file-name{font-size:11px;color:var(--ok);font-weight:700;word-break:break-all;}
.file-size{font-size:10px;color:var(--muted);margin-top:2px;}
.file-remove{margin-left:auto;flex-shrink:0;background:none;border:none;color:var(--muted);cursor:pointer;font-size:14px;padding:3px;transition:color .15s;}
.file-remove:hover{color:var(--err);}

.prog-wrap{display:none;padding:0 16px 12px;}
.prog-wrap.show{display:block;}
.prog-label{display:flex;justify-content:space-between;font-size:9px;color:var(--muted);margin-bottom:5px;}
.prog-track{height:3px;background:var(--border);border-radius:2px;overflow:hidden;margin-bottom:5px;}
.prog-bar{height:100%;width:0%;background:linear-gradient(90deg,var(--glow2),var(--glow));border-radius:2px;transition:width .25s ease;}
.prog-info{display:flex;justify-content:space-between;font-size:9px;color:var(--muted);}

.result{display:none;margin:0 16px 12px;padding:10px 14px;border-radius:3px;font-size:10px;letter-spacing:.08em;text-align:center;font-weight:700;}
.result.ok{display:block;background:rgba(0,255,136,.07);border:1px solid rgba(0,255,136,.25);color:var(--ok);}
.result.fail{display:block;background:rgba(255,45,85,.07);border:1px solid rgba(255,45,85,.25);color:var(--err);}

.btn-wrap{padding:0 16px 16px;}
.btn-flash{
  width:100%;padding:13px;font-family:var(--head);font-size:10px;font-weight:700;
  letter-spacing:.2em;border:1px solid var(--glow);background:rgba(0,255,224,.07);
  color:var(--glow);border-radius:3px;cursor:pointer;transition:background .15s,box-shadow .15s,transform .1s;
}
.btn-flash:hover:not(:disabled){background:rgba(0,255,224,.14);box-shadow:0 0 20px rgba(0,255,224,.2);transform:translateY(-1px);}
.btn-flash:disabled{border-color:var(--border);color:var(--muted);background:transparent;cursor:not-allowed;}

/* Log */
.log-panel{background:var(--panel);border:1px solid var(--border);border-radius:4px;overflow:hidden;}
.log-head{display:flex;align-items:center;justify-content:space-between;padding:10px 14px;border-bottom:1px solid var(--border);}
.log-title{font-family:var(--head);font-size:9px;color:var(--muted);letter-spacing:.2em;}
.log-clear{font-size:9px;color:var(--muted);background:none;border:1px solid var(--border);border-radius:2px;padding:2px 8px;cursor:pointer;transition:border-color .15s;}
.log-clear:hover{border-color:var(--muted);color:var(--text);}
.log-body{padding:8px 14px;max-height:140px;overflow-y:auto;font-size:11px;line-height:1.9;}
.log-body::-webkit-scrollbar{width:3px;}
.log-body::-webkit-scrollbar-thumb{background:var(--border);}
.le{display:flex;gap:8px;}
.le-ts{color:var(--muted);flex-shrink:0;}
.le-ok{color:var(--ok);}
.le-err{color:var(--err);}
.le-warn{color:var(--warn);}
.le-info{color:var(--glow2);}
.le-msg{color:var(--text);}
</style>
</head>
<body>
<div class="wrap">

  <!-- Header -->
  <div class="hdr">
    <div class="brand">TRAFFIC<span>LIGHT</span> // OTA</div>
    <div class="online"><div class="pulse"></div><span id="hostLabel">–</span></div>
  </div>

  <!-- Traffic Light Visualizer -->
  <div class="panel">
    <div class="panel-title">LIVE STATUS <span class="badge" id="phaseBadge">NS-GREEN</span></div>
    <div class="tl-grid">
      <div class="tl-box">
        <div class="tl-label">UTARA</div>
        <div class="lights">
          <div class="bulb r-off" id="u-r"></div>
          <div class="bulb y-off" id="u-y"></div>
          <div class="bulb g-off" id="u-g"></div>
        </div>
      </div>
      <div class="tl-box">
        <div class="tl-label">SELATAN</div>
        <div class="lights">
          <div class="bulb r-off" id="s-r"></div>
          <div class="bulb y-off" id="s-y"></div>
          <div class="bulb g-off" id="s-g"></div>
        </div>
      </div>
      <div class="tl-box">
        <div class="tl-label">TIMUR</div>
        <div class="lights">
          <div class="bulb r-off" id="t-r"></div>
          <div class="bulb y-off" id="t-y"></div>
          <div class="bulb g-off" id="t-g"></div>
        </div>
      </div>
      <div class="tl-box">
        <div class="tl-label">BARAT</div>
        <div class="lights">
          <div class="bulb r-off" id="b-r"></div>
          <div class="bulb y-off" id="b-y"></div>
          <div class="bulb g-off" id="b-g"></div>
        </div>
      </div>
    </div>
    <!-- Phase progress bar -->
    <div class="phase-bar">
      <div class="phase-name" id="phaseText">NS GREEN</div>
      <div class="phase-timer" id="phaseTimer">–</div>
    </div>
    <div class="phase-prog-track">
      <div class="phase-prog-fill" id="phaseProg" style="width:0%"></div>
    </div>
    <div style="height:10px"></div>
  </div>

  <!-- Duration Control -->
  <div class="panel">
    <div class="panel-title">DURASI LAMPU <span class="badge">LIVE CONTROL</span></div>

    <!-- Indicator: muncul saat user sedang edit, polling di-pause -->
    <div class="edit-indicator" id="editIndicator">
      ⚠ MODE EDIT AKTIF — Polling di-pause. Tekan TERAPKAN untuk simpan atau tunggu 15s untuk batal.
    </div>

    <div class="dur-grid">
      <div class="dur-item">
        <div class="dur-label">MERAH (s)</div>
        <div class="dur-val red" id="redVal">2</div>
        <div class="dur-controls">
          <button class="dur-btn" onclick="adj('red',-1)">−</button>
          <button class="dur-btn" onclick="adj('red',+1)">+</button>
        </div>
      </div>
      <div class="dur-item">
        <div class="dur-label">KUNING (s)</div>
        <div class="dur-val yel" id="yelVal">1</div>
        <div class="dur-controls">
          <button class="dur-btn" onclick="adj('yel',-1)">−</button>
          <button class="dur-btn" onclick="adj('yel',+1)">+</button>
        </div>
      </div>
      <div class="dur-item">
        <div class="dur-label">HIJAU (s)</div>
        <div class="dur-val grn" id="grnVal">2</div>
        <div class="dur-controls">
          <button class="dur-btn" onclick="adj('grn',-1)">−</button>
          <button class="dur-btn" onclick="adj('grn',+1)">+</button>
        </div>
      </div>
    </div>
    <button class="btn-apply" id="btnApply" onclick="applyDuration()">▶ TERAPKAN DURASI</button>
    <div class="apply-msg" id="applyMsg"></div>
  </div>

  <!-- OTA Upload -->
  <div class="panel">
    <div class="panel-title">FIRMWARE UPLOAD <span class="badge">OTA</span></div>
    <input type="file" id="fileInput" accept=".bin" name="update">
    <div class="dropzone-wrap">
      <label class="dropzone" id="dropzone" for="fileInput">
        <svg class="dz-icon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.5">
          <path d="M4 16v2a2 2 0 002 2h12a2 2 0 002-2v-2M12 4v12M8 8l4-4 4 4" stroke-linecap="round" stroke-linejoin="round"/>
        </svg>
        <span class="dz-text">DROP .BIN FILE HERE</span>
        <span class="dz-click">[ CLICK TO BROWSE ]</span>
      </label>
      <div class="file-row" id="fileRow">
        <div>
          <div class="file-name" id="fileName">–</div>
          <div class="file-size" id="fileSize">–</div>
        </div>
        <button class="file-remove" id="removeBtn">✕</button>
      </div>
    </div>
    <div class="prog-wrap" id="progWrap">
      <div class="prog-label"><span>FLASHING</span><span id="pct">0%</span></div>
      <div class="prog-track"><div class="prog-bar" id="progBar"></div></div>
      <div class="prog-info"><span id="xfr">–</span><span id="spd">–</span></div>
    </div>
    <div class="result" id="result"></div>
    <div class="btn-wrap">
      <button class="btn-flash" id="flashBtn" disabled onclick="startUpload()">▶ FLASH FIRMWARE</button>
    </div>
  </div>

  <!-- Log -->
  <div class="log-panel">
    <div class="log-head">
      <div class="log-title">SYSTEM LOG</div>
      <button class="log-clear" onclick="clearLog()">CLEAR</button>
    </div>
    <div class="log-body" id="logBody"></div>
  </div>
</div>

<script>
(function(){
  // ── Refs ──────────────────────────────────────────────────
  var inp   = document.getElementById('fileInput');
  var dz    = document.getElementById('dropzone');
  var row   = document.getElementById('fileRow');
  var rmBtn = document.getElementById('removeBtn');
  var fName = document.getElementById('fileName');
  var fSize = document.getElementById('fileSize');
  var flash = document.getElementById('flashBtn');
  var progW = document.getElementById('progWrap');
  var progB = document.getElementById('progBar');
  var pct   = document.getElementById('pct');
  var xfr   = document.getElementById('xfr');
  var spd   = document.getElementById('spd');
  var res   = document.getElementById('result');
  var logEl = document.getElementById('logBody');
  var editIndicator = document.getElementById('editIndicator');
  var btnApply      = document.getElementById('btnApply');

  document.getElementById('hostLabel').textContent = location.hostname||'esp32.local';

  // ── Duration state ────────────────────────────────────────
  var dur = { red: 2, yel: 1, grn: 2 };

  // ── FLAG KUNCI: mencegah pollStatus overwrite nilai saat user sedang edit ──
  var isEditing    = false;   // true = user sedang ubah nilai, polling skip update UI
  var editTimer    = null;    // auto-reset setelah 15 detik tidak ada aksi
  var EDIT_TIMEOUT = 15000;   // 15 detik timeout mode edit

  // Masuk mode edit
  function enterEditMode() {
    isEditing = true;
    editIndicator.classList.add('show');
    btnApply.classList.add('has-changes');
    // Reset timer tiap kali user tekan tombol
    if (editTimer) clearTimeout(editTimer);
    editTimer = setTimeout(function(){
      // Timeout: keluar mode edit tanpa apply (nilai akan kembali dari server saat poll)
      exitEditMode(false);
      log('Mode edit timeout — nilai dikembalikan dari server','warn');
    }, EDIT_TIMEOUT);
  }

  // Keluar mode edit
  function exitEditMode(applied) {
    isEditing = false;
    if (editTimer) { clearTimeout(editTimer); editTimer = null; }
    editIndicator.classList.remove('show');
    btnApply.classList.remove('has-changes');
    if (!applied) {
      // Paksa poll segera agar UI sync dengan server
      pollStatus();
    }
  }

  // Adjust nilai durasi — SEKARANG masuk edit mode dulu
  window.adj = function(color, delta){
    enterEditMode();
    dur[color] = Math.max(1, Math.min(60, dur[color] + delta));
    document.getElementById(color+'Val').textContent = dur[color];
  };

  window.applyDuration = function(){
    var msg = document.getElementById('applyMsg');
    msg.className = 'apply-msg';
    msg.textContent = '';
    fetch('/setdur', {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json',
        'Authorization': 'Basic ' + btoa('admin:admin')
      },
      body: JSON.stringify({ red: dur.red*1000, yel: dur.yel*1000, grn: dur.grn*1000 })
    })
    .then(function(r){ return r.text(); })
    .then(function(t){
      if(t==='OK'){
        msg.className='apply-msg ok';
        msg.textContent='✓ Durasi diperbarui: Merah='+dur.red+'s Kuning='+dur.yel+'s Hijau='+dur.grn+'s';
        log('Durasi diperbarui: M='+dur.red+'s K='+dur.yel+'s H='+dur.grn+'s','ok');
        exitEditMode(true);   // Sukses: keluar edit mode, polling boleh jalan lagi
      } else {
        msg.className='apply-msg err';
        msg.textContent='✗ Gagal menerapkan durasi';
        log('Gagal apply durasi','err');
        // Tetap di edit mode agar user bisa coba lagi
      }
    })
    .catch(function(){
      msg.className='apply-msg err';
      msg.textContent='✗ Connection error';
      log('Connection error saat apply durasi','err');
    });
  };

  // ── Traffic light visualizer ──────────────────────────────
  var PHASES = ['NS_GREEN','NS_YELLOW','EW_GREEN','EW_YELLOW'];
  var phaseLabel = ['NS GREEN','NS KUNING','EW GREEN','EW KUNING'];
  var LIGHTS = {
    0: [0,0,1, 0,0,1, 1,0,0, 1,0,0],
    1: [0,1,0, 0,1,0, 1,0,0, 1,0,0],
    2: [1,0,0, 1,0,0, 0,0,1, 0,0,1],
    3: [1,0,0, 1,0,0, 0,1,0, 0,1,0]
  };
  var IDS = ['u-r','u-y','u-g','s-r','s-y','s-g','t-r','t-y','t-g','b-r','b-y','b-g'];
  var CLS = ['r','y','g','r','y','g','r','y','g','r','y','g'];

  var curPhase = 0, phaseMs = 0, phaseDur = 2000;

  function updateLights(phase){
    var L = LIGHTS[phase];
    for(var i=0;i<12;i++){
      var el = document.getElementById(IDS[i]);
      var c  = CLS[i];
      el.className = 'bulb ' + (L[i] ? c+'-on' : c+'-off');
    }
    document.getElementById('phaseBadge').textContent = PHASES[phase];
    document.getElementById('phaseText').textContent  = phaseLabel[phase];
  }

  function getDurForPhase(phase){
    if(phase===0||phase===2) return dur.grn*1000;
    if(phase===1||phase===3) return dur.yel*1000;
    return dur.red*1000;
  }

  function pollStatus(){
    fetch('/status', {headers:{'Authorization':'Basic '+btoa('admin:admin')}})
    .then(function(r){return r.json();})
    .then(function(d){
      curPhase = d.phase;

      // ── INI FIX UTAMA: hanya update nilai dur jika TIDAK sedang dalam mode edit ──
      if (!isEditing) {
        dur.red = Math.round(d.red/1000);
        dur.yel = Math.round(d.yel/1000);
        dur.grn = Math.round(d.grn/1000);
        document.getElementById('redVal').textContent = dur.red;
        document.getElementById('yelVal').textContent = dur.yel;
        document.getElementById('grnVal').textContent = dur.grn;
      }

      phaseDur = getDurForPhase(curPhase);
      phaseMs  = d.elapsed;
      updateLights(curPhase);
    })
    .catch(function(){});
  }

  // Update countdown setiap 500ms
  setInterval(function(){
    phaseMs += 500;
    var remaining = Math.max(0, phaseDur - phaseMs);
    document.getElementById('phaseTimer').textContent = (remaining/1000).toFixed(1)+'s';
    var prog = Math.min(100, (phaseMs/phaseDur)*100);
    document.getElementById('phaseProg').style.width = prog+'%';
  }, 500);

  // Poll ESP32 setiap 2 detik (tetap berjalan, tapi skip update UI dur saat isEditing=true)
  pollStatus();
  setInterval(pollStatus, 2000);

  // ── Log ───────────────────────────────────────────────────
  function now(){
    var d=new Date();
    return [d.getHours(),d.getMinutes(),d.getSeconds()]
      .map(function(n){return ('0'+n).slice(-2);}).join(':');
  }
  function log(msg,type){
    var cls={ok:'le-ok',err:'le-err',warn:'le-warn',info:'le-info'}[type||'info']||'le-info';
    var el=document.createElement('div');el.className='le';
    el.innerHTML='<span class="le-ts">'+now()+'</span><span class="'+cls+'">'+(type||'info').toUpperCase()+'</span><span class="le-msg">'+msg+'</span>';
    logEl.appendChild(el);logEl.scrollTop=logEl.scrollHeight;
  }
  window.clearLog=function(){logEl.innerHTML='';log('Log cleared','info');};

  function fmt(b){
    if(b<1024)return b+' B';
    if(b<1048576)return (b/1024).toFixed(1)+' KB';
    return (b/1048576).toFixed(2)+' MB';
  }

  // ── File input ────────────────────────────────────────────
  function onFile(file){
    if(!file)return;
    if(!file.name.match(/\.bin$/i)){log('File harus .bin!','err');return;}
    fName.textContent=file.name;
    fSize.textContent=fmt(file.size);
    row.classList.add('show');
    dz.classList.add('has-file');
    flash.disabled=false;
    res.className='result';
    log('File: '+file.name+' ('+fmt(file.size)+')','ok');
  }
  inp.addEventListener('change',function(){if(inp.files&&inp.files[0])onFile(inp.files[0]);});
  rmBtn.addEventListener('click',function(e){
    e.preventDefault();e.stopPropagation();
    inp.value='';row.classList.remove('show');dz.classList.remove('has-file');
    flash.disabled=true;fName.textContent='–';fSize.textContent='–';res.className='result';
    log('File removed','warn');
  });

  ['dragenter','dragover'].forEach(function(ev){
    dz.addEventListener(ev,function(e){e.preventDefault();e.stopPropagation();dz.classList.add('drag-over');});
  });
  dz.addEventListener('dragleave',function(e){e.preventDefault();e.stopPropagation();dz.classList.remove('drag-over');});
  dz.addEventListener('drop',function(e){
    e.preventDefault();e.stopPropagation();dz.classList.remove('drag-over');
    var f=e.dataTransfer&&e.dataTransfer.files&&e.dataTransfer.files[0];
    if(f){try{var dt=new DataTransfer();dt.items.add(f);inp.files=dt.files;}catch(ex){}onFile(f);}
  });

  // ── OTA Upload ────────────────────────────────────────────
  window.startUpload=function(){
    var file=inp.files&&inp.files[0];
    if(!file){log('Pilih file .bin dulu!','warn');return;}
    flash.disabled=true;progW.classList.add('show');res.className='result';
    log('Memulai OTA upload...','info');
    var fd=new FormData();fd.append('update',file);
    var xhr=new XMLHttpRequest();
    var t0=Date.now();var m25=false,m50=false,m75=false;
    xhr.upload.onprogress=function(e){
      if(!e.lengthComputable)return;
      var p=Math.round(e.loaded/e.total*100);
      var rate=e.loaded/((Date.now()-t0)/1000||.001);
      progB.style.width=p+'%';pct.textContent=p+'%';
      xfr.textContent=fmt(e.loaded)+' / '+fmt(e.total);
      spd.textContent=fmt(Math.round(rate))+'/s';
      if(p>=25&&!m25){log('25% selesai','info');m25=true;}
      if(p>=50&&!m50){log('50% selesai','info');m50=true;}
      if(p>=75&&!m75){log('75% selesai','info');m75=true;}
    };
    xhr.onload=function(){
      if(xhr.status===200){
        log('Flash berhasil! Rebooting...','ok');
        res.className='result ok';res.textContent='✓ UPDATE SUKSES — Device sedang reboot';
      } else {
        log('Gagal! HTTP '+xhr.status,'err');
        res.className='result fail';res.textContent='✗ GAGAL — HTTP '+xhr.status;
        flash.disabled=false;
      }
    };
    xhr.onerror=function(){
      log('Connection error!','err');res.className='result fail';
      res.textContent='✗ CONNECTION ERROR';flash.disabled=false;
    };
    xhr.open('POST','/update',true);
    xhr.setRequestHeader('Authorization','Basic '+btoa('admin:admin'));
    xhr.send(fd);
  };

  log('Dashboard ready','info');
})();
</script>
</body>
</html>
)rawliteral";

// ─────────────────────────────────────────────────────────────
//  Traffic Light Helpers
// ─────────────────────────────────────────────────────────────
struct TrafficPins { uint8_t red, yel, grn; };

TrafficPins UTARA   = { PIN_U_RED, PIN_U_YEL, PIN_U_GRN };
TrafficPins SELATAN = { PIN_S_RED, PIN_S_YEL, PIN_S_GRN };
TrafficPins TIMUR   = { PIN_T_RED, PIN_T_YEL, PIN_T_GRN };
TrafficPins BARAT   = { PIN_B_RED, PIN_B_YEL, PIN_B_GRN };

void setLight(TrafficPins tp, bool red, bool yel, bool grn) {
  digitalWrite(tp.red, red  ? HIGH : LOW);
  digitalWrite(tp.yel, yel  ? HIGH : LOW);
  digitalWrite(tp.grn, grn  ? HIGH : LOW);
}

void allRed() {
  setLight(UTARA,   true, false, false);
  setLight(SELATAN, true, false, false);
  setLight(TIMUR,   true, false, false);
  setLight(BARAT,   true, false, false);
}

void applyPhase(Phase p) {
  switch (p) {
    case PHASE_NS_GREEN:
      setLight(UTARA,   false, false, true);
      setLight(SELATAN, false, false, true);
      setLight(TIMUR,   true,  false, false);
      setLight(BARAT,   true,  false, false);
      Serial.println("[FASE] U+S=HIJAU | T+B=MERAH");
      break;
    case PHASE_NS_YELLOW:
      setLight(UTARA,   false, true,  false);
      setLight(SELATAN, false, true,  false);
      setLight(TIMUR,   true,  false, false);
      setLight(BARAT,   true,  false, false);
      Serial.println("[FASE] U+S=KUNING | T+B=MERAH");
      break;
    case PHASE_EW_GREEN:
      setLight(UTARA,   true,  false, false);
      setLight(SELATAN, true,  false, false);
      setLight(TIMUR,   false, false, true);
      setLight(BARAT,   false, false, true);
      Serial.println("[FASE] T+B=HIJAU | U+S=MERAH");
      break;
    case PHASE_EW_YELLOW:
      setLight(UTARA,   true,  false, false);
      setLight(SELATAN, true,  false, false);
      setLight(TIMUR,   false, true,  false);
      setLight(BARAT,   false, true,  false);
      Serial.println("[FASE] T+B=KUNING | U+S=MERAH");
      break;
  }
}

unsigned long phaseDuration(Phase p) {
  switch (p) {
    case PHASE_NS_GREEN:  return DUR_GRN;
    case PHASE_NS_YELLOW: return DUR_YEL;
    case PHASE_EW_GREEN:  return DUR_GRN;
    case PHASE_EW_YELLOW: return DUR_YEL;
    default: return DUR_RED;
  }
}

Phase nextPhase(Phase p) {
  switch (p) {
    case PHASE_NS_GREEN:  return PHASE_NS_YELLOW;
    case PHASE_NS_YELLOW: return PHASE_EW_GREEN;
    case PHASE_EW_GREEN:  return PHASE_EW_YELLOW;
    case PHASE_EW_YELLOW: return PHASE_NS_GREEN;
    default: return PHASE_NS_GREEN;
  }
}

// ─────────────────────────────────────────────────────────────
//  HTTP Handlers
// ─────────────────────────────────────────────────────────────
void handleRoot() {
  if (!server.authenticate(OTA_USERNAME, OTA_PASSWORD))
    return server.requestAuthentication();
  server.send(200, "text/html", OTA_PAGE);
}

void handleStatus() {
  if (!server.authenticate(OTA_USERNAME, OTA_PASSWORD))
    return server.requestAuthentication();

  unsigned long elapsed = millis() - phaseStart;
  String json = "{";
  json += "\"phase\":"   + String((int)currentPhase) + ",";
  json += "\"elapsed\":" + String(elapsed) + ",";
  json += "\"red\":"     + String(DUR_RED) + ",";
  json += "\"yel\":"     + String(DUR_YEL) + ",";
  json += "\"grn\":"     + String(DUR_GRN);
  json += "}";

  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", json);
}

void handleSetDur() {
  if (!server.authenticate(OTA_USERNAME, OTA_PASSWORD))
    return server.requestAuthentication();

  if (!server.hasArg("plain")) {
    server.send(400, "text/plain", "No body");
    return;
  }

  String body = server.arg("plain");
  StaticJsonDocument<128> doc;
  DeserializationError err = deserializeJson(doc, body);

  if (err) {
    server.send(400, "text/plain", "JSON error");
    return;
  }

  if (doc.containsKey("red")) DUR_RED = (unsigned long)doc["red"];
  if (doc.containsKey("yel")) DUR_YEL = (unsigned long)doc["yel"];
  if (doc.containsKey("grn")) DUR_GRN = (unsigned long)doc["grn"];

  DUR_RED = constrain(DUR_RED, 1000UL, 60000UL);
  DUR_YEL = constrain(DUR_YEL, 1000UL, 60000UL);
  DUR_GRN = constrain(DUR_GRN, 1000UL, 60000UL);

  Serial.printf("[DUR] Merah=%lums Kuning=%lums Hijau=%lums\n", DUR_RED, DUR_YEL, DUR_GRN);
  server.send(200, "text/plain", "OK");
}

void handleOTAUpload() {
  HTTPUpload& upload = server.upload();
  switch (upload.status) {
    case UPLOAD_FILE_START:
      Serial.printf("OTA Start: %s\n", upload.filename.c_str());
      allRed();
      if (!Update.begin(UPDATE_SIZE_UNKNOWN)) Update.printError(Serial);
      break;
    case UPLOAD_FILE_WRITE:
      if (Update.write(upload.buf, upload.currentSize) != upload.currentSize)
        Update.printError(Serial);
      break;
    case UPLOAD_FILE_END:
      if (Update.end(true)) Serial.printf("OTA OK: %u bytes\n", upload.totalSize);
      else Update.printError(Serial);
      break;
    default: break;
  }
}

void handleOTAResult() {
  if (!server.authenticate(OTA_USERNAME, OTA_PASSWORD))
    return server.requestAuthentication();
  server.send(200, "text/plain", Update.hasError() ? "FAIL" : "OK");
  delay(1000);
  ESP.restart();
}

// ─────────────────────────────────────────────────────────────
//  Setup
// ─────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);

  uint8_t pins[] = {
    PIN_U_RED, PIN_U_YEL, PIN_U_GRN,
    PIN_S_RED, PIN_S_YEL, PIN_S_GRN,
    PIN_T_RED, PIN_T_YEL, PIN_T_GRN,
    PIN_B_RED, PIN_B_YEL, PIN_B_GRN
  };
  for (uint8_t p : pins) {
    pinMode(p, OUTPUT);
    digitalWrite(p, LOW);
  }
  allRed();
  delay(500);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting WiFi");
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.println();
  Serial.print("IP: "); Serial.println(WiFi.localIP());

  if (MDNS.begin(HOSTNAME))
    Serial.printf("mDNS: http://%s.local\n", HOSTNAME);

  server.on("/",        HTTP_GET,  handleRoot);
  server.on("/status",  HTTP_GET,  handleStatus);
  server.on("/setdur",  HTTP_POST, handleSetDur);
  server.on("/update",  HTTP_POST, handleOTAResult, handleOTAUpload);
  server.begin();
  Serial.println("HTTP Server OK");

  currentPhase = PHASE_NS_GREEN;
  phaseStart   = millis();
  applyPhase(currentPhase);
}

// ─────────────────────────────────────────────────────────────
//  Loop
// ─────────────────────────────────────────────────────────────
void loop() {
  server.handleClient();

  unsigned long now = millis();
  if (now - phaseStart >= phaseDuration(currentPhase)) {
    currentPhase = nextPhase(currentPhase);
    phaseStart   = now;
    applyPhase(currentPhase);
  }
}
