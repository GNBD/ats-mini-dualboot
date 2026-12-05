// SPDX-FileCopyrightText: 2025-2026 JIN (GNBD)
// SPDX-License-Identifier: MIT
// Part of ats-mini-recovery-theme. Included by the main .ino in this order.

#include <mbedtls/sha256.h>

// ---------------------------------------------------------------------------
// Firmware flashing (app OTA)
// ---------------------------------------------------------------------------

static int listFirmwareFiles(String *names, int maxCount)
{
  int count = 0;
  File root = LittleFS.open("/", "r");
  if(!root || !root.isDirectory()) return 0;

  File file = root.openNextFile();
  while(file && count < maxCount)
  {
    String name = file.name();
    if(name.endsWith(".bin"))
      names[count++] = name;
    file = root.openNextFile();
  }
  root.close();
  return count;
}

static void drawFilePage(String *files, int count, int selected, const char *targetLabel)
{
  gSprite.fillScreen(COL_BG);
  uiDotGrid();
  drawHeader("FIRMWARE UPDATE");

  gSprite.setTextColor(COL_MUTED, COL_BG);
  String target = String("Target: ") + targetLabel + "  Select .bin:";
  gSprite.drawString(target, 8, 28, FONT_SMALL);

  const int total = count;
  int page = selected / FILE_PAGE_SIZE;
  int start = page * FILE_PAGE_SIZE;
  int end = start + FILE_PAGE_SIZE;
  if(end > total) end = total;

  for(int i = start; i < end; i++)
    uiRow(8, 48 + (i - start) * 25, 304, 23, files[i].c_str(),
          i == selected, COL_GOLD);

  int pages = (total + FILE_PAGE_SIZE - 1) / FILE_PAGE_SIZE;
  if(pages < 1) pages = 1;
  char pageBuf[16];
  snprintf(pageBuf, sizeof(pageBuf), "Page %d/%d", page + 1, pages);
  uiHintBar(pageBuf, "CLICK=FLASH  HOLD=BACK");
  gSprite.pushSprite(0, 0);
}

// One row of drawChoiceList. scrollX > 0 shifts the text left inside the row
// box, so a focused row too wide for the box (long URLs) can be read to the end.
static void drawChoiceRow(const char *item, int row, bool focused, int scrollX)
{
  int y = 48 + row * 25;
  if(focused)
  {
    gSprite.fillRoundRect(8, y, 304, 23, 6, COL_HL);
    gSprite.drawRoundRect(8, y, 304, 23, 6, COL_ACC);
    gSprite.fillRoundRect(10, y + 4, 4, 15, 2, COL_ACC);
    gSprite.setTextColor(COL_ACC, COL_HL);
  }
  else
  {
    gSprite.fillRoundRect(8, y, 304, 23, 6, COL_PANEL);
    gSprite.drawRoundRect(8, y, 304, 23, 6, COL_LINE);
    gSprite.setTextColor(COL_TEXT, COL_PANEL);
  }

  gSprite.setTextDatum(TL_DATUM);
  gSprite.setClipRect(18, y, 294, 23);
  gSprite.drawString(item, 24 - scrollX, y + 3, FONT_SMALL);
  gSprite.clearClipRect();
}

static void drawChoiceList(const char *title, const char *hint,
                           const char **items, int itemCount, int selected)
{
  gSprite.fillScreen(COL_BG);
  uiDotGrid();
  drawHeader(title);

  gSprite.setTextColor(COL_MUTED, COL_BG);
  gSprite.drawString(hint, 8, 28, FONT_SMALL);

  int page = selected / FILE_PAGE_SIZE;
  int start = page * FILE_PAGE_SIZE;
  int end = start + FILE_PAGE_SIZE;
  if(end > itemCount) end = itemCount;

  for(int i = start; i < end; i++)
    drawChoiceRow(items[i], i - start, i == selected, 0);

  char pageBuf[24] = "";
  if(itemCount > FILE_PAGE_SIZE)
  {
    int pages = (itemCount + FILE_PAGE_SIZE - 1) / FILE_PAGE_SIZE;
    snprintf(pageBuf, sizeof(pageBuf), "Page %d/%d", page + 1, pages);
  }
  uiHintBar(pageBuf, "CLICK=OPEN  HOLD=BACK");
  gSprite.pushSprite(0, 0);
}

// Generic choice list: rotate to move, hold to pick, click to back out
// (returns -1).
static int runChoice(const char *title, const char *hint,
                     const char **items, int itemCount)
{
  int total = itemCount;
  if(total > 15) total = 15;

  int selected = 0;
  drawChoiceList(title, hint, items, total, selected);

  // Marquee: a focused row wider than the box scrolls until it has passed
  // completely, then starts over from the head of the item. Four frames per
  // second; the step is sized so one loop takes about 10 s.
  int32_t scroll = 0;
  int32_t step = 1;
  uint32_t scrollAt = millis();

  while(true)
  {
    int8_t d = readEncoder();
    if(d)
    {
      selected = (selected + d) % total;
      if(selected < 0) selected += total;
      scroll = 0;
      scrollAt = millis();
      drawChoiceList(title, hint, items, total, selected);
    }

    int32_t width = gSprite.textWidth(items[selected], FONT_SMALL);
    if(width > 300 && millis() - scrollAt >= 250)
    {
      scrollAt = millis();
      if(scroll == 0)
      {
        step = (width + 45) / 40;        // one loop = ~40 ticks = 10 s
        if(step < 1) step = 1;
      }
      scroll += step;
      if(scroll > width + 5) scroll = 0; // fully left of the window: loop
      drawChoiceRow(items[selected], selected % FILE_PAGE_SIZE, true, scroll);
      gSprite.pushSprite(0, 0);           // row redraw is not pushed elsewhere
    }

    BtnEvent ev = readButtonEvent();
    if(ev == BTN_CLICK) return selected;
    if(ev == BTN_HOLD) return -1;
    delay(10);
  }
}

static uint32_t findFirstAppOffset(File &file, size_t fileSize)
{
  if(fileSize < (0x8000 + 32)) return 0;

  file.seek(0x8000);
  for(int i = 0; i < 95; i++)
  {
    uint8_t e[32];
    if(file.read(e, 32) != 32) break;
    if(e[0] != 0xAA || e[1] != 0x50) break;

    uint8_t type = e[2];
    uint8_t sub  = e[3];
    uint32_t addr = e[4] | (e[5] << 8) | (e[6] << 16) | ((uint32_t)e[7] << 24);

    if(type == 0x00 && sub >= 0x10 && sub <= 0x1F) return addr;
  }
  return 0;
}

