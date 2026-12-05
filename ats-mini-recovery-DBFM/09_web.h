// SPDX-FileCopyrightText: 2025-2026 JIN (GNBD)
// SPDX-License-Identifier: MIT
// Part of ats-mini-recovery-theme. Included by the main .ino in this order.

// ---------------------------------------------------------------------------
// Background web server (always running unless disabled)
// ---------------------------------------------------------------------------

static String htmlEsc(const String &s)
{
  String o = s;
  o.replace("&", "&amp;");
  o.replace("<", "&lt;");
  o.replace(">", "&gt;");
  o.replace("\"", "&quot;");
  o.replace("'", "&#39;");
  return o;
}

static String fmtBytes(uint32_t b)
{
  char buf[24];
  if(b >= 1024UL * 1024)    snprintf(buf, sizeof(buf), "%.1f MB", b / 1048576.0);
  else if(b >= 1024UL * 10) snprintf(buf, sizeof(buf), "%.0f KB", b / 1024.0);
  else if(b >= 1024UL)      snprintf(buf, sizeof(buf), "%.1f KB", b / 1024.0);
  else                      snprintf(buf, sizeof(buf), "%u B", (unsigned)b);
  return String(buf);
}

static uint32_t appImageSize(const esp_partition_t *p)
{
  if(p->type != ESP_PARTITION_TYPE_APP) return 0;

  uint8_t hdr[24];
  if(esp_partition_read(p, 0, hdr, sizeof(hdr)) != ESP_OK) return 0;
  if(hdr[0] != 0xE9) return 0;

  uint8_t segs = hdr[1];
  if(segs == 0 || segs > 16) return 0;
  bool hashAppended = (hdr[23] != 0);

  uint32_t off = 24;
  uint32_t total = 24;
  for(uint8_t i = 0; i < segs; i++)
  {
    uint8_t sh[8];
    if(esp_partition_read(p, off, sh, sizeof(sh)) != ESP_OK) return 0;
    uint32_t len = (uint32_t)sh[4] | ((uint32_t)sh[5] << 8) |
                   ((uint32_t)sh[6] << 16) | ((uint32_t)sh[7] << 24);
    if(len == 0 || off + 8 + len > p->size) return 0;
    off += 8 + len;
    total += 8 + len;
  }
  if(hashAppended) total += 32;
  return (total <= p->size) ? total : 0;
}

static String buildPartitionRows()
{
  String rows;
  esp_partition_iterator_t it =
    esp_partition_find(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, NULL);

  while(it)
  {
    const esp_partition_t *p = esp_partition_get(it);

    uint32_t size = p->size;
    uint32_t used = 0;
    bool known = false;

    if(p->type == ESP_PARTITION_TYPE_APP)
    {
      used = appImageSize(p);
      known = true;
    }
    else if(strcmp(p->label, "littlefs") == 0)
    {
      size = (uint32_t)LittleFS.totalBytes();
      used = (uint32_t)LittleFS.usedBytes();
      known = true;
    }

    rows += "<div class='row'><span><span class='mono'>";
    rows += p->label;
    rows += "</span><span class='muted sm' style='display:block'>0x";
    {
      char a[16];
      snprintf(a, sizeof(a), "%06X", (unsigned)p->address);
      rows += a;
    }
    rows += " &middot; ";
    rows += fmtBytes(p->size);
    rows += "</span></span>";

    if(known)
    {
      uint32_t freeb = (size > used) ? (size - used) : 0;
      int pct = size ? (int)((uint64_t)used * 100 / size) : 0;
      rows += "<span class='mono sm' style='text-align:right'>" + fmtBytes(used) +
              " used<span class='muted' style='display:block'>" + fmtBytes(freeb) +
              " free &middot; " + String(pct) + "%</span></span>";
    }
    else
    {
      rows += "<span class='mono sm muted' style='text-align:right'>used &mdash;</span>";
    }

    rows += "</div>";
    it = esp_partition_next(it);
  }
  return rows;
}

static String buildFileRows()
{
  String names[32];
  int n = 0;
  File root = LittleFS.open("/", "r");
  if(root && root.isDirectory())
  {
    File f = root.openNextFile();
    while(f && n < 32)
    {
      if(!f.isDirectory()) names[n++] = String(f.name());
      f = root.openNextFile();
    }
    root.close();
  }

  for(int i = 1; i < n; i++)
  {
    String k = names[i];
    int j = i - 1;
    while(j >= 0 && names[j] > k) { names[j + 1] = names[j]; j--; }
    names[j + 1] = k;
  }

  if(n == 0) return "<div class='row'><span class='muted'>(no files)</span></div>";

  String rows;
  for(int i = 0; i < n; i++)
  {
    File f = LittleFS.open("/" + names[i], "r");
    uint32_t sz = f ? f.size() : 0;
    if(f) f.close();

    String en = htmlEsc(names[i]);
    rows += "<div class='row'><div class='fname'>" + en +
            "<div class='muted sm'>" + fmtBytes(sz) + "</div></div><div class='acts'>";
    rows += "<button class='btn sm get' data-act='get' data-name='" + en + "'>Get</button>";
    if(names[i].endsWith(".bin"))
    {
      rows += "<button class='btn sm' data-act='flash' data-slot='0' data-name='" + en + "'>App0</button>";
      rows += "<button class='btn sm' data-act='flash' data-slot='1' data-name='" + en + "'>App1</button>";
    }
    rows += "<button class='btn sm del' data-act='del' data-name='" + en + "'>Del</button>";
    rows += "</div></div>";
  }
  return rows;
}

static const char WEB_CSS[] PROGMEM = R"CSS(
:root{
 --bg:#f2f2f7;--card:#ffffff;--fill:#e5e5ea;
 --fill-soft:rgba(120,120,128,.12);--sep:rgba(60,60,67,.12);
 --text:#1c1c1e;--sub:#8e8e93;
 --blue:#007aff;--blue-soft:rgba(0,122,255,.12);
 --green:#34c759;--green-soft:rgba(52,199,89,.14);
 --orange:#ff9500;--red:#ff3b30;--red-soft:rgba(255,59,48,.12);
 --shadow:0 2px 10px rgba(0,0,0,.035);
}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{margin:0;min-height:100dvh;background:var(--bg);color:var(--text);
 font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,"Helvetica Neue",sans-serif;
 -webkit-font-smoothing:antialiased;padding-bottom:calc(28px + env(safe-area-inset-bottom))}
.header{position:sticky;top:0;z-index:30;background:rgba(242,242,247,.86);
 backdrop-filter:blur(20px);-webkit-backdrop-filter:blur(20px);
 border-bottom:.5px solid var(--sep)}
.header-inner{max-width:780px;margin:0 auto;padding:12px 16px 10px}
.title-bar{display:flex;align-items:center;justify-content:space-between;gap:10px;margin-bottom:10px}
.large-title{margin:0;font-size:24px;font-weight:800;letter-spacing:-.03em}
.sub-pill{display:inline-flex;align-items:center;gap:6px;padding:5px 11px;
 border-radius:999px;background:var(--card);font-size:12px;font-weight:600;
 color:var(--text);box-shadow:var(--shadow);white-space:nowrap}
.dot{width:7px;height:7px;border-radius:50%;background:var(--green)}
.seg-bar{display:flex;gap:4px;background:var(--fill-soft);padding:3px;
 border-radius:12px;overflow-x:auto;scrollbar-width:none}
.seg-bar::-webkit-scrollbar{display:none}
.seg-bar .tab{appearance:none;border:0;background:transparent;color:var(--sub);
 font:inherit;font-size:13px;font-weight:600;padding:7px 12px;border-radius:9px;
 cursor:pointer;flex:1;white-space:nowrap;transition:all .15s ease;text-align:center}
.seg-bar .tab.on{background:var(--card);color:var(--text);
 box-shadow:0 1px 4px rgba(0,0,0,.08)}
.seg-bar .seg-tab{appearance:none;border:0;background:transparent;color:var(--sub);
 font:inherit;font-size:13px;font-weight:600;padding:7px 12px;border-radius:9px;
 cursor:pointer;flex:1;white-space:nowrap;transition:all .15s ease;text-align:center}
.seg-bar .seg-tab.active{background:var(--card);color:var(--text);
 box-shadow:0 1px 4px rgba(0,0,0,.08)}
.main{max-width:780px;margin:0 auto;padding:16px 14px}
.pane{display:none;flex-direction:column;gap:14px}
.pane.on{display:flex}
.sec-label{font-size:12.5px;font-weight:600;color:var(--sub);padding:0 6px}
.grid-2{display:grid;grid-template-columns:1fr;gap:12px}
@media(min-width:600px){.grid-2{grid-template-columns:1fr 1fr}}
.card{background:var(--card);border-radius:20px;padding:16px;
 box-shadow:var(--shadow);border:0}
.card h2{font-size:15px;font-weight:700;margin:0 0 10px;color:var(--text);
 letter-spacing:0;text-transform:none;display:block}
.card h2:before{content:none}
.slot-head{display:flex;align-items:center;justify-content:space-between;margin-bottom:8px}
.slot-addr{font-family:ui-monospace,Consolas,monospace;font-size:12px;
 font-weight:600;color:var(--sub)}
.pill{font-size:11.5px;font-weight:700;padding:4px 10px;border-radius:999px;
 background:var(--fill-soft);color:var(--sub)}