static size_t computeAppImageSize(File &file, uint32_t appOffset, size_t fileSize)
{
  if((appOffset + 24) > fileSize) return 0;

  file.seek(appOffset);
  uint8_t hdr[24];
  if(file.read(hdr, 24) != 24 || hdr[0] != 0xE9) return 0;

  uint8_t segCount = hdr[1];
  uint32_t pos = 24;

  for(uint8_t i = 0; i < segCount; i++)
  {
    uint8_t sh[8];
    if(file.read(sh, 8) != 8) return 0;
    uint32_t dlen = sh[4] | (sh[5] << 8) | (sh[6] << 16) | ((uint32_t)sh[7] << 24);
    pos += 8 + dlen;
    if((appOffset + pos) > fileSize) return 0;
    file.seek(appOffset + pos);
  }

  pos += 1;
  if(pos % 16) pos += 16 - (pos % 16);
  if(hdr[23] == 1) pos += 32;

  return pos;
}

// ---------------------------------------------------------------------------
// Web flash progress
// Written by the one-shot flash task, read by the web task while it serves
// /flashstatus.  gFlashPct: -1 idle, 0..100 running, 101 ok, 102 failed.
// ---------------------------------------------------------------------------

static volatile bool gWebFlash = false;
static volatile bool gWebNet = false;
static volatile uint32_t gUploadLastMs = 0;   // 0 = no upload in flight
static volatile int  gFlashPct = -1;
static char          gFlashMsg[48];
static portMUX_TYPE  gFlashMux = portMUX_INITIALIZER_UNLOCKED;

static const uint32_t UPLOAD_BUSY_MS = 15000;

static void flashSetProgress(int pct, const char *msg)
{
  taskENTER_CRITICAL(&gFlashMux);
  strlcpy(gFlashMsg, msg, sizeof(gFlashMsg));
  gFlashPct = pct;
  taskEXIT_CRITICAL(&gFlashMux);
}

static void flashGetProgress(int *pct, char *msg, size_t len)
{
  taskENTER_CRITICAL(&gFlashMux);
  *pct = gFlashPct;
  strlcpy(msg, gFlashMsg, len);
  taskEXIT_CRITICAL(&gFlashMux);
}

// An upload owns the device while bytes are arriving.  It expires on its own
// so a client that drops mid-upload can never leave the device stuck busy.
static bool uploadBusy()
{
  uint32_t last = gUploadLastMs;
  return last != 0 && (millis() - last) < UPLOAD_BUSY_MS;
}

static void uiWarn(const char *msg)
{
  if(gWebFlash) flashSetProgress(102, msg);
  if(gUiQuiet) return;

  int w = gSprite.textWidth(msg, FONT_SMALL) + 44;
  if(w < 250) w = 250;
  int x0 = (SCR_W - w) / 2, y0 = 60;
  uiPanel(x0, y0, w, 46, COL_WARN);

  gSprite.setTextDatum(TC_DATUM);
  gSprite.setTextColor(COL_WARN, COL_PANEL);
  gSprite.drawString(msg, 160, y0 + 20, FONT_SMALL);
  gSprite.setTextDatum(TL_DATUM);
   gSprite.pushSprite(0, 0);
  delay(2000);
  gSprite.pushSprite(0, 0);
}

static void uiNote(const char *msg)
{
  if(gUiQuiet) return;
  gSprite.setTextDatum(TL_DATUM);
  gSprite.setTextColor(COL_MUTED, COL_BG);
  gSprite.drawString(msg, 8, 28, FONT_SMALL);
  gSprite.pushSprite(0, 0);
}

// The OTA screen is painted by the main UI task only.  A background flash task
// stores the last progress here and the UI task renders it from batteryTick()
// (polled by every menu loop).  Two tasks never touch gSprite at once.
static volatile bool gOtaUiPending = false;
static int           gOtaUiPct = 0;
static char          gOtaUiStatus[48] = "";
static char          gOtaUiDetail[80] = "";
static portMUX_TYPE  gOtaUiMux = portMUX_INITIALIZER_UNLOCKED;

static void otaUiSet(int percent, const char *status, const char *detail)
{
  taskENTER_CRITICAL(&gOtaUiMux);
  gOtaUiPct = percent;
  strlcpy(gOtaUiStatus, status ? status : "", sizeof(gOtaUiStatus));
  strlcpy(gOtaUiDetail, detail ? detail : "", sizeof(gOtaUiDetail));
  gOtaUiPending = true;
  taskEXIT_CRITICAL(&gOtaUiMux);
}

// Called from the UI task. Returns true when it painted an OTA frame.
static bool otaUiTick()
{
  if(!gWebFlash) return false;

  static uint32_t lastPaint = 0;
  bool pending = gOtaUiPending;
  // Anything else that redraws (menu, splash) is overwritten here, so the
  // device keeps showing the OTA screen for the whole flash.
  if(!pending && millis() - lastPaint < 250) return false;

  int pct;
  char status[sizeof(gOtaUiStatus)];
  char detail[sizeof(gOtaUiDetail)];
  taskENTER_CRITICAL(&gOtaUiMux);
  gOtaUiPending = false;
  pct = gOtaUiPct;
  strlcpy(status, gOtaUiStatus, sizeof(status));
  strlcpy(detail, gOtaUiDetail, sizeof(detail));
  taskEXIT_CRITICAL(&gOtaUiMux);

  drawOtaProgress(pct, status, detail);
  lastPaint = millis();
  return true;
}

// Maps the OTA phase onto the web /flashstatus percentage. A network flash
// spends 0-50 on the download, 50-60 on verification and 60-100 on the write;
// an uploaded file uses the full 0-100.
static void webProgress(int percent, const char *status)
{
  if(!gWebFlash) return;
  int pct = percent;
  if(gWebNet)
  {
    if(gOta.step == 0) pct = percent / 2;
    else if(gOta.step == 1) pct = 50 + percent / 10;
    else pct = 60 + (percent * 40) / 100;
  }
  if(pct < 0) pct = 0;
  if(pct > 100) pct = 100;
  flashSetProgress(pct, status);
}

static void uiProgress(int percent, const char *status, const char *detail = nullptr)
{
  if(gWebFlash)
  {
    // A background task must not draw: publish the frame for the UI task.
    webProgress(percent, status);
    otaUiSet(percent, status, detail);
    return;
  }
  drawOtaProgress(percent, status, detail);
}

static void otaSetTarget(int slot)
{
  gOta.target = slot ? "App1 / 0x390000" : "App0 / 0x10000";
}

// Validates an app image in LittleFS without touching the target partition.
// Checks the ESP image header, the segment chain, the app descriptor and the
// SHA-256 appended to the image. imageLen is the exact image length to write.
static bool validateAppFile(File &file, uint32_t offset, size_t avail,
                            const char *detail, String &err, size_t &imageLen)
{
  imageLen = 0;
  err = "";
  if(avail < 24) { err = "Image too small"; return false; }

  uint8_t hdr[24];
  file.seek(offset);
  if(file.read(hdr, sizeof(hdr)) != sizeof(hdr))
  {
    err = "Read failed";
    return false;
  }
  if(hdr[0] != 0xE9) { err = "Not an app image"; return false; }
  uint8_t segCount = hdr[1];
  if(segCount < 1 || segCount > 16) { err = "Bad segment count"; return false; }

  uint16_t chip = (uint16_t)hdr[12] | ((uint16_t)hdr[13] << 8);
  if(chip != 0x0009) { err = "Wrong chip (not ESP32-S3)"; return false; }
  if(hdr[23] != 1) { err = "No image SHA"; return false; }

  uint32_t pos = 24;
  for(uint8_t i = 0; i < segCount; i++)
  {
    file.seek(offset + pos);
    uint8_t sh[8];
    if(file.read(sh, sizeof(sh)) != sizeof(sh))
    {
      err = "Truncated header";
      return false;
    }
    uint32_t dlen = (uint32_t)sh[4] | ((uint32_t)sh[5] << 8) |
                    ((uint32_t)sh[6] << 16) | ((uint32_t)sh[7] << 24);
    if(dlen == 0 || (uint64_t)pos + 8 + dlen > avail)
    {
      err = "Bad segment";
      return false;
    }
    pos += 8 + dlen;
  }

  uint32_t len = pos + 1;
  len = (len + 15u) & ~15u;
  len += 32;
  if((uint64_t)len > avail) { err = "Truncated image"; return false; }

  uint32_t magic = 0;
  file.seek(offset + 0x20);
  if(file.read((uint8_t *)&magic, 4) != 4)
  {
    err = "Read failed";
    return false;
  }
  if(magic != 0xABCD5432u) { err = "Bad app descriptor"; return false; }

  const size_t body = len - 32;
  mbedtls_sha256_context ctx;
  mbedtls_sha256_init(&ctx);
  if(mbedtls_sha256_starts(&ctx, 0) != 0)
  {
    mbedtls_sha256_free(&ctx);
    err = "SHA init failed";
    return false;
  }

  uint8_t buf[1024];
  size_t done = 0;
  int lastPct = -1;
  file.seek(offset);
  while(done < body)
  {
    size_t n = body - done;
    if(n > sizeof(buf)) n = sizeof(buf);
    size_t r = file.read(buf, n);
    if(r == 0)
    {
      mbedtls_sha256_free(&ctx);
      err = "Read failed";
      return false;
    }
    mbedtls_sha256_update(&ctx, buf, r);
    done += r;
    gOta.got = (uint32_t)done;
    int pct = (int)((uint64_t)done * 100 / body);
    if(pct != lastPct)
    {
      uiProgress(pct, "Verifying...", detail);
      lastPct = pct;
    }
  }

  uint8_t digest[32], stored[32];
  mbedtls_sha256_finish(&ctx, digest);
  mbedtls_sha256_free(&ctx);

  file.seek(offset + body);
  if(file.read(stored, sizeof(stored)) != sizeof(stored))
  {
    err = "Read digest failed";
    return false;
  }
  if(memcmp(digest, stored, sizeof(digest)) != 0)
  {
    err = "SHA-256 mismatch";
    return false;
  }

  imageLen = len;
  return true;
}