.pill.active{background:var(--green-soft);color:#1a9e42}
.pill.blue{background:var(--blue-soft);color:var(--blue)}
.fw-name{font-size:20px;font-weight:800;letter-spacing:-.02em;margin-bottom:2px;
 overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.fw-ver{font-size:13px;color:var(--sub);margin-bottom:12px}
.group-rows{background:var(--bg);border-radius:14px;padding:2px 14px;margin-bottom:12px}
.g-row{display:flex;align-items:center;justify-content:space-between;padding:10px 0;
 border-bottom:.5px solid var(--sep);font-size:13px}
.g-row:last-child{border-bottom:none}
.g-row span:first-child{color:var(--sub)}
.g-row span:last-child{font-weight:600;font-family:ui-monospace,Consolas,monospace;
 font-size:12.5px}
.btn-row{display:flex;gap:8px;flex-wrap:wrap}
.btn{appearance:none;border:0;background:var(--fill-soft);color:var(--blue);
 font:inherit;font-size:14px;font-weight:600;padding:11px 14px;border-radius:12px;
 cursor:pointer;flex:1;transition:transform .1s ease,opacity .12s ease;
 text-decoration:none;display:inline-flex;align-items:center;justify-content:center}
.btn:active{transform:scale(.975);opacity:.85}
.btn.primary{background:var(--blue);color:#fff}
.btn.danger{background:var(--red-soft);color:var(--red)}
.btn.ghost{background:var(--fill-soft);color:var(--text)}
.btn.get{background:var(--blue-soft);color:var(--blue)}
.btn.del{background:var(--red-soft);color:var(--red)}
.btn.sm{padding:7px 11px;font-size:12.5px;border-radius:9px;flex:0}
.meter-track{height:8px;border-radius:999px;background:var(--fill-soft);
 overflow:hidden;margin-top:8px}
.meter-fill{height:100%;border-radius:999px;background:var(--blue);
 transition:width .2s ease}
.storage-head{display:flex;justify-content:space-between;align-items:center;gap:10px}
.storage-head span:first-child{font-size:15px;font-weight:700}
.storage-val{font-size:13px;font-weight:600;color:var(--blue);white-space:nowrap}
.dropzone{display:block;background:var(--blue-soft);
 border:1.5px dashed rgba(0,122,255,.4);border-radius:16px;padding:24px 16px;
 text-align:center;cursor:pointer}
.dropzone strong{display:block;font-size:14.5px;color:var(--blue);margin-bottom:4px}
.dropzone span{font-size:12.5px;color:var(--sub)}
.hidden{display:none!important}
input,select{background:var(--fill-soft);color:var(--text);border:0;border-radius:12px;
 padding:12px;width:100%;margin:6px 0;font:inherit;font-size:15px}
input:focus,select:focus{outline:2px solid rgba(0,122,255,.35)}
input[type=file]{padding:10px}
input[type=checkbox]{width:auto;accent-color:var(--blue)}
.inset-card{background:var(--card);border-radius:20px;padding:4px 16px;
 box-shadow:var(--shadow)}
.row{display:flex;align-items:center;justify-content:space-between;gap:10px;
 padding:13px 0;border-bottom:.5px solid var(--sep);background:none}
.row:last-child{border-bottom:none}
.fname{min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;
 font-size:14px;font-weight:600}
.acts{display:flex;gap:6px;flex-wrap:wrap;align-items:center}
.mono{font-family:ui-monospace,Consolas,monospace;font-size:12.5px}
.muted{color:var(--sub)}.sm{font-size:12px}
.grid{display:grid;grid-template-columns:auto minmax(0,1fr);gap:12px 16px;font-size:13px}
.grid .k{color:var(--sub)}
.net{display:flex;justify-content:space-between;gap:10px;padding:12px;
 background:var(--bg);border-radius:12px;margin:6px 0;cursor:pointer;
 font-size:13px;font-weight:600}
.net:hover{background:var(--blue-soft);color:var(--blue)}
#wlist{max-height:220px;overflow:auto;margin-top:8px}
.url{display:flex;justify-content:space-between;align-items:center;gap:10px;
 padding:12px 0;border-bottom:.5px solid var(--sep)}
.url:last-child{border-bottom:none}
.url span{min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;
 font-family:ui-monospace,Consolas,monospace;font-size:12px}
.shotwrap{background:#000;border-radius:14px;padding:8px;display:grid;
 place-items:center;overflow:hidden}
#shot{width:100%;max-width:520px;display:block;cursor:pointer;image-rendering:pixelated;
 border-radius:8px}
.shotmsg{color:var(--sub);font-size:11.5px;margin-top:10px;text-align:center}
.part-bar{display:flex;height:30px;border-radius:10px;overflow:hidden;gap:2px;
 margin:0 0 14px}
.part-seg{display:flex;align-items:center;justify-content:center;font-size:10.5px;
 font-weight:700;color:#fff;overflow:hidden;white-space:nowrap}
.modal{display:none;position:fixed;inset:0;background:rgba(0,0,0,.35);z-index:40;
 align-items:center;justify-content:center;padding:20px;backdrop-filter:blur(4px)}
.modalBox{background:var(--card);border-radius:20px;padding:20px;max-width:380px;
 width:100%;box-shadow:0 24px 60px rgba(0,0,0,.18);animation:in .18s ease}
#mtitle{font-size:17px;font-weight:700;margin-bottom:6px}
#mtext{font-size:13.5px;margin-bottom:16px;word-break:break-word;color:var(--sub)}
.pbar{width:100%;height:8px;background:var(--fill-soft);border-radius:999px;
 overflow:hidden;display:none;margin-top:8px}
.pfill{width:0%;height:100%;background:var(--blue);transition:width .2s}
.toast{position:fixed;left:50%;bottom:calc(22px + env(safe-area-inset-bottom));
 transform:translateX(-50%) translateY(16px);background:rgba(28,28,30,.92);
 color:#fff;padding:10px 18px;border-radius:999px;font-size:13px;font-weight:600;
 opacity:0;pointer-events:none;transition:all .2s ease;z-index:50;white-space:nowrap}
.toast.show{opacity:1;transform:translateX(-50%) translateY(0)}
@media(max-width:599px){
 .card{border-radius:18px;padding:15px}
 .large-title{font-size:22px}
 .seg-bar .tab,.seg-bar .seg-tab{font-size:12.5px;padding:7px 10px}
 .btn{min-height:42px}
 .title-bar{gap:8px}
 .sub-pill{max-width:54vw;padding:5px 10px;font-size:11px}
 .sub-pill span:last-child{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
 .row{flex-wrap:wrap}
 .row .acts{width:100%;justify-content:flex-end}
}
)CSS";

static void handleRoot()
{
  if(!webAuthed()) return;
  uint32_t fsUsed  = LittleFS.usedBytes();
  uint32_t fsTotal = LittleFS.totalBytes();
  int fsPct = fsTotal ? (int)((uint64_t)fsUsed * 100 / fsTotal) : 0;

  String html = F("<!DOCTYPE html><html lang='en'><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1,viewport-fit=cover'>"
    "<title>Recovery</title><style>");
  html += FPSTR(WEB_CSS);
  html += F("</style></head><body><header class='header'><div class='header-inner'>"
    "<div class='title-bar'><h1 class='large-title' id='ptitle'>Status</h1>"
    "<div class='sub-pill'><span class='dot'></span><span>");
  html += htmlEsc(currentIp());
  html += F(" &middot; v" RECOVERY_VERSION "</span></div></div>"
    "<nav class='seg-bar'>"
    "<button class='tab on' data-tab='status'>Status</button>"
    "<button class='tab' data-tab='firmware'>Firmware</button>"
    "<button class='tab' data-tab='files'>Files</button>"
    "<button class='tab' data-tab='network'>Network</button>"
    "<button class='tab' data-tab='system'>System</button>"
    "</nav></div></header><main class='main'><div class='panes'>");

  // ---- Status ----
  html += F("<section class='pane on' id='p-status'>");
  html += F("<div class='sec-label'>Boot slots</div><div class='grid-2'>");
  for(int s = 0; s < 2; s++)
  {
    const esp_partition_t *p = esp_partition_find_first(ESP_PARTITION_TYPE_APP,
      static_cast<esp_partition_subtype_t>(
        s ? ESP_PARTITION_SUBTYPE_APP_OTA_1 : ESP_PARTITION_SUBTYPE_APP_OTA_0), NULL);
    esp_app_desc_t d;
    bool has = appImageOk(p) && esp_ota_get_partition_description(p, &d) == ESP_OK;
    bool active = (gBootIsApp1 == (s == 1));
    uint32_t used = has ? (uint32_t)appImageSize(p) : 0;
    char addr[12];
    snprintf(addr, sizeof(addr), "0x%06X", (unsigned)p->address);

    html += F("<div class='card'><div class='slot-head'><span class='slot-addr'>app");
    html += String(s) + " &middot; " + addr + "</span>";
    html += active ? F("<span class='pill active'>Active</span>")
                   : F("<span class='pill'>Standby</span>");
    html += F("</div><div class='fw-name'>");
    html += has ? htmlEsc(String(d.project_name)) : String("Empty");
    html += F("</div><div class='fw-ver'>");
    html += has ? ("v" + htmlEsc(String(d.version))) : String("no firmware");
    html += F("</div><div class='group-rows'>");
    html += "<div class='g-row'><span>Image</span><span>" + fmtBytes(used) +
            " / " + fmtBytes(p->size) + "</span></div>";
    html += "<div class='g-row'><span>Slot</span><span>App" + String(s) +
            "</span></div></div>";
    html += F("<div class='btn-row'><button class='btn primary' data-act='boot' data-href='/boot?slot=");
    html += String(s) + "'>Boot</button></div></div>";
  }
  html += F("</div>");

  html += F("<div class='sec-label'>Storage</div><div class='card'>"
    "<div class='storage-head'><span>LittleFS</span><span class='storage-val'>");
  html += fmtBytes(fsUsed) + " / " + fmtBytes(fsTotal) + " (" + String(fsPct) + "%)";
  html += F("</span></div><div class='meter-track'><div class='meter-fill' style='width:");
  html += String(fsPct);
  html += F("%'></div></div></div>");
  html += F("</section>");

  // ---- Firmware ----
  html += F("<section class='pane' id='p-firmware'>");
  html += F("<div class='sec-label'>Firmware install</div><div class='card'>"
    "<div class='seg-bar' style='margin-bottom:14px'>"
    "<button class='seg-tab active' data-slot='store'>Save only</button>"
    "<button class='seg-tab' data-slot='0'>App0</button>"
    "<button class='seg-tab' data-slot='1'>App1</button></div>"
    "<label class='dropzone' for='fi'><strong>Choose a .bin file</strong>"
    "<span id='finame'>tap to browse</span></label>"
    "<input type='file' id='fi' accept='.bin,.txt,.nvs' class='hidden'>"
    "<select id='tg' class='hidden'><option value='store'>store</option>"
    "<option value='0'>0</option><option value='1'>1</option></select>"
    "<div class='btn-row' style='margin-top:14px'>"
    "<button class='btn primary' id='ubtn' data-act='upload'>Upload</button>"
    "</div></div>");

  html += F("<div class='sec-label'>NET update</div><div class='card'>"
    "<select id='nslot'><option value='0'>App0</option>"
    "<option value='1'>App1</option></select>"
    "<select id='nurl'><option value=''>Loading URLs...</option></select>"
    "<div class='btn-row'><button class='btn primary' data-act='netupdate'>"
    "Download &amp; flash</button></div>"
    "<div id='nmsg' class='muted sm' style='margin-top:10px'></div></div>");

  html += F("<div class='sec-label'>Firmware URLs</div><div class='card'>"
    "<div id='nlist'><span class='muted sm'>Loading...</span></div>"
    "<div class='acts' style='margin-top:10px'>"
    "<input type='text' id='nnew' placeholder='https://.../firmware.bin'"
    " style='flex:1;min-width:0;margin:0'>"
    "<button class='btn get' id='nadd' style='flex:0'>Add</button></div>"
    "<div id='nmsg2' class='muted sm' style='margin-top:8px'></div></div>");
  html += F("</section>");

  // ---- Files ----
  html += F("<div class='pane' id='p-files'><div class='card'>");
  html += buildFileRows();
  html += F("</div></div>");

  // ---- Network ----
  html += F("<div class='pane' id='p-network'><div class='netgrid'>");
  html += F("<div class='card wide'><h2>WiFi</h2>"
    "<input type='text' id='wssid' placeholder='SSID'>"
    "<input type='password' id='wpass' placeholder='Password'>"
    "<div class='acts'>"
    "<button class='btn' data-act='scan'>Scan</button>"
    "<button class='btn' data-act='connect'>Connect</button>"
    "</div>"
    "<div id='wlist'></div>"
    "<div id='wmsg' class='muted sm'></div></div>");
  bool sta = (WiFi.status() == WL_CONNECTED);
  bool ap  = apModeActive;
  String ssid = sta ? WiFi.SSID() : (ap ? "ats-recovery" : "");
  html += F("<div class='card'><h2>Network</h2><div class='grid'>");
  html += "<div class='k'>SSID</div><div>" + htmlEsc(ssid.length() ? ssid : "-") + "</div>";
  html += "<div class='k'>IP</div><div class='mono'>" + htmlEsc(currentIp()) + "</div>";
  html += "<div class='k'>Mode</div><div>" +
          String(sta ? (ap ? "AP+STA" : "Station") : (ap ? "AP" : "Offline")) + "</div>";
  html += "<div class='k'>AP IP</div><div class='mono'>" +
          htmlEsc(ap ? WiFi.softAPIP().toString() : String("-")) + "</div>";
  html += F("</div></div>");
  html += F("<div class='card'><h2>Web account</h2><div class='grid'>");
  html += "<div class='k'>Login</div><div>" + String(gWebAuthOn ? "ON" : "OFF") + "</div>";
  html += "<div class='k'>ID</div><div>" + htmlEsc(gWebUser) + "</div>";
  html += F("</div>"
    "<input type='text' id='auser' placeholder='ID'>"
    "<input type='password' id='apass' placeholder='Password'>"
    "<div class='acts'>"
    "<button class='btn primary' data-act='authset'>Save &amp; enable</button>");
  if(gWebAuthOn)
    html += F("<button class='btn del' data-act='authoff'>Disable</button>");
  html += F("</div></div>");

  html += F("</div></div>");

  // ---- System ----
  html += F("<section class='pane' id='p-system'>");
  html += F("<div class='sec-label'>Callsign</div><div class='card'>");
  html += "<input type='text' id='callin' maxlength='16' "
          "placeholder='HL2ABC (blank = default)' value='" + htmlEsc(gCallsign) + "'>";
  html += F("<label style='display:flex;gap:8px;align-items:center;font-size:14px;margin:8px 0'>"
    "<input type='checkbox' id='greet' style='width:auto;margin:0'");
  if(gGreeting) html += F(" checked");
  html += F("><span>Show greeting (WELCOME)</span></label>"
    "<div class='btn-row'><button class='btn primary' data-act='callsign'>Save</button>"
    "</div></div>");

  html += F("<div class='sec-label'>Device</div><div class='card'>"
    "<h2>Information</h2><div class='grid'>");
  html += "<div class='k'>Recovery</div><div>v" RECOVERY_VERSION "</div>";
  html += "<div class='k'>Chip</div><div>" + String(ESP.getChipModel()) +
          " rev " + String((int)ESP.getChipRevision()) + "</div>";
  html += "<div class='k'>Flash</div><div>" + fmtBytes(ESP.getFlashChipSize()) + "</div>";
  html += "<div class='k'>MAC</div><div class='mono'>" + WiFi.macAddress() + "</div>";
  html += "<div class='k'>Free heap</div><div>" + fmtBytes(ESP.getFreeHeap()) + "</div>";
  html += "<div class='k'>Reset reason</div><div>" + String((int)esp_reset_reason()) + "</div>";
  html += F("</div></div>");

  html += F("<div class='sec-label'>Partitions</div><div class='card'>");
  {
    uint32_t flashTotal = ESP.getFlashChipSize();
    static const char *labels[] = {"app0", "app1", "recovery", "littlefs"};
    static const char *texts[]  = {"app0", "app1", "DBFM", "LittleFS"};
    static const char *colors[] = {"#007aff", "#5856d6", "#ff9500", "#34c759"};
    html += F("<div class='part-bar'>");
    for(int i = 0; i < 4; i++)
    {
      const esp_partition_t *p = esp_partition_find_first(
        ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, labels[i]);
      if(!p) continue;
      int w = flashTotal ? (int)((uint64_t)p->size * 100 / flashTotal) : 0;
      html += "<div class='part-seg' style='width:" + String(w) +
              "%;background:" + colors[i] + "'>" + texts[i] + "</div>";
    }
    html += F("</div>");
  }
  html += buildPartitionRows();
  html += F("</div>");

  html += F("<div class='sec-label'>NVS</div><div class='card'>"
    "<div class='seg-bar' id='nvssel' style='margin-bottom:12px'>"
    "<button class='seg-tab active' data-nvs='sys'>Recovery</button>"
    "<button class='seg-tab' data-nvs='env0'>App0 ENV0</button>"
    "<button class='seg-tab' data-nvs='env1'>App1 ENV1</button>"
    "<button class='seg-tab' data-nvs='sysnvs'>System nvs</button></div>"
    "<div id='nvsstats' class='muted sm' style='margin-bottom:8px'></div>"
    "<div id='nvsns'><span class='muted sm'>Loading...</span></div></div>");

  html += F("<div class='sec-label'>NVS keys</div><div class='card'>"
    "<div id='nvsnsname' class='muted sm'>Select a namespace above</div>"
    "<div id='nvskeys' style='margin-top:6px'></div>"
    "<div id='nvsadd' style='display:none;margin-top:12px'>"
    "<input type='text' id='nvskey' placeholder='key'>"
    "<select id='nvstype'><option value='str'>str</option>"
    "<option value='i32'>i32</option><option value='u32'>u32</option>"
    "<option value='i16'>i16</option><option value='u16'>u16</option>"
    "<option value='u8'>u8</option><option value='i8'>i8</option></select>"
    "<input type='text' id='nvsval' placeholder='value'>"
    "<div class='btn-row'><button class='btn primary' id='nvsaddbtn'>Add / save</button>"
    "</div></div></div>");

  html += F("<div class='sec-label'>NVS tools</div><div class='card'>"
    "<div class='btn-row'>"
    "<button class='btn' id='nvsbackup'>Backup</button>"
    "<button class='btn' id='nvsjson'>Export JSON</button>"
    "<button class='btn' id='nvsimport'>Import JSON</button>"
    "<button class='btn' id='nvsrestore'>Restore</button></div>"
    "<div class='btn-row' style='margin-top:8px'>"
    "<button class='btn danger' id='nvserasens'>Erase namespace</button>"
    "<button class='btn danger' id='nvseraseall'>Erase store</button></div>"
    "<div id='nvsmsg' class='muted sm' style='margin-top:8px'></div></div>");
  html += F("</section>");

  html += F("</div></main>");
  html += F("<div class='toast' id='toast'></div>");

  html += F("<div class='modal' id='mbox'><div class='modalBox'>"
    "<div id='mtitle'></div><div id='mtext' class='muted'></div>"
    "<div class='acts'><button class='btn primary' id='myes'>Yes</button>"
    "<button class='btn ghost' id='mno'>No</button></div>"
    "</div></div>");

  html += F("<div class='modal' id='pbox'><div class='modalBox'>"
    "<div id='ptitle'></div>"
    "<div class='pbar' id='pbar2' style='display:block;margin-top:10px'>"
    "<div class='pfill' id='pfill2'></div></div>"
    "<div id='pmsg' class='muted sm' style='margin-top:10px'></div>"
    "</div></div>");

  html += F("<script>"
    "var busy=false;"
    "function $(id){return document.getElementById(id);}"
    "function toast(m){var t=$('toast');if(!t)return;t.textContent=m;t.classList.add('show');"
    "clearTimeout(window.__tt);window.__tt=setTimeout(function(){t.classList.remove('show');},1800);}"
    "function show(id){var ps=document.querySelectorAll('.pane');"
    "for(var i=0;i<ps.length;i++)ps[i].classList.remove('on');"
    "var t=document.getElementById('p-'+id);if(t)t.classList.add('on');"
    "var bs=document.querySelectorAll('.tab');"
    "for(var i=0;i<bs.length;i++)bs[i].classList.toggle('on',bs[i].getAttribute('data-tab')===id);"
    "var T={status:['Status','Device overview and quick actions'],"
    "firmware:['Firmware','Upload or flash a firmware image'],"
    "files:['Files','LittleFS storage and file actions'],"
    "network:['Network','WiFi, web server and account'],"
    "system:['System','Device, memory and partitions']};"
    "if(T[id]){$('ptitle').textContent=T[id][0];}}"
    "var tabs=document.querySelectorAll('.tab');"
    "for(var i=0;i<tabs.length;i++)tabs[i].addEventListener('click',function(e){"
    "e.preventDefault();show(this.getAttribute('data-tab'));});"

    // ---- progress modal ----
    "function pOpen(t){$('ptitle').textContent=t;$('pfill2').style.width='0%';"
    "$('pmsg').textContent='';$('pbox').style.display='flex';}"
    "function pSet(p,m){$('pfill2').style.width=p+'%';$('pmsg').textContent=m;}"
    "function pClose(){$('pbox').style.display='none';}"

    // ---- upload ----
    "function go(){if(busy)return;var f=$('fi').files[0];if(!f)return;"
    "var tg=$('tg').value;busy=true;$('ubtn').disabled=true;"
    "pOpen(tg==='store'?'Uploading file':'Uploading firmware');"
    "var fd=new FormData();fd.append('file',f);var x=new XMLHttpRequest();"
    "x.upload.onprogress=function(e){if(e.lengthComputable){var p=Math.round(e.loaded/e.total*100);"
    "pSet(p,'Uploading '+p+'%');}};"
    "x.onload=function(){busy=false;$('ubtn').disabled=false;"
    "if(x.status>=400){pSet(100,'Rejected - device busy');return;}"
    "if(tg!=='store'){startFlash(tg,f.name);}"
    "else{pSet(100,'Saved');toast('Saved');setTimeout(function(){pClose();location.reload();},800);}};"
    "x.onerror=function(){pSet(100,'Upload failed');"
    "busy=false;$('ubtn').disabled=false;};"
    "x.open('POST','/upload');x.send(fd);}"

    // ---- flash progress ----
    "function startFlash(slot,name){"
    "pOpen('Flashing App'+slot);pSet(0,'Starting...');"
    "fetch('/flash?slot='+slot+'&name='+encodeURIComponent(name))"
    ".then(function(r){if(!r.ok)throw new Error('busy');return r.json();}).then(function(){"
    "var last=Date.now();"
    "var iv=setInterval(function(){"
    "if(Date.now()-last>30000){clearInterval(iv);pSet(100,'Lost contact with the device');return;}"
    "fetch('/flashstatus').then(function(r){return r.json();}).then(function(s){"
    "last=Date.now();"
    "if(s.pct>=0&&s.pct<=100){pSet(s.pct,s.msg);}"
    "else if(s.pct===101){clearInterval(iv);pSet(100,'Done! Booting App'+slot+'...');}"
    "else if(s.pct===102){clearInterval(iv);pSet(100,'Failed: '+s.msg);}"
    "else if(!s.busy){clearInterval(iv);pSet(100,'Device restarted');}"
    "}).catch(function(){});},400);})"
    ".catch(function(){pSet(100,'Flash request failed - device busy?');});"
    "return false;}"

    // ---- wifi ----
    "function scan(){$('wmsg').textContent='Scanning...';"
    "fetch('/scan').then(function(r){return r.json();}).then(function(a){"
    "var l=$('wlist');l.innerHTML='';"
    "if(!a.length){$('wmsg').textContent='No networks found';return;}"
    "a.forEach(function(n){var d=document.createElement('div');d.className='net';"
    "var s=document.createElement('span');s.textContent=n.ssid;"
    "var m=document.createElement('span');m.className='muted sm';"
    "m.textContent=n.rssi+' dBm'+(n.secure?' - sec':' - open');"
    "d.appendChild(s);d.appendChild(m);"
    "d.onclick=function(){$('wssid').value=n.ssid;$('wpass').focus();};"
    "l.appendChild(d);});"
    "$('wmsg').textContent=a.length+' networks - tap one to fill SSID';"
    "}).catch(function(){$('wmsg').textContent='Scan failed';});}"
    "function connect(){var s=$('wssid').value;"
    "if(!s){$('wmsg').textContent='Enter an SSID first';return;}"
    "var p=$('wpass').value;"
    "$('wmsg').textContent='Connecting to '+s+' ...';"
    "fetch('/connect?ssid='+encodeURIComponent(s)+'&pass='+encodeURIComponent(p))"
    ".then(function(r){return r.json();}).then(function(){"
    "var t=Date.now();"
    "var iv=setInterval(function(){"
    "fetch('/status').then(function(r){return r.json();}).then(function(st){"
    "if(st.connected){clearInterval(iv);"
    "$('wmsg').textContent='Connected: '+st.ssid+' @ '+st.ip;"
    "setTimeout(function(){location.reload();},2500);}"
    "else if(Date.now()-t>20000){clearInterval(iv);"
    "$('wmsg').textContent='Failed or timeout - check the password';}"
    "}).catch(function(){});},1000);})"
    ".catch(function(){$('wmsg').textContent='Connect request failed';});}"

    // ---- firmware URLs (stored in /update_url.txt on the device) ----
    "function renderNet(a){"
    "var s=$('nurl');if(s){s.innerHTML='';if(!a.length){var o=document.createElement('option');"
    "o.value='';o.textContent='No URLs configured';s.appendChild(o);}"
    "else a.forEach(function(u){var o2=document.createElement('option');o2.value=u;"
    "var n=u.split('/');o2.textContent=n[n.length-1]||u;s.appendChild(o2);});}"
    "var l=$('nlist');if(l){l.innerHTML='';if(!a.length){var e=document.createElement('span');"
    "e.className='muted';e.textContent='No URLs saved';l.appendChild(e);}"
    "else a.forEach(function(u,i){var d=document.createElement('div');d.className='url';"
    "var t=document.createElement('span');t.className='mono sm';t.textContent=u;t.title=u;"
    "var b=document.createElement('button');b.className='btn del sm';b.textContent='Delete';"
    "b.onclick=function(){netDel(i);};d.appendChild(t);d.appendChild(b);l.appendChild(d);});}}"
    "function loadNet(){fetch('/netlist').then(function(r){return r.json();})"
    ".then(renderNet).catch(function(){});}"
    "function netAdd(){var v=$('nnew').value.trim();if(!v)return;"
    "$('nmsg2').textContent='Saving...';"
    "fetch('/netlist/add?url='+encodeURIComponent(v)).then(function(r){if(!r.ok)throw 0;return r.json();})"
    ".then(function(a){$('nnew').value='';$('nmsg2').textContent='Saved';renderNet(a);toast('Saved');})"
    ".catch(function(){$('nmsg2').textContent='Add failed - use an http(s) URL';});}"
    "function netDel(i){fetch('/netlist/del?i='+i+'&t='+Date.now())"
    ".then(function(r){return r.json();}).then(function(a){renderNet(a);toast('Removed');})"
    ".catch(function(){});}"
    "var sbtns=document.querySelectorAll('.seg-tab[data-slot]');"
    "for(var i=0;i<sbtns.length;i++)sbtns[i].addEventListener('click',function(){"
    "for(var j=0;j<sbtns.length;j++)sbtns[j].classList.remove('active');"
    "this.classList.add('active');var tg=$('tg');if(tg)tg.value=this.getAttribute('data-slot');});"
    "var fin=$('fi');if(fin)fin.onchange=function(){var f=this.files[0];"
    "var n=$('finame');if(n)n.textContent=f?f.name:'tap to browse';};"
    "var nb=$('nadd');if(nb)nb.onclick=netAdd;"
    "var ni=$('nnew');if(ni)ni.addEventListener('keydown',"
    "function(e){if(e.key==='Enter'){e.preventDefault();netAdd();}});"
    "function startNetFlash(slot,url){"
    "pOpen('NET Update -> App'+slot);pSet(0,'Downloading...');"
    "fetch('/netflash?slot='+slot+'&url='+encodeURIComponent(url))"
    ".then(function(r){if(!r.ok)throw new Error('busy');return r.json();}).then(function(){"
    "var last=Date.now();var iv=setInterval(function(){"
    "if(Date.now()-last>60000){clearInterval(iv);pSet(100,'Lost contact with the device');return;}"
    "fetch('/flashstatus').then(function(r){return r.json();}).then(function(s){"
    "last=Date.now();if(s.pct>=0&&s.pct<=100){pSet(s.pct,s.msg);}"
    "else if(s.pct===101){clearInterval(iv);pSet(100,'Done! Booting App'+slot+'...');}"
    "else if(s.pct===102){clearInterval(iv);pSet(100,'Failed: '+s.msg);}"
    "else if(!s.busy){clearInterval(iv);pSet(100,'Device restarted');}"
    "}).catch(function(){});},500);})"
    ".catch(function(){pSet(100,'NET update request failed - busy?');});}"

    // ---- confirmation modal: every action asks Yes/No first ----
    "var CONFIRM={"
    "scan:['Scan','Search for nearby WiFi networks?'],"
    "connect:['Connect','Switch network? The page will reload.'],"
    "upload:['Upload','Send this file to the device?'],"
    "flash:['Flash','Overwrite the slot, then reboot into it?'],"
    "netupdate:['NET Update','Download this URL and flash the selected slot?'],"
    "boot:['Boot','Reboot into this app?'],"
    "web:['Web server','Change the web server state?'],"
    "del:['Delete','Delete this file permanently?'],"
    "authset:['Web account','Save and enable login?'],"
    "authoff:['Web account','Disable login?'],"
    "callsign:['Callsign','Save the boot callsign?'],"
    "get:['Download','Download this file?']};"
    "var mtarget=null;"
    "function askText(el,def){var s=el.getAttribute('data-name');"
    "var slot=el.getAttribute('data-slot');var p=[];"
    "if(slot!==null)p.push('App'+slot);if(s)p.push(s);"
    "return p.length?p.join(' / ')+': '+def:def;}"
    "function askClose(){$('mbox').style.display='none';mtarget=null;}"
    "function runAction(el){var a=el.getAttribute('data-act');"
    "if(a==='scan')scan();"
    "else if(a==='connect')connect();"
    "else if(a==='upload')go();"
    "else if(a==='flash')startFlash(el.getAttribute('data-slot'),el.getAttribute('data-name'));"
    "else if(a==='netupdate'){var u=$('nurl').value;if(!u){$('nmsg').textContent='Select a URL';return;}"
    "startNetFlash($('nslot').value,u);}"
    "else if(a==='get')location.href='/download?name='+encodeURIComponent(el.getAttribute('data-name'));"
    "else if(a==='del')location.href='/delete?name='+encodeURIComponent(el.getAttribute('data-name'));"
    "else if(a==='authset')location.href='/webauth?on=1&user='+encodeURIComponent($('auser').value)+'&pass='+encodeURIComponent($('apass').value);"
    "else if(a==='authoff')location.href='/webauth?on=0';"
    "else if(a==='callsign')location.href='/callsign?text='+encodeURIComponent($('callin').value)+'&greet='+($('greet').checked?'1':'0');"
    "else location.href=el.getAttribute('data-href');}"
    "document.addEventListener('click',function(e){"
    "var el=e.target.closest?e.target.closest('[data-act]'):null;"
    "if(!el)return;"
    "e.preventDefault();"
    "var c=CONFIRM[el.getAttribute('data-act')];"
    "if(!c)return;"
    "mtarget=el;$('mtitle').textContent=c[0];"
    "$('mtext').textContent=askText(el,c[1]);"
    "$('mbox').style.display='flex';});"
    "$('myes').onclick=function(){var el=mtarget;askClose();if(el)runAction(el);};"
    "$('mno').onclick=askClose;"
    "$('mbox').onclick=function(e){if(e.target===this)askClose();};"
    "document.addEventListener('keydown',"
    "function(e){if(e.key==='Escape')askClose();});"
    // ---- NVS manager (System tab) ----
    "var nvsStore='sys',nvsNs='';"
    "function nvsMsg(m){var e=$('nvsmsg');if(e)e.textContent=m;}"
    "function nvsLoadNs(){nvsMsg('');fetch('/nvs/ns?store='+nvsStore)"
    ".then(function(r){return r.json();}).then(function(d){"
    "var st=$('nvsstats');"
    "if(st)st.textContent=d.ok?('entries '+d.stats.used+' / '+d.stats.total+'   ns '+d.stats.ns):'load failed';"
    "var l=$('nvsns');if(!l)return;l.innerHTML='';"
    "if(!d.ok||!d.list.length){var e=document.createElement('span');"
    "e.className='muted sm';e.textContent='No namespaces';l.appendChild(e);return;}"
    "d.list.forEach(function(n){var row=document.createElement('div');row.className='row';row.style.cursor='pointer';"
    "var a=document.createElement('div');a.className='fname';a.textContent=n.name;"
    "var b=document.createElement('div');b.className='muted sm';b.textContent=n.keys+' keys';"
    "row.appendChild(a);row.appendChild(b);"
    "row.onclick=function(){nvsNs=n.name;nvsLoadKeys();};l.appendChild(row);});"
    "}).catch(function(){nvsMsg('load failed');});}"
    "function nvsLoadKeys(){var nm=$('nvsnsname');if(nm)nm.textContent=nvsNs||'Select a namespace';"
    "var l=$('nvskeys');var add=$('nvsadd');if(!l)return;"
    "if(!nvsNs){l.innerHTML='';if(add)add.style.display='none';return;}"
    "if(add)add.style.display='block';"
    "fetch('/nvs/keys?store='+nvsStore+'&ns='+encodeURIComponent(nvsNs))"
    ".then(function(r){return r.json();}).then(function(d){l.innerHTML='';"
    "if(!d.ok){l.textContent='load failed';return;}"
    "d.list.forEach(function(k){var row=document.createElement('div');row.className='row';"
    "var info=document.createElement('div');info.className='fname';"
    "var t=document.createElement('div');t.textContent=k.key;"
    "var s=document.createElement('div');s.className='muted sm';s.textContent=k.type+'  '+k.value;"
    "info.appendChild(t);info.appendChild(s);row.appendChild(info);"
    "var acts=document.createElement('div');acts.className='acts';"
    "if(k.type!=='blob'){var eb=document.createElement('button');eb.className='btn sm';eb.textContent='Edit';"
    "eb.onclick=function(){var v=prompt('Value for '+k.key,k.value);"
    "if(v===null)return;nvsSet(k.key,k.type,v);};acts.appendChild(eb);}"
    "var db=document.createElement('button');db.className='btn sm del';db.textContent='Del';"
    "db.onclick=function(){if(!confirm('Delete '+k.key+'?'))return;nvsDel(k.key);};acts.appendChild(db);"
    "row.appendChild(acts);l.appendChild(row);});});}"
    "function nvsSet(key,type,val){nvsMsg('Saving...');"
    "fetch('/nvs/set?store='+nvsStore+'&ns='+encodeURIComponent(nvsNs)+'&key='+encodeURIComponent(key)"
    "+'&type='+encodeURIComponent(type)+'&value='+encodeURIComponent(val))"
    ".then(function(r){if(!r.ok)throw 0;return r.json();})"
    ".then(function(){nvsMsg('Saved');nvsLoadKeys();nvsLoadNs();})"
    ".catch(function(){nvsMsg('Save failed');});}"
    "function nvsDel(key){fetch('/nvs/del?store='+nvsStore+'&ns='+encodeURIComponent(nvsNs)"
    "+'&key='+encodeURIComponent(key)).then(function(r){return r.json();})"
    ".then(function(){nvsLoadKeys();nvsLoadNs();}).catch(function(){nvsMsg('Delete failed');});}"
    "function nvsBoot(){var bs=document.querySelectorAll('#nvssel .seg-tab');"
    "for(var i=0;i<bs.length;i++)bs[i].onclick=function(){"
    "for(var j=0;j<bs.length;j++)bs[j].classList.remove('active');this.classList.add('active');"
    "nvsStore=this.getAttribute('data-nvs');nvsNs='';nvsLoadKeys();nvsLoadNs();};"
    "var ab=$('nvsaddbtn');if(ab)ab.onclick=function(){var k=$('nvskey').value.trim();"
    "var t=$('nvstype').value;var v=$('nvsval').value;"
    "if(!k){nvsMsg('Key name required');return;}nvsSet(k,t,v);"
    "$('nvskey').value='';$('nvsval').value='';};"
    "var bk=$('nvsbackup');if(bk)bk.onclick=function(){location.href='/nvs/backup?store='+nvsStore;};"
    "var jx=$('nvsjson');if(jx)jx.onclick=function(){location.href='/nvs/json?store='+nvsStore;};"
    "var im=$('nvsimport');if(im)im.onclick=function(){"
    "if(!confirm('Import nvs_*.json for this store?'))return;"
    "fetch('/nvs/import?store='+nvsStore).then(function(r){"
    "nvsMsg(r.ok?'Imported':'Import failed');nvsLoadNs();});};"
    "var rs=$('nvsrestore');if(rs)rs.onclick=function(){"
    "if(!confirm('Restore nvs_*.bin image?'))return;"
    "fetch('/nvs/restore?store='+nvsStore).then(function(r){"
    "nvsMsg(r.ok?'Restored':'Restore failed');nvsLoadNs();});};"
    "var en=$('nvserasens');if(en)en.onclick=function(){"
    "if(!nvsNs){nvsMsg('Select a namespace');return;}"
    "if(!confirm('Erase namespace '+nvsNs+'?'))return;"
    "fetch('/nvs/erase?store='+nvsStore+'&ns='+encodeURIComponent(nvsNs))"
    ".then(function(){nvsLoadKeys();nvsLoadNs();});};"
    "var ea=$('nvseraseall');if(ea)ea.onclick=function(){"
    "if(!confirm('Erase the whole store?'))return;"
    "fetch('/nvs/erase?store='+nvsStore+'&all=1')"
    ".then(function(){nvsLoadKeys();nvsLoadNs();});};"
    "nvsLoadNs();}"
    "var q=new URLSearchParams(location.search);if(q.get('tab'))show(q.get('tab'));"
    "loadNet();nvsBoot();"
    "</script>");

  html += F("</div></body></html>");
  server.send(200, "text/html", html);
}

static File uploadFile;
static bool uploadRejected = false;
static bool uploadDenied = false;

static void pngPut32(uint8_t *p, uint32_t v)
{
  p[0] = (v >> 24) & 0xFF;
  p[1] = (v >> 16) & 0xFF;
  p[2] = (v >> 8) & 0xFF;
  p[3] = v & 0xFF;
}

static uint32_t pngCrc(const uint8_t *a, size_t an, const uint8_t *b, size_t bn)
{
  uint32_t crc = 0xFFFFFFFFu;
  crc = crc32Update(crc, a, an);
  if(b && bn) crc = crc32Update(crc, b, bn);
  return crc ^ 0xFFFFFFFFu;
}

static uint32_t pngAdler(const uint8_t *d, size_t n)
{
  uint32_t a = 1, b = 0;
  for(size_t i = 0; i < n; i++)
  {
    a = (a + d[i]) % 65521u;
    b = (b + a) % 65521u;
  }
  return (b << 16) | a;
}

static void handleShotPng()
{
  if(!webAuthed()) return;
  const int W = SCR_W, H = SCR_H;
  const size_t rgbLen = (size_t)W * H * 3;
  const size_t rawLen = (size_t)H * (W * 3 + 1);
  const size_t zCap = rawLen + (rawLen / 65535 + 1) * 5 + 8;
  uint8_t *rgb = (uint8_t *)ps_malloc(rgbLen);
  uint8_t *raw = (uint8_t *)ps_malloc(rawLen);
  uint8_t *z = (uint8_t *)ps_malloc(zCap);
  uint16_t *line = (uint16_t *)malloc(W * 2);
  if(!rgb || !raw || !z || !line)
  {
    free(rgb); free(raw); free(z); free(line);
    server.send(500, "text/plain", "oom");
    return;
  }

  for(int y = 0; y < H; y++)
  {
    gSprite.readRect(0, y, W, 1, line);
    uint8_t *o = rgb + (size_t)y * W * 3;
    for(int x = 0; x < W; x++)
    {
      uint16_t c = (uint16_t)((line[x] >> 8) | (line[x] << 8));
      uint8_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
      *o++ = (r * 255 + 15) / 31;
      *o++ = (g * 255 + 31) / 63;
      *o++ = (b * 255 + 15) / 31;
    }
  }

  uint8_t *rp = raw;
  for(int y = 0; y < H; y++)
  {
    *rp++ = 0;
    memcpy(rp, rgb + (size_t)y * W * 3, W * 3);
    rp += W * 3;
  }

  size_t zp = 0;
  z[zp++] = 0x78;
  z[zp++] = 0x01;
  size_t off = 0;
  while(off < rawLen)
  {
    size_t n = rawLen - off;
    if(n > 65535) n = 65535;
    bool last = (off + n >= rawLen);
    z[zp++] = last ? 1 : 0;
    z[zp++] = n & 0xFF;
    z[zp++] = (n >> 8) & 0xFF;
    z[zp++] = (~n) & 0xFF;
    z[zp++] = ((~n) >> 8) & 0xFF;
    memcpy(z + zp, raw + off, n);
    zp += n;
    off += n;
  }
  uint32_t ad = pngAdler(raw, rawLen);
  z[zp++] = (ad >> 24) & 0xFF;
  z[zp++] = (ad >> 16) & 0xFF;
  z[zp++] = (ad >> 8) & 0xFF;
  z[zp++] = ad & 0xFF;

  uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  uint8_t ihdr[25];
  pngPut32(ihdr, 13);
  memcpy(ihdr + 4, "IHDR", 4);
  pngPut32(ihdr + 8, W);
  pngPut32(ihdr + 12, H);
  ihdr[16] = 8; ihdr[17] = 2; ihdr[18] = 0; ihdr[19] = 0; ihdr[20] = 0;
  pngPut32(ihdr + 21, pngCrc(ihdr + 4, 17, nullptr, 0));

  uint8_t idh[8];
  pngPut32(idh, (uint32_t)zp);
  memcpy(idh + 4, "IDAT", 4);
  uint8_t idc[4];
  pngPut32(idc, pngCrc((const uint8_t *)"IDAT", 4, z, zp));
  uint8_t iend[12] = {0,0,0,0,'I','E','N','D',0xAE,0x42,0x60,0x82};
  size_t total = 8 + sizeof(ihdr) + sizeof(idh) + zp + sizeof(idc) + sizeof(iend);

  server.setContentLength(total);
  server.send(200, "image/png", "");
  server.sendContent((const char *)sig, sizeof(sig));
  server.sendContent((const char *)ihdr, sizeof(ihdr));
  server.sendContent((const char *)idh, sizeof(idh));
  for(size_t o = 0; o < zp; o += 4096)
  {
    size_t n = zp - o;
    if(n > 4096) n = 4096;
    server.sendContent((const char *)z + o, n);
  }
  server.sendContent((const char *)idc, sizeof(idc));
  server.sendContent((const char *)iend, sizeof(iend));

  free(rgb); free(raw); free(z); free(line);
}

static void handleShot()
{
  if(!webAuthed()) return;
  const int W = SCR_W, H = SCR_H;
  const size_t payload = (size_t)W * H * 3;
  uint8_t *rgb = (uint8_t *)ps_malloc(payload);
  uint16_t *line = (uint16_t *)malloc(W * 2);
  if(!rgb || !line)
  {
    free(rgb); free(line);
    server.send(500, "text/plain", "oom");
    return;
  }

  for(int y = 0; y < H; y++)
  {
    gSprite.readRect(0, y, W, 1, line);
    uint8_t *o = rgb + (size_t)y * W * 3;
    for(int x = 0; x < W; x++)
    {
      uint16_t c = (uint16_t)((line[x] >> 8) | (line[x] << 8));
      uint8_t r = (c >> 11) & 31;
      uint8_t g = (c >> 5) & 63;
      uint8_t b = c & 31;
      *o++ = (r * 255 + 15) / 31;
      *o++ = (g * 255 + 31) / 63;
      *o++ = (b * 255 + 15) / 31;
    }
  }

  char hdr[48];
  int hl = snprintf(hdr, sizeof(hdr), "P6\n%d %d\n255\n", W, H);
  server.setContentLength(hl + payload);
  server.send(200, "image/x-portable-pixmap", "");
  server.sendContent(hdr, hl);
  for(size_t off = 0; off < payload; off += 4096)
  {
    size_t n = payload - off;
    if(n > 4096) n = 4096;
    server.sendContent((const char *)rgb + off, n);
  }
  free(rgb);
  free(line);
}

static void handleUploadDone()
{
  gUploadLastMs = 0;
  if(uploadDenied)
  {
    uploadDenied = false;
    server.requestAuthentication(BASIC_AUTH, "DBFM");
    return;
  }
  if(uploadRejected)
  {
    uploadRejected = false;
    server.send(409, "text/plain", "device is busy flashing");
    return;
  }
  server.send(200, "text/plain", "OK");
}

static void handleUpload()
{
  HTTPUpload& up = server.upload();
  if(up.status == UPLOAD_FILE_START)
  {
    uploadDenied = !webAuthOk();
    uploadRejected = gFlashBusy;
    gUploadLastMs = millis();
    if(uploadRejected || uploadDenied) uploadFile = File();
    else uploadFile = LittleFS.open("/" + String(up.filename.c_str()), FILE_WRITE);
  }
  else if(up.status == UPLOAD_FILE_WRITE)
  {
    gUploadLastMs = millis();
    if(uploadFile) uploadFile.write(up.buf, up.currentSize);
  }
  else if(up.status == UPLOAD_FILE_END)
  {
    if(uploadFile) uploadFile.close();
    gUiRefresh = true;
  }
}

// Shared answer when a request arrives while an upload/flash owns the device.
static void busyPage()
{
  server.send(409, "text/html",
    "<meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<body style='font-family:sans-serif;background:#0e1116;color:#e6edf3;text-align:center;padding:48px'>"
    "<h2>Device is busy</h2>"
    "<p style='color:#8b949e'>Wait for the upload or flash to finish, then try again.</p>"
    "<a href='/' style='color:#58a6ff'>Back</a></body>");
}

static void handleDelete()
{
  if(!webAuthed()) return;
  if(gFlashBusy || uploadBusy()) { busyPage(); return; }

  if(server.hasArg("name"))
  {
    String name = server.arg("name");
    if(!name.startsWith("/")) name = "/" + name;
    LittleFS.remove(name);
  }
  server.sendHeader("Location", "/");
  server.send(302, "text/plain", "");
}

static void handleBoot()
{
  if(!webAuthed()) return;
  if(gFlashBusy || uploadBusy()) { busyPage(); return; }

  int slot = server.hasArg("slot") ? server.arg("slot").toInt() : 0;
  server.send(200, "text/html",
    "<meta charset='utf-8'><body style='font-family:sans-serif;background:#0e1116;color:#e6edf3;"
    "text-align:center;padding:48px'><h2>Booting...</h2></body>");
  delay(600);
  bootToApp(static_cast<esp_partition_subtype_t>(
    slot == 1 ? ESP_PARTITION_SUBTYPE_APP_OTA_1 : ESP_PARTITION_SUBTYPE_APP_OTA_0));
}

// Runs the flash off the web task so / keeps answering while it progresses.
struct FlashJob
{
  String name;
  int slot;
};

static void flashTask(void *arg)
{
  FlashJob *job = (FlashJob *)arg;
  String name = job->name;
  int slot = job->slot;
  delete job;

  gWebNet = false;
  flashSetProgress(0, "Starting...");
  gUiQuiet = true;
  bool ok = flashFirmware(name, slot);
  gUiQuiet = false;

  int pct;
  char msg[sizeof(gFlashMsg)];
  flashGetProgress(&pct, msg, sizeof(msg));

  if(ok && !setBootSlot(slot))
  {
    flashSetProgress(102, "Could not select boot slot");
    ok = false;
  }
  else if(ok) flashSetProgress(101, "Booting...");
  else if(pct != 102) flashSetProgress(102, "Flash failed");

  if(ok)
  {
    // Keep the UI task frozen on the final OTA frame until the reboot.
    otaUiSet(100, "Booting...", nullptr);
    delay(2500);   // let the browser read "Booting..." before the socket drops
    ESP.restart();
  }

  delay(2500);     // show the failed frame on the device before the menu returns
  gUiRefresh = true;
  gWebFlash = false;
  gFlashBusy = false;
  vTaskDelete(NULL);
}

static void handleFlash()
{
  if(!webAuthed()) return;
  if(!server.hasArg("name") || !server.hasArg("slot"))
  {
    server.send(400, "application/json", "{\"ok\":false,\"err\":\"missing name/slot\"}");
    return;
  }
  if(gFlashBusy || uploadBusy())
  {
    server.send(409, "application/json", "{\"ok\":false,\"err\":\"busy\"}");
    return;
  }

  FlashJob *job = new FlashJob;
  if(!job)
  {
    server.send(500, "application/json", "{\"ok\":false,\"err\":\"oom\"}");
    return;
  }
  job->name = server.arg("name");
  job->slot = server.arg("slot").toInt();

  gFlashBusy = true;
  gWebFlash = true;
  gWebNet = false;
  flashSetProgress(0, "Starting...");
  otaUiSet(0, "Starting...", nullptr);

  if(xTaskCreate(flashTask, "flashui", 8192, job, 1, nullptr) != pdPASS)
  {
    delete job;
    gFlashBusy = false;
    gWebFlash = false;
    server.send(500, "application/json", "{\"ok\":false,\"err\":\"task\"}");
    return;
  }

  server.send(200, "application/json", "{\"ok\":true}");
}

static String netListJson()
{
  String urls[MAX_URLS];
  int n = loadUrlList(urls, MAX_URLS);
  String json = "[";
  for(int i = 0; i < n; i++)
  {
    if(i) json += ",";
    json += "\"" + jsonEsc(urls[i]) + "\"";
  }
  json += "]";
  return json;
}

static void handleNetList()
{
  if(!webAuthed()) return;
  server.send(200, "application/json", netListJson());
}

// Add one URL to /update_url.txt. Duplicates are ignored; a full list replaces
// its last entry, matching the keypad editor on the device.
static void handleNetAdd()
{
  if(!webAuthed()) return;
  String url = server.arg("url");
  url.trim();
  if(!url.startsWith("http://") && !url.startsWith("https://"))
  {
    server.send(400, "application/json", "{\"ok\":false,\"err\":\"url\"}");
    return;
  }

  String urls[MAX_URLS];
  int n = loadUrlList(urls, MAX_URLS);
  bool dup = false;
  for(int i = 0; i < n; i++)
    if(urls[i] == url) { dup = true; break; }

  if(!dup)
  {
    if(n < MAX_URLS) urls[n++] = url;
    else urls[MAX_URLS - 1] = url;
    saveUrlList(urls, n);
  }
  server.send(200, "application/json", netListJson());
}

static void handleNetDel()
{
  if(!webAuthed()) return;
  int idx = server.arg("i").toInt();
  String urls[MAX_URLS];
  int n = loadUrlList(urls, MAX_URLS);
  if(idx >= 0 && idx < n)
  {
    for(int i = idx; i < n - 1; i++) urls[i] = urls[i + 1];
    n--;
    saveUrlList(urls, n);
  }
  server.send(200, "application/json", netListJson());
}

struct NetFlashJob
{
  String url;
  int slot;
};

static void netFlashTask(void *arg)
{
  NetFlashJob *job = (NetFlashJob *)arg;
  String url = job->url;
  int slot = job->slot;
  delete job;

  gWebNet = true;
  flashSetProgress(0, "Downloading...");
  gUiQuiet = true;
  String fname = urlToFileName(url);
  bool ok = downloadToFile(url, fname);
  if(ok) ok = flashFirmware(fname, slot);
  gUiQuiet = false;

  int pct;
  char msg[sizeof(gFlashMsg)];
  flashGetProgress(&pct, msg, sizeof(msg));
  if(ok && !setBootSlot(slot))
  {
    flashSetProgress(102, "Could not select boot slot");
    ok = false;
  }
  else if(ok) flashSetProgress(101, "Booting...");
  else if(!ok && pct < 100) flashSetProgress(102, "Download failed");
  else if(!ok) flashSetProgress(102, "Flash failed");

  if(ok)
  {
    otaUiSet(100, "Booting...", nullptr);
    delay(2500);
    ESP.restart();
  }

  delay(2500);     // show the failed frame on the device before the menu returns
  gUiRefresh = true;
  gWebFlash = false;
  gFlashBusy = false;
  vTaskDelete(NULL);
}

static void handleNetFlash()
{
  if(!webAuthed()) return;
  if(!server.hasArg("url") || !server.hasArg("slot"))
  {
    server.send(400, "application/json", "{\"ok\":false,\"err\":\"missing url/slot\"}");
    return;
  }
  String url = server.arg("url");
  if(!url.startsWith("http://") && !url.startsWith("https://"))
  {
    server.send(400, "application/json", "{\"ok\":false,\"err\":\"bad url\"}");
    return;
  }
  if(gFlashBusy || uploadBusy())
  {
    server.send(409, "application/json", "{\"ok\":false,\"err\":\"busy\"}");
    return;
  }

  NetFlashJob *job = new NetFlashJob;
  if(!job)
  {
    server.send(500, "application/json", "{\"ok\":false,\"err\":\"oom\"}");
    return;
  }
  job->url = url;
  job->slot = server.arg("slot").toInt();

  gFlashBusy = true;
  gWebFlash = true;
  gWebNet = true;
  flashSetProgress(0, "Starting...");
  otaUiSet(0, "Downloading...", nullptr);
  if(xTaskCreate(netFlashTask, "netflash", 8192, job, 1, nullptr) != pdPASS)
  {
    delete job;
    gFlashBusy = false;
    gWebFlash = false;
    server.send(500, "application/json", "{\"ok\":false,\"err\":\"task\"}");
    return;
  }
  server.send(200, "application/json", "{\"ok\":true}");
}

static void setWebEnabled(bool on)
{
  if(on == gWebEnabled) return;
  gWebEnabled = on;
  saveWebEnabled(gWebEnabled);
  gUiRefresh = true;
}

static void drawWifiAbout()
{
  gSprite.fillScreen(COL_BG);
  uiDotGrid();
  drawHeader("NETWORK ABOUT");
  uiPanel(8, 34, 304, 110, COL_ACC);

  gSprite.setTextDatum(TL_DATUM);
  gSprite.setTextColor(COL_MUTED, COL_PANEL);

  bool sta = (WiFi.status() == WL_CONNECTED);
  bool ap  = apModeActive;
  int y = 42;

  if(sta)
  {
    gSprite.drawString("SSID: " + WiFi.SSID(), 18, y, FONT_SMALL); y += 17;
  }
  else if(ap)
  {
    gSprite.drawString("AP:   ats-recovery", 18, y, FONT_SMALL); y += 17;
  }

  if(ap)
  {
    gSprite.drawString("PASS: 12345678", 18, y, FONT_SMALL); y += 17;
  }

  const char *mode = sta ? (ap ? "AP+STA" : "Station") : (ap ? "AP" : "Offline");
  gSprite.drawString("Mode: " + String(mode), 18, y, FONT_SMALL); y += 17;

  String ip = currentIp();
  gSprite.drawString(ip == "-" ? String("IP:   -") : String("IP:   http://" + ip),
                 18, y, FONT_SMALL);
  y += 17;

  uiHintBar("", "HOLD=BACK");
  gSprite.pushSprite(0, 0);
}

static void runWifiAbout()
{
  gUiRefresh = false;
  drawWifiAbout();

  while(true)
  {
    if(gUiRefresh) { gUiRefresh = false; drawWifiAbout(); }

    BtnEvent ev = readButtonEvent();
    if(ev == BTN_HOLD) return;
    delay(10);
  }
}

static void handleDownload()
{
  if(!webAuthed()) return;
  if(!server.hasArg("name"))
  {
    server.send(400, "text/plain", "missing name");
    return;
  }

  String name = server.arg("name");
  if(!name.startsWith("/")) name = "/" + name;
  if(!LittleFS.exists(name))
  {
    server.send(404, "text/plain", "not found");
    return;
  }

  File f = LittleFS.open(name, "r");
  if(!f)
  {
    server.send(500, "text/plain", "open failed");
    return;
  }

  String fn = name.substring(1);
  server.sendHeader("Content-Disposition", "attachment; filename=\"" + fn + "\"");
  server.streamFile(f, "application/octet-stream");
  f.close();
}

// Web UI account: stores the ID/PW and enables or disables Basic Auth.
static void handleWebAuth()
{
  if(!webAuthed()) return;

  bool on = server.hasArg("on") && server.arg("on") == "1";
  if(on)
  {
    if(server.hasArg("user") && server.arg("user").length())
      gWebUser = server.arg("user");
    if(server.hasArg("pass") && server.arg("pass").length())
      gWebPass = server.arg("pass");
  }
  gWebAuthOn = on && gWebPass.length() > 0;
  saveWebAuth();

  server.sendHeader("Location", "/");
  server.send(302, "text/plain", "");
}

static void handleCallsign()
{
  if(!webAuthed()) return;
  if(gFlashBusy || uploadBusy()) { busyPage(); return; }

  String text = server.hasArg("text") ? server.arg("text") : "";
  bool greet = !server.hasArg("greet") || server.arg("greet") == "1";
  text.trim();

  if(text.length() > CALLSIGN_MAX || !asciiPrintable(text))
  {
    server.send(400, "text/html",
      "<meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>"
      "<body style='font-family:sans-serif;background:#0e1116;color:#e6edf3;text-align:center;padding:48px'>"
      "<h2>Invalid callsign</h2>"
      "<p style='color:#8b949e'>Use printable ASCII only (A-Z, 0-9, symbols), up to 16 characters.</p>"
      "<a href='/' style='color:#58a6ff'>Back</a></body>");
    return;
  }

  gCallsign = text;
  gGreeting = greet;
  saveCallsign(text);
  saveGreeting(greet);
  gUiRefresh = true;

  server.sendHeader("Location", "/");
  server.send(302, "text/plain", "");
}

static String jsonEsc(const String &s)
{
  String o;
  o.reserve(s.length() + 8);
  for(size_t i = 0; i < s.length(); i++)
  {
    char c = s.charAt(i);
    if(c == '"' || c == '\\') { o += '\\'; o += c; }
    else if((uint8_t)c < 0x20)
    {
      char b[8];
      snprintf(b, sizeof(b), "\\u%04x", (unsigned)(uint8_t)c);
      o += b;
    }
    else o += c;
  }
  return o;
}

// Enables the STA interface for a scan/connect while keeping the access point
// alive, so the browser session (and the LCD) do not lose the device.
static void ensureApStaMode()
{
  WiFi.mode(apModeActive ? WIFI_AP_STA : WIFI_STA);
}

static void handleScan()
{
  if(!webAuthed()) return;
  ensureApStaMode();

  int n = WiFi.scanNetworks();
  String json = "[";
  int added = 0;
  for(int i = 0; i < n; i++)
  {
    String s = WiFi.SSID(i);
    if(!s.length()) continue;
    if(added++) json += ",";
    json += "{\"ssid\":\"" + jsonEsc(s) + "\",\"rssi\":" + String(WiFi.RSSI(i)) +
            ",\"secure\":" +
            String(WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "false" : "true") + "}";
  }
  json += "]";
  WiFi.scanDelete();

  server.send(200, "application/json", json);
}

static void handleConnect()
{
  if(!webAuthed()) return;
  if(!server.hasArg("ssid") || !server.arg("ssid").length())
  {
    server.send(400, "application/json", "{\"ok\":false}");
    return;
  }

  String ssid = server.arg("ssid");
  String pass = server.hasArg("pass") ? server.arg("pass") : "";

  saveWifiCredentials(ssid, pass);

  // answer first: WiFi.begin() may drop the link we are answering on
  server.send(200, "application/json",
              "{\"ok\":true,\"ssid\":\"" + jsonEsc(ssid) + "\"}");

  ensureApStaMode();
  applyTxPower();
  WiFi.setSleep(false);
  WiFi.begin(ssid.c_str(), pass.c_str());
  gUiRefresh = true;
}

static void handleStatus()
{
  if(!webAuthed()) return;
  bool sta = (WiFi.status() == WL_CONNECTED);
  String j = "{\"connected\":";
  j += sta ? "true" : "false";
  j += ",\"ssid\":\"" + jsonEsc(sta ? WiFi.SSID() : String()) + "\"";
  j += ",\"ip\":\"" + (sta ? WiFi.localIP().toString() : String()) + "\"";
  j += ",\"ap\":";
  j += apModeActive ? "true" : "false";
  j += ",\"apip\":\"" + (apModeActive ? WiFi.softAPIP().toString() : String()) + "\"";
  j += ",\"web\":";
  j += gWebEnabled ? "true" : "false";
  j += "}";
  server.send(200, "application/json", j);
}

static void handleFlashStatus()
{
  if(!webAuthed()) return;
  int pct = -1;
  char msg[sizeof(gFlashMsg)] = {0};
  flashGetProgress(&pct, msg, sizeof(msg));

  String j = "{\"busy\":";
  j += gFlashBusy ? "true" : "false";
  j += ",\"pct\":" + String(pct);
  j += ",\"msg\":\"" + jsonEsc(String(msg)) + "\"";
  j += "}";
  server.send(200, "application/json", j);
}

static void webServerTask(void *)
{
  bool applied = false;

  for(;;)
  {
    if(gWebEnabled != applied)
    {
      if(!gWebEnabled)
      {
        vTaskDelay(pdMS_TO_TICKS(400));
        if(!gWebEnabled)
        {
          if(serverRunning) { server.stop(); serverRunning = false; }
          if(apModeActive)
          {
            WiFi.softAPdisconnect(true);
            apModeActive = false;
          }
        }
      }
      else
      {
        if(WiFi.status() != WL_CONNECTED && !apModeActive) wifiStartAp();
        if(!serverRunning) { server.begin(); serverRunning = true; }
      }
      applied = gWebEnabled;
      gUiRefresh = true;
      continue;
    }

    if(gWebEnabled && serverRunning) server.handleClient();
    vTaskDelay(1);
  }
}

static void startWebBackground()
{
  server.on("/", HTTP_GET, handleRoot);
  server.on("/shot.ppm", HTTP_GET, handleShot);
  server.on("/shot.png", HTTP_GET, handleShotPng);
  server.on("/upload", HTTP_POST, handleUploadDone, handleUpload);
  server.on("/delete", HTTP_GET, handleDelete);
  server.on("/download", HTTP_GET, handleDownload);
  server.on("/boot", HTTP_GET, handleBoot);
  server.on("/flash", HTTP_GET, handleFlash);
  server.on("/netlist", HTTP_GET, handleNetList);
  server.on("/netlist/add", HTTP_GET, handleNetAdd);
  server.on("/netlist/del", HTTP_GET, handleNetDel);
  server.on("/netflash", HTTP_GET, handleNetFlash);
  server.on("/flashstatus", HTTP_GET, handleFlashStatus);
  server.on("/webauth", HTTP_GET, handleWebAuth);
  server.on("/callsign", HTTP_GET, handleCallsign);
  server.on("/scan", HTTP_GET, handleScan);
  server.on("/connect", HTTP_GET, handleConnect);
  server.on("/status", HTTP_GET, handleStatus);
  nvsWebBegin();

  if(xTaskCreate(webServerTask, "webui", 6144, nullptr, 1, &webTaskHandle) != pdPASS)
    Serial.println("step: web task create failed");
}