static bool flashFirmware(const String &filename, int targetSlot)
{
  File file = LittleFS.open("/" + filename, "r");
  if(!file || file.size() == 0)
  {
    uiWarn("Failed to open file");
    return false;
  }

  esp_partition_subtype_t targetSubtype = (targetSlot == 0)
    ? static_cast<esp_partition_subtype_t>(ESP_PARTITION_SUBTYPE_APP_OTA_0)
    : static_cast<esp_partition_subtype_t>(ESP_PARTITION_SUBTYPE_APP_OTA_1);

  const esp_partition_t *target = esp_partition_find_first(
    ESP_PARTITION_TYPE_APP, targetSubtype, NULL);

  if(!target)
  {
    uiWarn("Target partition missing");
    file.close();
    return false;
  }

  if(target == esp_ota_get_running_partition())
  {
    uiWarn("Cannot update running slot");
    file.close();
    return false;
  }

  size_t fileSize = file.size();
  uint32_t appOffset = 0;
  size_t appSize = fileSize;
  bool merged = false;

  if(fileSize > 0x8002)
  {
    uint8_t magic[2];
    file.seek(0);
    file.read(magic, 2);
    bool imageAtZero = (magic[0] == 0xE9);
    file.seek(0x8000);
    file.read(magic, 2);
    bool tableAt8000 = (magic[0] == 0xAA && magic[1] == 0x50);

    if(imageAtZero && tableAt8000)
    {
      uint32_t off = findFirstAppOffset(file, fileSize);
      size_t sz = off ? computeAppImageSize(file, off, fileSize) : 0;

      if(off && sz && sz <= fileSize)
      {
        appOffset = off;
        appSize = sz;
        merged = true;
      }
    }
  }

  if(merged) uiNote("Merged image -> app only");

  char detail[72];
  snprintf(detail, sizeof(detail), "%s -> App%d", filename.c_str(), targetSlot);

  otaSetTarget(targetSlot);
  gOta.step = 1;
  gOta.failStep = -1;
  gOta.got = 0;
  gOta.total = (uint32_t)appSize;
  gOta.bps = 0;
  uiProgress(0, "Verifying...", detail);

  String err;
  size_t imageLen = 0;
  if(gEngForceFlash || gEngBypassAll)
  {
    Serial.println("flash: force, image validation skipped");
  }
  else if(!validateAppFile(file, appOffset, appSize, detail, err, imageLen))
  {
    gOta.step = 1;
    gOta.failStep = 1;
    gOta.got = 0;
    uiProgress(100, "VERIFY FAILED", err.c_str());
    delay(1500);
    uiWarn(err.length() ? err.c_str() : "Invalid firmware");
    file.close();
    return false;                           // target partition untouched
  }
  else
  {
    appSize = imageLen;
  }

  gOta.step = 2;
  gOta.failStep = -1;
  gOta.got = 0;
  gOta.total = (uint32_t)appSize;
  gOta.bps = 0;

  esp_ota_handle_t handle = 0;
  if(esp_ota_begin(target, appSize, &handle) != ESP_OK)
  {
    gOta.failStep = 2;
    uiProgress(0, "FLASH FAILED", "begin failed");
    uiWarn("Update begin failed");
    file.close();
    return false;
  }

  file.seek(appOffset);
  uint8_t buf[1024];
  size_t written = 0;
  int lastPercent = -1;
  uint32_t writeStart = millis();

  while(written < appSize)
  {
    size_t toRead = file.read(buf, sizeof(buf));
    if(toRead == 0) break;
    if((written + toRead) > appSize) toRead = appSize - written;

    if(esp_ota_write(handle, buf, toRead) != ESP_OK)
    {
      gOta.failStep = 2;
      gOta.got = (uint32_t)written;
      uiProgress((int)(written * 100 / appSize), "FLASH FAILED", "write error");
      uiWarn("Write error");
      esp_ota_abort(handle);
      file.close();
      return false;
    }
    written += toRead;
    gOta.got = (uint32_t)written;
    uint32_t elapsed = millis() - writeStart;
    gOta.bps = elapsed ? (uint32_t)((uint64_t)written * 1000 / elapsed) : 0;
    int percent = (int)(written * 100 / appSize);
    if(percent != lastPercent)
    {
      uiProgress(percent, "Flashing...", detail);
      lastPercent = percent;
    }
  }
  file.close();

  const bool endOk = (esp_ota_end(handle) == ESP_OK);
  if(gEngForceFlash || gEngBypassAll)
  {
    if(written == 0)
    {
      gOta.failStep = 2;
      uiProgress(100, "FLASH FAILED", "no data");
      uiWarn("Update failed");
      return false;
    }
    Serial.printf("flash: force, end=%d written=%u/%u\n",
                  (int)endOk, (unsigned)written, (unsigned)appSize);
  }
  else if(written != appSize || !endOk)
  {
    gOta.failStep = 2;
    gOta.got = (uint32_t)written;
    uiProgress(100, "FLASH FAILED", "verify error");
    uiWarn("Update failed");
    return false;
  }

  {
    esp_app_desc_t nd;
    String ver;
    if(esp_ota_get_partition_description(target, &nd) == ESP_OK) ver = nd.version;
    saveFwMeta((uint8_t)targetSlot, filename, ver);
    clearFwSource((uint8_t)targetSlot);   // re-added by the GitHub hub only
  }

  gOta.step = 4;
  gOta.failStep = -1;
  gOta.got = (uint32_t)appSize;
  gOta.total = (uint32_t)appSize;
  gOta.bps = 0;
  uiProgress(100, "Done!", detail);
  delay(1000);
  return true;
}

// ---------------------------------------------------------------------------
// Network download
// ---------------------------------------------------------------------------

static String urlToFileName(const String &url)
{
  String u = url;
  int q = u.indexOf('?');
  if(q > 0) u = u.substring(0, q);
  int hash = u.indexOf('#');
  if(hash > 0) u = u.substring(0, hash);
  u.trim();
  int sl = u.lastIndexOf('/');
  String name = (sl >= 0) ? u.substring(sl + 1) : u;
  if(name.length() == 0) name = "download.bin";
  return name;
}

static void appendUrlLines(const String &text, String *urls, int maxCount, int &n)
{
  int start = 0;
  while(start < (int)text.length() && n < maxCount)
  {
    int nl = text.indexOf('\n', start);
    String line = (nl < 0) ? text.substring(start) : text.substring(start, nl);
    line.trim();
    start = (nl < 0) ? text.length() : nl + 1;
    if(line.length() == 0) continue;
    if(line.startsWith("#")) continue;
    if(line.startsWith("http://") || line.startsWith("https://"))
      urls[n++] = line;
  }
}

static bool fetchTextUrl(const String &url, String &out)
{
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(15000);
  if(!http.begin(url)) return false;
  int code = http.GET();
  if(code != HTTP_CODE_OK)
  {
    http.end();
    return false;
  }
  out = http.getString();
  http.end();
  return out.length() > 0;
}

// The URL list lives on the device: /update_url.txt in LittleFS, one URL per
// line. There is no server copy any more; the compiled defaults are only a
// factory fallback.
static int loadUrlList(String *urls, int maxCount)
{
  int n = 0;

  File f = LittleFS.open("/update_url.txt", "r");
  if(f)
  {
    String body = f.readString();
    f.close();
    appendUrlLines(body, urls, maxCount, n);
  }

  for(int i = 0; i < MAX_URLS && n < maxCount; i++)
  {
    if(DEFAULT_UPDATE_URLS[i] && DEFAULT_UPDATE_URLS[i][0])
      urls[n++] = DEFAULT_UPDATE_URLS[i];
  }
  return n;
}

// Rewrites /update_url.txt. An empty list removes the file, so the compiled
// defaults show up again instead of an empty list.
static bool saveUrlList(const String *urls, int count)
{
  if(count <= 0)
  {
    LittleFS.remove("/update_url.txt");
    return true;
  }

  File f = LittleFS.open("/update_url.txt", "w");
  if(!f) return false;
  for(int i = 0; i < count; i++) f.println(urls[i]);
  f.close();
  return true;
}

// Network phases reuse the firmware download screen. The percentage is only
// known once bytes are flowing; list/size probes show the same panel at 0%.
static void showNetworkWait(const char *line)
{
  drawUpdateProgress(0, "Please wait...", line);
}

static bool downloadToFile(const String &url, const String &fname)
{
  // A background (web) flash must not draw here; publish an OTA frame for the
  // UI task instead of painting the connect splash from this task.
  if(gWebFlash)
    uiProgress(0, "Downloading...", fname.c_str());
  else
    drawConnectSplash();

  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(20000);
  if(!http.begin(url)) return false;

  int code = http.GET();
  if(code != HTTP_CODE_OK)
  {
    http.end();
    return false;
  }

  int total = http.getSize();

  // Refuse the download before touching the volume when the server tells us
  // the size and LittleFS cannot hold it.
  if(total > 0)
  {
    size_t freeBytes = LittleFS.totalBytes() - LittleFS.usedBytes();
    if((size_t)total > freeBytes)
    {
      uiWarn("Not enough storage");
      http.end();
      return false;
    }
  }

  File out = LittleFS.open("/" + fname, FILE_WRITE);
  if(!out)
  {
    http.end();
    return false;
  }

  uint8_t buf[1024];
  int got = 0;
  int lastPercent = -1;
  uint32_t lastData = millis();
  WiFiClient *stream = http.getStreamPtr();

  gOta.step = 0;
  gOta.failStep = -1;
  gOta.got = 0;
  gOta.total = (total > 0) ? (uint32_t)total : 0;
  gOta.bps = 0;
  uiProgress(0, "Downloading...", fname.c_str());
  uint32_t dlStart = millis();
  uint32_t lastUi = millis();

  while(http.connected() || stream->available())
  {
    size_t avail = stream->available();
    if(avail)
    {
      size_t r = stream->readBytes(buf, avail < sizeof(buf) ? avail : sizeof(buf));
      if(r == 0) break;
      out.write(buf, r);
      got += (int)r;
      lastData = millis();
      gOta.got = (uint32_t)got;
      uint32_t el = millis() - dlStart;
      gOta.bps = el ? (uint32_t)((uint64_t)got * 1000 / el) : 0;
      if(total > 0)
      {
        int percent = (int)((int64_t)got * 100 / total);
        if(percent != lastPercent)
        {
          uiProgress(percent, "Downloading...", fname.c_str());
          lastPercent = percent;
        }
        if(got >= total) break;
      }
      else if(millis() - lastUi >= 300)
      {
        uiProgress(0, "Downloading...", fname.c_str());
        lastUi = millis();
      }
    }
    else
    {
      if((millis() - lastData) > 15000) break;
      delay(1);
    }
  }

  out.close();
  http.end();

  bool ok = (total > 0) ? (got == total) : (got > 0);
  if(!ok) LittleFS.remove("/" + fname);
  return ok;
}

static int downloadAllFromUrls()
{
  otaSetTarget(0);
  String urls[MAX_URLS];
  int urlCount = loadUrlList(urls, MAX_URLS);

  if(urlCount == 0)
  {
    gSprite.fillScreen(COL_BG);
    drawHeader("NETWORK");
    gSprite.setTextColor(COL_WARN, COL_BG);
    gSprite.drawString("No URLs configured", 10, 50, FONT_SMALL);
    gSprite.setTextColor(COL_MUTED, COL_BG);
    gSprite.drawString("Upload update_url.txt", 10, 80, FONT_SMALL);
    gSprite.drawString("or edit DEFAULT_UPDATE_URLS", 10, 98, FONT_SMALL);
    gSprite.drawString("Click to go back", 10, 140, FONT_SMALL);
    gSprite.pushSprite(0, 0);
    while(true)
    {
      uint32_t h = readButton();
      if(h > 0) break;
      delay(10);
    }
    return 0;
  }

  const char *pick[MAX_URLS];
  int pickCount = 0;
  for(int i = 0; i < urlCount; i++)
    pick[pickCount++] = urls[i].c_str();

  if(pickCount >= 2)
  {
    int sel = runChoice("Download", "Select URL:", pick, pickCount);
    if(sel < 0) return 0;
    String chosen = pick[sel];
    String fname = urlToFileName(chosen);
    if(downloadToFile(chosen, fname)) return 1;
    gSprite.fillScreen(COL_BG);
    drawHeader("DOWNLOAD");
    gSprite.setTextColor(COL_WARN, COL_BG);
    gSprite.drawString("Failed:", 10, 50, FONT_SMALL);
    gSprite.drawString(fname, 10, 70, FONT_SMALL);
    gSprite.setTextColor(COL_MUTED, COL_BG);
    gSprite.drawString("Click to go back", 10, 140, FONT_SMALL);
    gSprite.pushSprite(0, 0);
    while(true)
    {
      uint32_t h = readButton();
      if(h > 0) break;
      delay(10);
    }
    return 0;
  }

  String fname = urlToFileName(pick[0]);
  bool ok = downloadToFile(pick[0], fname);
  if(!ok)
  {
    gSprite.fillScreen(COL_BG);
    drawHeader("DOWNLOAD");
    gSprite.setTextColor(COL_WARN, COL_BG);
    gSprite.drawString("Failed:", 10, 50, FONT_SMALL);
    gSprite.drawString(fname, 10, 70, FONT_SMALL);
    gSprite.setTextColor(COL_MUTED, COL_BG);
    gSprite.drawString("Click to go back", 10, 140, FONT_SMALL);
    gSprite.pushSprite(0, 0);
    while(true)
    {
      uint32_t h = readButton();
      if(h > 0) break;
      delay(10);
    }
    return 0;
  }
  return 1;
}

// Network waits block the sketch task, so the progress bar is animated from a
// low-priority task. It only touches the bar strip and never runs while the
// sketch task draws, because stop() waits for it to exit.
static volatile bool gWaitRun = false;
static volatile int  gWaitPercent = -1;
static volatile TaskHandle_t gWaitTask = nullptr;

static void waitAnimTask(void *)
{
  // Draw straight to the panel: pushing the whole sprite every frame was
  // competing with the network task and made the connection feel slower.
  const int bx = 36, by = 102, bw = 246;
  const int seg = 60;
  const int span = bw - seg - 6;
  int pos = 0;
  int dir = 12;
  int stepDir = 1;

  while(gWaitRun)
  {
    if(!gUiQuiet)
    {
      tft.fillRoundRect(bx, by, bw, 18, 9, COL_TRACK);
      if(gWaitPercent >= 0)
      {
        int fw = (bw - 6) * gWaitPercent / 100;
        if(fw > 0) tft.fillRoundRect(bx + 3, by + 3, fw, 12, 6, COL_ACC);
      }
      else
      {
        tft.fillRoundRect(bx + 3 + pos, by + 3, seg, 12, 6, COL_ACC);
        // Ping-pong: left -> right -> left.
        pos += dir * stepDir;
        if(pos >= span)
        {
          pos = span;
          stepDir = -1;
        }
        else if(pos <= 0)
        {
          pos = 0;
          stepDir = 1;
        }
      }
    }
    vTaskDelay(pdMS_TO_TICKS(70));
  }
  gWaitTask = nullptr;
  vTaskDelete(NULL);
}

static void waitAnimStart()
{
  if(gWaitTask) return;
  gWaitRun = true;
  gWaitPercent = -1;
  xTaskCreatePinnedToCore(waitAnimTask, "waitanim", 4096, nullptr, 1,
                          (TaskHandle_t *)&gWaitTask, 0);
}

static void waitAnimStop()
{
  if(!gWaitTask) return;
  gWaitRun = false;
  uint32_t start = millis();
  while(gWaitTask && (millis() - start) < 1000) delay(5);
  gWaitTask = nullptr;
}

// Ask the server for the image size without keeping the body. GitHub redirects
// are followed, so the final asset host supplies the length.
static int fetchContentLength(const String &url)
{
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(8000);
  if(!http.begin(url)) return -1;
  waitAnimStart();
  // HEAD keeps the body off the wire; a GET probe used to start a full
  // transfer and then abort it, which added a noticeable delay.
  int code = http.sendRequest("HEAD");
  int len = -1;
  if(code == HTTP_CODE_OK) len = http.getSize();
  http.end();
  waitAnimStop();
  return len;
}

static String sizeLabel(int bytes)
{
  if(bytes <= 0) return "unknown";
  char buf[48];
  snprintf(buf, sizeof(buf), "%d.%02d MB (%d B)",
           bytes / (1024 * 1024),
           ((bytes % (1024 * 1024)) * 100) / (1024 * 1024),
           bytes);
  return String(buf);
}

// Large confirmation popup before a download. Keeps the normal dark panel; the
// frame uses the theme accent and the label/value columns are aligned. Shows
// the firmware name, expected size, target slot and the full source (URL or
// file path), scrolling when the source line does not fit.
static void drawFirmwareModal(const String &title, const String &name,
                              const String &size, int targetSlot,
                              const char *sourceLabel, const String &source,
                              bool flash, int scroll)
{
  gSprite.fillRoundRect(8, 10, 304, 150, 10, COL_PANEL);
  gSprite.drawRoundRect(8, 10, 304, 150, 10, COL_ACC);

  gSprite.setTextDatum(TC_DATUM);
  gSprite.setTextColor(COL_ACC, COL_PANEL);
  gSprite.drawString(title.c_str(), 160, 18, FONT_LARGE);
  gSprite.fillRect(20, 44, 280, 1, COL_LINE);

  const int lx = 18, vx = 98;
  gSprite.setTextDatum(TL_DATUM);

  gSprite.setTextColor(COL_MUTED, COL_PANEL);
  gSprite.drawString("Firmware:", lx, 50, FONT_TINY);
  gSprite.setTextColor(COL_TEXT, COL_PANEL);
  gSprite.setClipRect(vx, 50, 304 - vx, 10);
  gSprite.drawString(name.c_str(), vx, 50, FONT_TINY);
  gSprite.clearClipRect();

  gSprite.setTextColor(COL_MUTED, COL_PANEL);
  gSprite.drawString("Size:", lx, 64, FONT_TINY);
  gSprite.setTextColor(COL_TEXT, COL_PANEL);
  gSprite.drawString(size.c_str(), vx, 64, FONT_TINY);

  gSprite.setTextColor(COL_MUTED, COL_PANEL);
  gSprite.drawString("Target:", lx, 78, FONT_TINY);
  gSprite.setTextColor(COL_TEXT, COL_PANEL);
  gSprite.drawString((String("App") + String(targetSlot)).c_str(), vx, 78, FONT_TINY);

  gSprite.setTextColor(COL_MUTED, COL_PANEL);
  gSprite.drawString(sourceLabel, lx, 92, FONT_TINY);

  gSprite.fillRoundRect(16, 101, 288, 14, 4, COL_CELL);
  gSprite.setClipRect(18, 101, 284, 14);
  gSprite.setTextColor(COL_MUTED, COL_CELL);
  gSprite.drawString(source.c_str(), 18 - scroll, 103, FONT_TINY);
  gSprite.clearClipRect();

  const int by = 126, bw = 132, bh = 22;
  const int bx[2] = {18, 170};
  gSprite.setTextDatum(TC_DATUM);
  for(int i = 0; i < 2; i++)
  {
    bool sel = (i == 0) ? !flash : flash;
    uint16_t acc = (i == 0) ? COL_ACC : COL_WARN;
    uint16_t bg = sel ? (i == 0 ? COL_PANEL2 : COL_WARN) : COL_PANEL;
    uint16_t fg = sel ? (i == 0 ? COL_TEXT : COL_BG) : COL_MUTED;
    gSprite.fillRoundRect(bx[i], by, bw, bh, 6, bg);
    gSprite.drawRoundRect(bx[i], by, bw, bh, 6, sel ? acc : COL_LINE);
    gSprite.setTextColor(fg, bg);
    gSprite.drawString(i == 0 ? "CANCEL" : "FLASH",
                       bx[i] + bw / 2, by + 5, FONT_SMALL);
  }
  gSprite.setTextDatum(TL_DATUM);
  gSprite.pushSprite(0, 0);
}

static bool firmwareConfirmModal(const String &title, const String &name,
                                 int size, int targetSlot,
                                 const char *sourceLabel, const String &source)
{
  String sizeText = sizeLabel(size);
  int srcW = gSprite.textWidth(source.c_str(), FONT_TINY);
  bool flash = false;                    // default: cancel
  int scroll = 0;
  uint32_t scrollAt = millis();

  drawFirmwareModal(title, name, sizeText, targetSlot, sourceLabel, source,
                    flash, scroll);

  for(;;)
  {
    if(srcW > 280 && millis() - scrollAt >= 100)
    {
      scrollAt = millis();
      scroll += 2;
      if(scroll > srcW + 30) scroll = 0;
      // Only the source strip changes; the rest of the modal stays composed.
      gSprite.fillRoundRect(16, 101, 288, 14, 4, COL_CELL);
      gSprite.setClipRect(18, 101, 284, 14);
      gSprite.setTextDatum(TL_DATUM);
      gSprite.setTextColor(COL_MUTED, COL_CELL);
      gSprite.drawString(source.c_str(), 18 - scroll, 103, FONT_TINY);
      gSprite.clearClipRect();
      gSprite.pushSprite(0, 0);
    }

    int8_t d = readEncoder();
    if(d)
    {
      flash = !flash;
      drawFirmwareModal(title, name, sizeText, targetSlot, sourceLabel, source,
                        flash, scroll);
    }

    BtnEvent ev = readButtonEvent();
    if(ev == BTN_CLICK) return flash;
    if(ev == BTN_HOLD) return false;
    delay(10);
  }
}

static bool downloadOneFromUrls(String &outName, int targetSlot)
{
  String urls[MAX_URLS];
  int urlCount = loadUrlList(urls, MAX_URLS);

  // The list shows the downloaded file name instead of the full URL. Repeated
  // names get a number so two entries from different hosts stay distinct.
  // "+ Add URL" sits on top and "- Delete URL..." at the bottom; both save the
  // list straight to /update_url.txt.
  String labels[MAX_URLS];
  const char *pick[MAX_URLS + 2];

  for(;;)
  {
    int rows = 0;
    pick[rows++] = "+ Add URL";
    int urlBase = rows;
    for(int i = 0; i < urlCount; i++)
    {
      labels[i] = urlToFileName(urls[i]);
      for(int j = 0; j < i; j++)
      {
        if(labels[j] == labels[i])
        {
          labels[i] += " (";
          labels[i] += String(i + 1);
          labels[i] += ")";
          break;
        }
      }
      pick[rows++] = labels[i].c_str();
    }
    int deleteRow = -1;
    if(urlCount > 0)
    {
      deleteRow = rows;
      pick[rows++] = "- Delete URL...";
    }

    int sel = runChoice("FIRMWARE", "Select firmware or add URL:", pick, rows);
    if(sel < 0) return false;

    if(sel == 0)
    {
      String url;
      if(!runTextInput("ADD URL", "", url, nullptr, false)) continue;
      url.trim();
      if(!url.startsWith("http://") && !url.startsWith("https://"))
      {
        uiWarn("http(s) URL only");
        continue;
      }

      bool dup = false;
      for(int i = 0; i < urlCount; i++)
        if(urls[i] == url) { dup = true; break; }
      if(!dup)
      {
        if(urlCount < MAX_URLS) urls[urlCount++] = url;
        else urls[MAX_URLS - 1] = url;     // full: replace the last entry
        saveUrlList(urls, urlCount);
      }
      continue;
    }

    if(deleteRow >= 0 && sel == deleteRow)
    {
      const char *dpick[MAX_URLS];
      for(int i = 0; i < urlCount; i++) dpick[i] = labels[i].c_str();
      int d = runChoice("DELETE URL", "Remove which URL?", dpick, urlCount);
      if(d < 0) continue;
      for(int i = d; i < urlCount - 1; i++) urls[i] = urls[i + 1];
      if(urlCount > 0) urlCount--;
      saveUrlList(urls, urlCount);
      continue;
    }

    int idx = sel - urlBase;
    if(idx < 0 || idx >= urlCount) continue;

    showNetworkWait("Reading firmware size");
    int size = fetchContentLength(urls[idx]);
    if(!firmwareConfirmModal("Network Flash", labels[idx], size, targetSlot,
                             "Source URL:", urls[idx]))
      continue;                            // back to the list

    String fname = urlToFileName(urls[idx]);
    otaSetTarget(targetSlot);
    if(downloadToFile(urls[idx], fname))
    {
      outName = fname;
      return true;
    }

    gSprite.fillScreen(COL_BG);
    drawHeader("DOWNLOAD");
    gSprite.setTextColor(COL_WARN, COL_BG);
    gSprite.drawString("Download failed", 10, 54, FONT_SMALL);
    gSprite.setTextColor(COL_MUTED, COL_BG);
    gSprite.drawString(fname, 10, 74, FONT_TINY);
    gSprite.pushSprite(0, 0);
    delay(1800);
    return false;
  }
}

// Source -> slot -> firmware. Local files flash immediately; network downloads
// show a confirmation modal with the name, size and source URL first. GitHub
// asks for consent first, then runs the release hub; leaving the hub returns
// to this source list rather than to the slot picker.
static void runFirmwareUpdate()
{
  static const char *sourceNames[] = {"Local files", "Network", "GitHub"};
  static const int sourceIcons[] = {ICON_FOLDER, ICON_NET, ICON_OTA};
  static const uint16_t sourceAccs[] = {COL_GOLD, COL_ACC, COL_ACC2};

  for(;;)
  {
    int srcSel = runTileChoice("FIRMWARE", "Select source:",
                               "CLICK=OPEN  HOLD=BACK",
                               sourceNames, sourceIcons, sourceAccs, 3);
    if(srcSel < 0) return;

    // GitHub picks the target slot after the .bin, so this path skips the
    // slot picker here. Hold at the repository list returns to this source
    // list, one level only.
    if(srcSel == 2)
    {
      if(!ghDisclaimer()) continue;
      ghRunHub();
      continue;
    }

    static const char *slotNames[] = {"App0", "App1"};
    static const int slotIcons[] = {ICON_SLOT0, ICON_SLOT1};
    static const uint16_t slotAccs[] = {COL_OK, COL_VIOLET};
    int slotSel = runTileChoice("FIRMWARE", "Select target slot:",
                                "CLICK=OPEN  HOLD=BACK",
                                slotNames, slotIcons, slotAccs, 2);
    if(slotSel < 0) return;

    auto flashNow = [&](const String &name, bool removeCache) -> bool
    {
      gFlashBusy = true;
      bool ok = flashFirmware(name, slotSel);
      gFlashBusy = false;
      if(ok)
      {
        if(!setBootSlot(slotSel))
        {
          uiWarn("Could not select boot slot");
          return false;
        }
        // Network downloads are a temporary cache. Keep them on a failed flash
        // so the user can retry, remove them only after a successful write.
        if(removeCache) LittleFS.remove("/" + name);
        otaSetTarget(slotSel);
        gOta.step = 3;
        gOta.failStep = -1;
        gOta.got = gOta.total;
        gOta.bps = 0;
        drawOtaProgress(100, "Booting...", name.c_str());
        delay(600);
        ESP.restart();
      }
      return ok;
    };

    if(srcSel == 1)
    {
      String fname;
      if(!downloadOneFromUrls(fname, slotSel)) return;
      flashNow(fname, true);
      return;
    }

    String files[32];
    int fileCount = listFirmwareFiles(files, 32);
    if(fileCount == 0)
    {
      gSprite.fillScreen(COL_BG);
      drawHeader("FIRMWARE");
      gSprite.setTextColor(COL_WARN, COL_BG);
      gSprite.drawString("No .bin files found", 8, 54, FONT_SMALL);
      gSprite.setTextColor(COL_MUTED, COL_BG);
      gSprite.drawString("Use Network or web upload.", 8, 88, FONT_SMALL);
      gSprite.pushSprite(0, 0);
      delay(1800);
      return;
    }

    int fileSel = 0;
    drawFilePage(files, fileCount, fileSel, slotNames[slotSel]);

    while(true)
    {
      int8_t fd = readEncoder();
      if(fd)
      {
        fileSel = (fileSel + fd) % fileCount;
        if(fileSel < 0) fileSel += fileCount;
        drawFilePage(files, fileCount, fileSel, slotNames[slotSel]);
      }

      BtnEvent ev = readButtonEvent();
      if(ev == BTN_NONE) { delay(10); continue; }
      if(ev == BTN_HOLD) return;

      if(gFlashBusy || uploadBusy())
      {
        gSprite.fillScreen(COL_BG);
        drawHeader("FIRMWARE");
        gSprite.setTextColor(COL_WARN, COL_BG);
        gSprite.drawString("Web flash running", 8, 60, FONT_SMALL);
        gSprite.setTextColor(COL_MUTED, COL_BG);
        gSprite.drawString("Wait for it to finish", 8, 80, FONT_SMALL);
        gSprite.pushSprite(0, 0);
        delay(1200);
        drawFilePage(files, fileCount, fileSel, slotNames[slotSel]);
        continue;
      }

      File localFile = LittleFS.open("/" + files[fileSel], "r");
      int localSize = localFile ? (int)localFile.size() : -1;
      if(localFile) localFile.close();

      if(!firmwareConfirmModal("Local Flash", files[fileSel], localSize, slotSel,
                               "Source file:",
                               String("LittleFS:/") + files[fileSel]))
      {
        drawFilePage(files, fileCount, fileSel, slotNames[slotSel]);
        continue;
      }

      flashNow(files[fileSel], false);
      drawFilePage(files, fileCount, fileSel, slotNames[slotSel]);
    }
  }
}

// ---------------------------------------------------------------------------
// DBFM OTA: download the official updater app and always install it into app0.
// App0 is sacrificed: its firmware is replaced by DBFMupdater.bin, which then
// rewrites the recovery partition.
// ---------------------------------------------------------------------------

static const char *DBFM_UPDATER_URL =
  "https://github.com/GNBD/ats-mini-dualboot/releases/latest/download/DBFMupdater.bin";
static const char *DBFM_UPDATER_FILE = "DBFMupdater.bin";

// Large warning modal. Rotate to choose, click to confirm, hold to cancel.
static void drawDbfmOtaWarning(bool start)
{
  gSprite.fillRoundRect(8, 10, 304, 150, 10, COL_PANEL);
  gSprite.drawRoundRect(8, 10, 304, 150, 10, COL_WARN);

  gSprite.setTextDatum(TC_DATUM);
  gSprite.setTextColor(COL_WARN, COL_PANEL);
  gSprite.drawString("DO NOT POWER OFF", 160, 20, FONT_LARGE);
  gSprite.fillRect(20, 44, 280, 1, COL_LINE);

  gSprite.setTextColor(COL_TEXT, COL_PANEL);
  gSprite.drawString("DBFM OTA installs the recovery updater.", 160, 52, FONT_TINY);
  gSprite.setTextColor(COL_WARN, COL_PANEL);
  gSprite.drawString("Target: App0 - its firmware will be ERASED.", 160, 68, FONT_TINY);
  gSprite.setTextColor(COL_TEXT, COL_PANEL);
  gSprite.drawString("Never unplug power or USB during the update.", 160, 84, FONT_TINY);
  gSprite.drawString("The device reboots automatically.", 160, 100, FONT_TINY);
  gSprite.setTextColor(COL_MUTED, COL_PANEL);
  gSprite.drawString("Keep the battery charged and connected.", 160, 116, FONT_TINY);

  const int by = 126, bw = 132, bh = 22;
  const int bx[2] = {18, 170};
  for(int i = 0; i < 2; i++)
  {
    bool sel = (i == 0) ? !start : start;
    uint16_t acc = (i == 0) ? COL_MUTED : COL_WARN;
    uint16_t bg = sel ? (i == 0 ? COL_PANEL2 : COL_WARN) : COL_PANEL;
    uint16_t fg = sel ? (i == 0 ? COL_TEXT : COL_BG) : COL_MUTED;
    gSprite.fillRoundRect(bx[i], by, bw, bh, 6, bg);
    gSprite.drawRoundRect(bx[i], by, bw, bh, 6, sel ? acc : COL_LINE);
    gSprite.setTextColor(fg, bg);
    gSprite.drawString(i == 0 ? "CANCEL" : "START",
                       bx[i] + bw / 2, by + 5, FONT_SMALL);
  }
  gSprite.setTextDatum(TL_DATUM);
  gSprite.pushSprite(0, 0);
}

static bool dbfmOtaWarning()
{
  bool start = false;                    // default: cancel
  drawDbfmOtaWarning(start);

  for(;;)
  {
    int8_t d = readEncoder();
    if(d)
    {
      start = !start;
      drawDbfmOtaWarning(start);
    }

    BtnEvent ev = readButtonEvent();
    if(ev == BTN_CLICK) return start;
    if(ev == BTN_HOLD) return false;
    delay(10);
  }
}

static void runDbfmOta()
{
  if(WiFi.status() != WL_CONNECTED)
  {
    uiWarn("Wi-Fi is not connected");
    return;
  }

  if(!dbfmOtaWarning()) return;

  // DBFM OTA always uses app0. app1 and the running recovery are untouched.
  const int slotSel = 0;
  otaSetTarget(slotSel);

  String fname = DBFM_UPDATER_FILE;
  if(!downloadToFile(DBFM_UPDATER_URL, fname))
  {
    uiWarn("Download failed");
    return;
  }

  gFlashBusy = true;
  bool ok = flashFirmware(fname, slotSel);
  gFlashBusy = false;
  if(!ok)
  {
    // Keep the download so the same image can be retried without Wi-Fi.
    uiWarn("Flash failed - cache kept");
    return;
  }
  if(!setBootSlot(slotSel))
  {
    uiWarn("Could not select boot slot");
    return;
  }
  LittleFS.remove("/" + fname);

  otaSetTarget(0);
  gOta.step = 3;
  gOta.failStep = -1;
  gOta.got = gOta.total;
  gOta.bps = 0;
  drawOtaProgress(100, "Booting...", fname.c_str());
  delay(800);
  ESP.restart();
}
