// ---------------------------------------------------------------------------
// Engineering mode (4.3.7)
//
// Hidden behind the callsign: when it contains ENG_KEYWORD ("eng!!") the
// Settings > About tile opens this screen instead of the About pages. Removing
// the keyword closes the gate again; everything stored here stays in NVS.
//
// Left column = tab list, right column = a short summary of the tab. CLICK
// opens the tab, HOLD leaves the mode. Destructive actions always ask first.
// ---------------------------------------------------------------------------

#include <nvs.h>
#include <nvs_flash.h>
#include <esp_partition.h>
#include <esp_flash.h>

#define ENG_TABS 9
#define ENG_ROWS 8

static const char *engTabNames[ENG_TABS] = {
  "SYS", "CPU", "PART", "NVS", "IN", "DISP", "NET", "MISC", "FW"
};
static const uint16_t engTabAcc[ENG_TABS] = {
  COL_ACC, COL_GOLD, COL_WARN, COL_VIOLET, COL_OK, COL_ACC2, COL_ACC,
  COL_ROSE, COL_OK
};

static int gEngTab = 0;
static int gEngCpuBoot = 0;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static void engDrawKv(int y, const char *key, const String &value)
{
  gSprite.setTextDatum(TL_DATUM);
  gSprite.setTextColor(COL_MUTED, COL_BG);
  gSprite.drawString(key, 10, y, FONT_TINY);

  String shown = value;
  if(shown.length() > 30) shown = shown.substring(0, 29) + ".";
  gSprite.setTextDatum(TR_DATUM);
  gSprite.setTextColor(COL_TEXT, COL_BG);
  gSprite.drawString(shown.c_str(), 312, y, FONT_TINY);
  gSprite.setTextDatum(TL_DATUM);
}

static void engKvDraw(const char *title, const char **keys, String *vals,
                      int count, int top)
{
  gSprite.fillScreen(COL_BG);
  uiDotGrid();
  drawHeader(title);
  for(int i = 0; i < ENG_ROWS && top + i < count; i++)
    engDrawKv(28 + i * 15, keys[top + i], vals[top + i]);

  char pg[24] = "";
  if(count > ENG_ROWS)
    snprintf(pg, sizeof(pg), "%d-%d/%d", top + 1,
             min(top + ENG_ROWS, count), count);
  uiHintBar(pg, "TURN=SCROLL  HOLD=BACK");
  gSprite.pushSprite(0, 0);
}

// Scrolling key/value screen. Keys and values must outlive the call.
static void engKvScreen(const char *title, const char **keys, String *vals,
                        int count)
{
  int top = 0;
  engKvDraw(title, keys, vals, count, top);
  for(;;)
  {
    int8_t d = readEncoder();
    if(d)
    {
      int maxTop = (count > ENG_ROWS) ? count - ENG_ROWS : 0;
      top += d;
      if(top > maxTop) top = maxTop;
      if(top < 0) top = 0;
      engKvDraw(title, keys, vals, count, top);
    }
    BtnEvent ev = readButtonEvent();
    if(ev == BTN_HOLD || ev == BTN_CLICK) return;
    delay(10);
  }
}

// Simple blocking progress screen for the flash operations below.
static void engProgress(const char *label, int pct)
{
  gSprite.fillScreen(COL_BG);
  uiDotGrid();
  drawHeader("ENGINEERING");

  gSprite.setTextDatum(TL_DATUM);
  gSprite.setTextColor(COL_TEXT, COL_BG);
  gSprite.drawString(label, 12, 58, FONT_SMALL);

  gSprite.drawRect(12, 84, 296, 14, COL_LINE);
  if(pct > 0) gSprite.fillRect(14, 86, (292 * pct) / 100, 10, COL_ACC);

  char b[16];
  snprintf(b, sizeof(b), "%d%%", pct);
  gSprite.setTextDatum(TR_DATUM);
  gSprite.setTextColor(COL_MUTED, COL_BG);
  gSprite.drawString(b, 312, 108, FONT_TINY);
  gSprite.setTextDatum(TL_DATUM);
  gSprite.pushSprite(0, 0);
}

static String engUptime()
{
  uint32_t s = millis() / 1000;
  char b[32];
  snprintf(b, sizeof(b), "%02u:%02u:%02u", (unsigned)(s / 3600),
           (unsigned)((s / 60) % 60), (unsigned)(s % 60));
  return String(b);
}

static String engResetReason()
{
  switch(esp_reset_reason())
  {
    case ESP_RST_POWERON:  return "power on";
    case ESP_RST_SW:       return "software";
    case ESP_RST_PANIC:    return "panic";
    case ESP_RST_INT_WDT:  return "int wdt";
    case ESP_RST_TASK_WDT: return "task wdt";
    case ESP_RST_WDT:      return "wdt";
    case ESP_RST_DEEPSLEEP:return "deep sleep";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_SDIO:     return "sdio";
    default:               return "reason " + String((int)esp_reset_reason());
  }
}

// ---------------------------------------------------------------------------
// CPU clock (applied at boot only while the gate is open)
// ---------------------------------------------------------------------------

static int loadEngCpuBoot()
{
  if(!prefs.begin("engcfg", true, STORAGE_PARTITION)) return 0;
  int v = prefs.getInt("cpu", 0);
  prefs.end();
  if(v != 0 && v != 40 && v != 80 && v != 120 && v != 160 && v != 240) v = 0;
  return v;
}

static void saveEngCpuBoot(int mhz)
{
  if(!prefs.begin("engcfg", false, STORAGE_PARTITION)) return;
  prefs.putInt("cpu", mhz);
  prefs.end();
}

static void applyEngCpuBoot()
{
  gEngCpuBoot = loadEngCpuBoot();
  if(gEngMode && gEngCpuBoot > 0) setCpuFrequencyMhz(gEngCpuBoot);
}

// ---------------------------------------------------------------------------
// Enter warning: the tools behind this screen can destroy partitions,
// settings and the running firmware, so it is shown on every entry with "NO"
// as the default.
// ---------------------------------------------------------------------------

static void engDrawDisclaimer(bool go)
{
  gSprite.fillScreen(COL_BG);
  uiDotGrid();
  drawHeader("ENGINEERING");

  gSprite.fillRoundRect(8, 10, 304, 150, 10, COL_PANEL);
  gSprite.drawRoundRect(8, 10, 304, 150, 10, COL_WARN);
  gSprite.setTextDatum(TC_DATUM);
  gSprite.setTextColor(COL_WARN, COL_PANEL);
  gSprite.drawString("Engineering mode", 160, 18, FONT_LARGE);
  gSprite.fillRect(20, 44, 280, 1, COL_LINE);

  static const char *lines[] = {
    "Experimental system tools.",
    "Partition, NVS and flash",
    "edits can permanently",
    "damage firmware or settings.",
    "There is no undo.",
    "Continue at your own risk."
  };
  gSprite.setTextDatum(TL_DATUM);
  for(int i = 0; i < 6; i++)
  {
    gSprite.setTextColor(i == 5 ? COL_WARN : COL_TEXT, COL_PANEL);
    gSprite.drawString(lines[i], 20, 47 + i * 14, FONT_SMALL);
  }

  const int by = 136, bw = 132, bh = 22;
  const int bx[2] = {18, 170};
  gSprite.setTextDatum(TC_DATUM);
  for(int i = 0; i < 2; i++)
  {
    bool sel = (i == 0) ? !go : go;
    uint16_t acc = (i == 0) ? COL_WARN : COL_OK;
    uint16_t bg = sel ? ((i == 0) ? COL_PANEL2 : COL_OK) : COL_PANEL;
    uint16_t fg = sel ? ((i == 0) ? COL_TEXT : COL_BG) : COL_MUTED;
    gSprite.fillRoundRect(bx[i], by, bw, bh, 6, bg);
    gSprite.drawRoundRect(bx[i], by, bw, bh, 6, sel ? acc : COL_LINE);
    gSprite.setTextColor(fg, bg);
    gSprite.drawString(i == 0 ? "NO" : "YES", bx[i] + bw / 2, by + 5, FONT_SMALL);
  }
  gSprite.setTextDatum(TL_DATUM);
  gSprite.pushSprite(0, 0);
}

static bool engDisclaimer()
{
  bool go = false;
  engDrawDisclaimer(go);
  for(;;)
  {
    int8_t d = readEncoder();
    if(d)
    {
      go = !go;
      engDrawDisclaimer(go);
    }
    BtnEvent ev = readButtonEvent();
    if(ev == BTN_CLICK) return go;
    if(ev == BTN_HOLD) return false;
    delay(10);
  }
}

// ---------------------------------------------------------------------------
// SYS
// ---------------------------------------------------------------------------

static void engSys()
{
  static const char *keys[16];
  static String vals[16];
  int n = 0;
  char b[64];

  keys[n] = "CHIP";    vals[n++] = ESP.getChipModel();
  keys[n] = "REVISION"; snprintf(b, sizeof(b), "%d", (int)ESP.getChipRevision());
  vals[n++] = b;
  keys[n] = "CORES";   snprintf(b, sizeof(b), "%d", (int)ESP.getChipCores());
  vals[n++] = b;
  keys[n] = "CPU";     snprintf(b, sizeof(b), "%d MHz", (int)ESP.getCpuFreqMHz());
  vals[n++] = b;
  keys[n] = "FLASH";   snprintf(b, sizeof(b), "%u MB mode %d",
                                (unsigned)(ESP.getFlashChipSize() / 1048576),
                                (int)ESP.getFlashChipMode());
  vals[n++] = b;
  keys[n] = "HEAP";    snprintf(b, sizeof(b), "%u/%u kB min %u",
                                (unsigned)(ESP.getFreeHeap() / 1024),
                                (unsigned)(ESP.getHeapSize() / 1024),
                                (unsigned)(ESP.getMinFreeHeap() / 1024));
  vals[n++] = b;
  keys[n] = "PSRAM";   snprintf(b, sizeof(b), "%u/%u kB",
                                (unsigned)(ESP.getFreePsram() / 1024),
                                (unsigned)(ESP.getPsramSize() / 1024));
  vals[n++] = b;
  keys[n] = "SKETCH";  snprintf(b, sizeof(b), "%u kB",
                                (unsigned)(ESP.getSketchSize() / 1024));
  vals[n++] = b;
  keys[n] = "IDF";     vals[n++] = String(ESP.getSdkVersion());
  keys[n] = "BUILD";   vals[n++] = String(__DATE__) + " " + __TIME__;
  keys[n] = "RESET";   vals[n++] = engResetReason();
  keys[n] = "UPTIME";  vals[n++] = engUptime();
  keys[n] = "BOOT SLOT"; vals[n++] = gBootSlot;
  keys[n] = "LCD ID";  snprintf(b, sizeof(b), "0x%06X",
                                (unsigned)tft.getDisplayId());
  vals[n++] = b;
  keys[n] = "EFUSE MAC"; snprintf(b, sizeof(b), "%04X%08X",
                                  (unsigned)(ESP.getEfuseMac() >> 32),
                                  (unsigned)ESP.getEfuseMac());
  vals[n++] = b;

  engKvScreen("SYS", keys, vals, n);
}

// ---------------------------------------------------------------------------
// CPU
// ---------------------------------------------------------------------------

static void engCpu()
{
  static const int freqs[5] = {240, 160, 120, 80, 40};
  static String items[6];
  static const char *pick[6];

  for(;;)
  {
    char b[40];
    for(int i = 0; i < 5; i++)
    {
      snprintf(b, sizeof(b), "%d MHz%s", freqs[i],
               (freqs[i] == (int)ESP.getCpuFreqMHz()) ? "  *" : "");
      items[i] = b;
      pick[i] = items[i].c_str();
    }
    items[5] = String("Boot override: ") +
               (gEngCpuBoot ? String(gEngCpuBoot) + " MHz" : String("off"));
    pick[5] = items[5].c_str();

    String hint = String("Now: ") + String((int)ESP.getCpuFreqMHz()) + " MHz";
    int sel = ghRunList("CPU", hint.c_str(), pick, 6);
    if(sel < 0) return;

    if(sel < 5)
    {
      setCpuFrequencyMhz(freqs[sel]);
      uiToast("CPU clock changed");
    }
    else
    {
      // Cycle off -> 40 -> 80 -> 120 -> 160 -> 240 -> off.
      static const int cycle[7] = {0, 40, 80, 120, 160, 240, 240};
      int next = 0;
      for(int i = 0; i < 6; i++)
        if(cycle[i] == gEngCpuBoot) { next = cycle[i + 1]; break; }
      if(gEngCpuBoot == 240) next = 0;
      gEngCpuBoot = next;
      saveEngCpuBoot(next);
      uiToast(next ? "Boot override saved (needs eng!!)"
                   : "Boot override off");
    }
  }
}

// ---------------------------------------------------------------------------
// PART
// ---------------------------------------------------------------------------

#define ENG_MAX_PARTS 16

static const esp_partition_t *engParts[ENG_MAX_PARTS];
static String engPartLabels[ENG_MAX_PARTS];
static const char *engPartPick[ENG_MAX_PARTS];

// Defined below the partition screens, called from the PART menu.
static void engRawFlash();

static int engPartList()
{
  esp_partition_iterator_t it = esp_partition_find(
    ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, NULL);
  int n = 0;
  while(it && n < ENG_MAX_PARTS)
  {
    const esp_partition_t *p = esp_partition_get(it);
    engParts[n] = p;
    char b[80];
    snprintf(b, sizeof(b), "%s  %d/%d  %s", p->label, (int)p->type,
             (int)p->subtype, sizeLabel((int)p->size).c_str());
    engPartLabels[n] = b;
    engPartPick[n] = engPartLabels[n].c_str();
    n++;
    it = esp_partition_next(it);
  }
  if(it) esp_partition_iterator_release(it);
  return n;
}

static void engPartInfo(const esp_partition_t *p)
{
  static const char *keys[8];
  static String vals[8];
  int n = 0;
  char b[40];
  keys[n] = "LABEL";  vals[n++] = p->label;
  keys[n] = "TYPE";   snprintf(b, sizeof(b), "%d", (int)p->type); vals[n++] = b;
  keys[n] = "SUBTYPE";snprintf(b, sizeof(b), "%d", (int)p->subtype); vals[n++] = b;
  keys[n] = "OFFSET"; snprintf(b, sizeof(b), "0x%06X", (unsigned)p->address);
  vals[n++] = b;
  keys[n] = "SIZE";   snprintf(b, sizeof(b), "%u B", (unsigned)p->size);
  vals[n++] = b;
  keys[n] = "END";    snprintf(b, sizeof(b), "0x%06X",
                               (unsigned)(p->address + p->size)); vals[n++] = b;
  keys[n] = "ENCRYPTED"; vals[n++] = p->encrypted ? "yes" : "no";
  engKvScreen("PARTITION", keys, vals, n);
}

static bool engBackupPartition(const esp_partition_t *p)
{
  String path = "/part_" + String(p->label) + ".bin";
  if(!confirmDialog("BACKUP", p->label, "Click YES to write to files"))
    return false;

  File f = LittleFS.open(path, "w");
  if(!f) { uiWarn("Could not create file"); return false; }

  uint8_t *buf = (uint8_t *)ps_malloc(4096);
  if(!buf) { f.close(); uiWarn("No memory"); return false; }

  bool ok = true;
  int lastPct = -1;
  for(uint32_t off = 0; off < p->size; off += 4096)
  {
    size_t len = (p->size - off > 4096) ? 4096 : (p->size - off);
    if(esp_partition_read(p, off, buf, len) != ESP_OK) { ok = false; break; }
    if(f.write(buf, len) != len) { ok = false; break; }
    int pct = (int)((off + len) * 100 / p->size);
    if(pct / 5 != lastPct / 5) { engProgress("Backing up", pct); lastPct = pct; }
  }
  free(buf);
  f.close();
  if(!ok)
  {
    LittleFS.remove(path);
    uiWarn("Backup failed");
    return false;
  }
  engProgress("Backing up", 100);
  uiToast(path.c_str());
  delay(900);
  return true;
}

static bool engWritePartition(const esp_partition_t *p)
{
  static String files[32];
  static const char *pick[32];
  int count = listFirmwareFiles(files, 32);
  if(count == 0) { uiWarn("No .bin files"); return false; }
  for(int i = 0; i < count; i++) pick[i] = files[i].c_str();

  int sel = ghRunList("WRITE PARTITION", p->label, pick, count);
  if(sel < 0) return false;

  String path = "/" + files[sel];
  File f = LittleFS.open(path, "r");
  if(!f) { uiWarn("Open failed"); return false; }
  size_t fsz = f.size();
  if(fsz == 0 || fsz > p->size)
  {
    f.close();
    uiWarn("File does not fit");
    return false;
  }
  if(!confirmDialog("OVERWRITE", p->label, "Slot and settings are lost"))
  {
    f.close();
    return false;
  }

  uint32_t eraseLen = ((fsz + 4095) / 4096) * 4096;
  engProgress("Erasing", 0);
  if(esp_partition_erase_range(p, 0, eraseLen) != ESP_OK)
  {
    f.close();
    uiWarn("Erase failed");
    return false;
  }

  uint8_t *buf = (uint8_t *)ps_malloc(4096);
  if(!buf) { f.close(); uiWarn("No memory"); return false; }

  bool ok = true;
  size_t off = 0;
  int lastPct = -1;
  while(off < fsz)
  {
    size_t got = f.read(buf, 4096);
    if(got == 0) { ok = false; break; }
    if(esp_partition_write(p, off, buf, got) != ESP_OK) { ok = false; break; }
    off += got;
    int pct = (int)(off * 100 / fsz);
    if(pct / 5 != lastPct / 5) { engProgress("Writing", pct); lastPct = pct; }
  }
  free(buf);
  f.close();

  if(!ok) { uiWarn("Write failed"); return false; }
  engProgress("Writing", 100);
  uiToast("Partition written");
  delay(900);
  return true;
}

static void engPartitionActions(const esp_partition_t *p)
{
  static const char *items[] = {
    "Info", "Erase", "Backup to files", "Write from .bin", "Back"
  };
  for(;;)
  {
    int sel = ghRunList("PARTITION", p->label, items, 5);
    if(sel < 0 || sel == 4) return;

    if(sel == 0) engPartInfo(p);
    else if(sel == 1)
    {
      if(!confirmDialog("ERASE PARTITION", p->label, "This cannot be undone"))
        continue;
      if(erasePartitionProgress(p, p->label, 0, 100)) uiToast("Erased");
      else uiWarn("Erase failed");
      delay(700);
    }
    else if(sel == 2) engBackupPartition(p);
    else if(sel == 3) engWritePartition(p);
  }
}

static void engPart()
{
  static const char *items[] = {
    "Partition table", "Erase otadata", "Boot to App0", "Boot to App1",
    "Restore canonical", "Raw flash", "Back"
  };

  for(;;)
  {
    int sel = ghRunList("PART", "Flash partition control", items, 7);
    if(sel < 0 || sel == 6) return;

    if(sel == 0)
    {
      int n = engPartList();
      if(n == 0) { uiWarn("No partitions"); continue; }
      int pick = ghRunList("PARTITIONS", "CLICK=ACTIONS", engPartPick, n);
      if(pick >= 0) engPartitionActions(engParts[pick]);
    }
    else if(sel == 1)
    {
      const esp_partition_t *ota = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_OTA, NULL);
      if(!ota) { uiWarn("No otadata"); continue; }
      if(!confirmDialog("ERASE OTADATA", "Boot flags cleared",
                        "Default boot follows")) continue;
      if(esp_partition_erase_range(ota, 0, ota->size) == ESP_OK)
        uiToast("otadata erased");
      else uiWarn("Erase failed");
      delay(700);
    }
    else if(sel == 2 || sel == 3)
    {
      int slot = (sel == 3) ? 1 : 0;
      if(setBootSlot(slot)) uiToast(slot ? "App1 selected" : "App0 selected");
      else uiWarn("Could not select");
      delay(700);
    }
    else if(sel == 4)
    {
      if(!confirmDialog("RESTORE TABLE", "Canonical DES table", "Both slots kept"))
        continue;
      runPartitionRepair();
    }
    else if(sel == 5) engRawFlash();
  }
}

// ---------------------------------------------------------------------------
// Raw flash (inside PART)
// ---------------------------------------------------------------------------

static uint32_t engAskAddr(uint32_t fallback)
{
  char def[12];
  snprintf(def, sizeof(def), "0x%06X", (unsigned)fallback);
  String val;
  if(!runTextInput("FLASH ADDRESS", def, val, nullptr, false)) return 0;
  return (uint32_t)strtoul(val.c_str(), nullptr, 0);
}

static void engRawDump(uint32_t addr)
{
  uint32_t base = addr & ~0x3Fu;
  uint8_t buf[64];
  for(;;)
  {
    if(esp_flash_read(esp_flash_default_chip, buf, base, sizeof(buf)) != ESP_OK)
    {
      uiWarn("Read failed");
      return;
    }

    gSprite.fillScreen(COL_BG);
    uiDotGrid();
    drawHeader("RAW FLASH");
    gSprite.setTextDatum(TL_DATUM);
    char b[48];
    for(int r = 0; r < 8; r++)
    {
      int off = 0;
      off += snprintf(b, sizeof(b), "%06X:", (unsigned)(base + r * 8));
      for(int i = 0; i < 8; i++)
        off += snprintf(b + off, sizeof(b) - off, " %02X", buf[r * 8 + i]);
      gSprite.setTextColor(r == 0 ? COL_ACC : COL_TEXT, COL_BG);
      gSprite.drawString(b, 8, 28 + r * 15, FONT_TINY);
    }
    uiHintBar("CLICK=ADDR", "TURN=SCROLL  HOLD=BACK");
    gSprite.pushSprite(0, 0);

    int8_t d = readEncoder();
    if(d)
    {
      if(d > 0) base += 64;
      else base = (base >= 64) ? base - 64 : 0;
    }
    BtnEvent ev = readButtonEvent();
    if(ev == BTN_HOLD) return;
    if(ev == BTN_CLICK)
    {
      uint32_t a = engAskAddr(base);
      if(a) base = a & ~0x3Fu;
    }
    delay(10);
  }
}

static void engRawErase(uint32_t addr)
{
  uint32_t sector = addr & ~0xFFFu;
  char l1[32];
  snprintf(l1, sizeof(l1), "Sector 0x%06X", (unsigned)sector);
  if(!confirmDialog("ERASE SECTOR", l1, "4 KB, cannot be undone")) return;
  if(esp_flash_erase_region(esp_flash_default_chip, sector, 4096) != ESP_OK)
  {
    uiWarn("Erase failed");
    return;
  }
  uiToast("Sector erased");
  delay(700);
}

static void engRawWrite(uint32_t addr)
{
  static String files[32];
  static const char *pick[32];
  int count = listFirmwareFiles(files, 32);
  if(count == 0) { uiWarn("No .bin files"); return; }
  for(int i = 0; i < count; i++) pick[i] = files[i].c_str();

  int sel = ghRunList("RAW WRITE", String((unsigned long)addr, 16).c_str(),
                      pick, count);
  if(sel < 0) return;

  File f = LittleFS.open("/" + files[sel], "r");
  if(!f) { uiWarn("Open failed"); return; }
  size_t fsz = f.size();
  if(fsz == 0 || fsz > 0x400000)
  {
    f.close();
    uiWarn("Bad size");
    return;
  }
  if(!confirmDialog("RAW WRITE", "Sector erase + write", "At the given address"))
  {
    f.close();
    return;
  }

  uint32_t start = addr & ~0xFFFu;
  uint32_t len = ((fsz + (addr - start) + 4095) / 4096) * 4096;
  engProgress("Erasing", 0);
  if(esp_flash_erase_region(esp_flash_default_chip, start, len) != ESP_OK)
  {
    f.close();
    uiWarn("Erase failed");
    return;
  }

  uint8_t *buf = (uint8_t *)ps_malloc(4096);
  if(!buf) { f.close(); uiWarn("No memory"); return; }

  bool ok = true;
  size_t off = 0;
  int lastPct = -1;
  while(off < fsz)
  {
    size_t got = f.read(buf, 4096);
    if(got == 0) { ok = false; break; }
    if(esp_flash_write(esp_flash_default_chip, buf, addr + off, got) != ESP_OK)
    {
      ok = false;
      break;
    }
    off += got;
    int pct = (int)(off * 100 / fsz);
    if(pct / 5 != lastPct / 5) { engProgress("Writing", pct); lastPct = pct; }
  }
  free(buf);
  f.close();

  if(!ok) { uiWarn("Write failed"); return; }
  engProgress("Writing", 100);
  uiToast("Raw write done");
  delay(900);
}

static void engRawFlash()
{
  uint32_t addr = 0x0;
  static const char *items[] = {
    "Dump bytes", "Erase 4K sector", "Write .bin here", "Set address", "Back"
  };
  for(;;)
  {
    String hint = String("0x") + String((unsigned long)addr, 16);
    int sel = ghRunList("RAW FLASH", hint.c_str(), items, 5);
    if(sel < 0 || sel == 4) return;
    if(sel == 0) engRawDump(addr);
    else if(sel == 1) engRawErase(addr);
    else if(sel == 2) engRawWrite(addr);
    else if(sel == 3)
    {
      uint32_t a = engAskAddr(addr);
      if(a) addr = a;
    }
  }
}

// ---------------------------------------------------------------------------
// NVS
// ---------------------------------------------------------------------------

static int engNvsNamespaces(const char *part, String *out, int max)
{
  nvs_iterator_t it = nullptr;
  int n = 0;
  esp_err_t err = nvs_entry_find(part, nullptr, NVS_TYPE_ANY, &it);
  while(err == ESP_OK && n < max)
  {
    nvs_entry_info_t info;
    nvs_entry_info(it, &info);
    String ns = info.namespace_name;
    bool dup = false;
    for(int i = 0; i < n; i++)
      if(out[i] == ns) { dup = true; break; }
    if(!dup) out[n++] = ns;
    err = nvs_entry_next(&it);
  }
  if(it) nvs_release_iterator(it);
  return n;
}

static int engNvsKeys(const char *part, const String &ns, String *names,
                      nvs_type_t *types, int max)
{
  nvs_iterator_t it = nullptr;
  int n = 0;
  esp_err_t err = nvs_entry_find(part, ns.c_str(), NVS_TYPE_ANY, &it);
  while(err == ESP_OK && n < max)
  {
    nvs_entry_info_t info;
    nvs_entry_info(it, &info);
    names[n] = info.key;
    types[n] = info.type;
    n++;
    err = nvs_entry_next(&it);
  }
  if(it) nvs_release_iterator(it);
  return n;
}

static const char *engNvsTypeName(nvs_type_t t)
{
  switch(t)
  {
    case NVS_TYPE_U8:  return "u8";
    case NVS_TYPE_I8:  return "i8";
    case NVS_TYPE_U16: return "u16";
    case NVS_TYPE_I16: return "i16";
    case NVS_TYPE_U32: return "u32";
    case NVS_TYPE_I32: return "i32";
    case NVS_TYPE_U64: return "u64";
    case NVS_TYPE_I64: return "i64";
    case NVS_TYPE_STR: return "str";
    case NVS_TYPE_BLOB:return "blob";
    default:           return "?";
  }
}

static String engNvsValue(const char *part, const String &ns, const String &key,
                          nvs_type_t t)
{
  if(!prefs.begin(ns.c_str(), true, part)) return "?";
  String v;
  char b[48];
  switch(t)
  {
    case NVS_TYPE_U8:  snprintf(b, sizeof(b), "%u", (unsigned)prefs.getUChar(key.c_str(), 0)); v = b; break;
    case NVS_TYPE_I8:  snprintf(b, sizeof(b), "%d", (int)prefs.getChar(key.c_str(), 0)); v = b; break;
    case NVS_TYPE_U16: snprintf(b, sizeof(b), "%u", (unsigned)prefs.getUShort(key.c_str(), 0)); v = b; break;
    case NVS_TYPE_I16: snprintf(b, sizeof(b), "%d", (int)prefs.getShort(key.c_str(), 0)); v = b; break;
    case NVS_TYPE_U32: snprintf(b, sizeof(b), "%u", (unsigned)prefs.getUInt(key.c_str(), 0)); v = b; break;
    case NVS_TYPE_I32: snprintf(b, sizeof(b), "%d", prefs.getInt(key.c_str(), 0)); v = b; break;
    case NVS_TYPE_U64: snprintf(b, sizeof(b), "%llu",
                                (unsigned long long)prefs.getULong64(key.c_str(), 0)); v = b; break;
    case NVS_TYPE_I64: snprintf(b, sizeof(b), "%lld",
                                (long long)prefs.getLong64(key.c_str(), 0)); v = b; break;
    case NVS_TYPE_STR: v = prefs.getString(key.c_str(), ""); break;
    case NVS_TYPE_BLOB:snprintf(b, sizeof(b), "%u B",
                                (unsigned)prefs.getBytesLength(key.c_str())); v = b; break;
    default: v = "?"; break;
  }
  prefs.end();
  return v;
}

static void engNvsEdit(const char *part, const String &ns, const String &key,
                       nvs_type_t t, const String &current)
{
  if(t == NVS_TYPE_BLOB)
  {
    uiWarn("Blob is read only");
    return;
  }

  String value;
  if(!runTextInput("NVS VALUE", current, value, nullptr, true)) return;

  if(!prefs.begin(ns.c_str(), false, part))
  {
    uiWarn("Open failed");
    return;
  }
  switch(t)
  {
    case NVS_TYPE_STR: prefs.putString(key.c_str(), value); break;
    case NVS_TYPE_U8:  prefs.putUChar(key.c_str(), (uint8_t)value.toInt()); break;
    case NVS_TYPE_I8:  prefs.putChar(key.c_str(), (int8_t)value.toInt()); break;
    case NVS_TYPE_U16: prefs.putUShort(key.c_str(), (uint16_t)value.toInt()); break;
    case NVS_TYPE_I16: prefs.putShort(key.c_str(), (int16_t)value.toInt()); break;
    case NVS_TYPE_U32: prefs.putUInt(key.c_str(), (uint32_t)value.toInt()); break;
    case NVS_TYPE_I32: prefs.putInt(key.c_str(), (int)value.toInt()); break;
    case NVS_TYPE_U64: prefs.putULong64(key.c_str(), (uint64_t)value.toInt()); break;
    case NVS_TYPE_I64: prefs.putLong64(key.c_str(), (int64_t)value.toInt()); break;
    default: break;
  }
  prefs.end();
  uiToast("Saved");
  delay(600);
}

static void engNvsKey(const char *part, const String &ns, const String &key,
                      nvs_type_t t)
{
  static String items[4];
  static const char *pick[4];

  for(;;)
  {
    String val = engNvsValue(part, ns, key, t);
    items[0] = String("Value: ") + val;
    items[1] = String("Type:  ") + engNvsTypeName(t);
    items[2] = "Edit";
    items[3] = "Delete key";
    for(int i = 0; i < 4; i++) pick[i] = items[i].c_str();

    int sel = ghRunList("NVS KEY", key.c_str(), pick, 4);
    if(sel < 0) return;
    if(sel == 2)
    {
      engNvsEdit(part, ns, key, t, val);
    }
    else if(sel == 3)
    {
      if(!confirmDialog("DELETE KEY", key.c_str(), "This cannot be undone"))
        continue;
      if(prefs.begin(ns.c_str(), false, part))
      {
        prefs.remove(key.c_str());
        prefs.end();
      }
      uiToast("Deleted");
      delay(600);
      return;
    }
  }
}

static void engNvsNamespace(const char *part, const String &ns)
{
  static String names[24];
  static nvs_type_t types[24];
  static String labels[24];
  static const char *pick[24];

  for(;;)
  {
    int count = engNvsKeys(part, ns, names, types, 24);
    // "Erase namespace" is offered as the first row.
    labels[0] = "<erase namespace>";
    pick[0] = labels[0].c_str();
    for(int i = 0; i < count; i++)
    {
      labels[i + 1] = names[i] + "  [" + engNvsTypeName(types[i]) + "]";
      pick[i + 1] = labels[i + 1].c_str();
    }

    int sel = ghRunList("NVS", ns.c_str(), pick, count + 1);
    if(sel < 0) return;

    if(sel == 0)
    {
      if(!confirmDialog("ERASE NAMESPACE", ns.c_str(),
                        "All keys are deleted"))
        continue;
      nvs_handle_t h;
      if(nvs_open_from_partition(part, ns.c_str(), NVS_READWRITE, &h) == ESP_OK)
      {
        nvs_erase_all(h);
        nvs_commit(h);
        nvs_close(h);
      }
      uiToast("Namespace erased");
      delay(700);
      continue;
    }

    engNvsKey(part, ns, names[sel - 1], types[sel - 1]);
  }
}

static void engNvsBrowse(const char *part, const char *title)
{
  static String namespaces[12];
  static const char *pick[12];

  // Partition-level NVS must be open before the iterator can run; the call is
  // a no-op when Preferences already initialized it.
  nvs_flash_init_partition(part);

  String hint = String(title) + " namespaces";
  int count = engNvsNamespaces(part, namespaces, 12);
  if(count == 0) { uiWarn("No namespaces"); return; }
  for(int i = 0; i < count; i++) pick[i] = namespaces[i].c_str();

  int sel = ghRunList("NVS", hint.c_str(), pick, count);
  if(sel < 0) return;
  engNvsNamespace(part, namespaces[sel]);
}

// The app slots each have their own NVS region (DES), but the running table
// only exposes one of them as "settings". Re-register the same label on the
// other region so the normal NVS API (and editor) works there too, then put
// the real partition back.
static bool engNvsUseEnv(uint32_t addr)
{
  nvs_flash_deinit_partition("settings");     // harmless when not open
  const esp_partition_t *real = esp_partition_find_first(
    ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, "settings");
  if(!real) return false;

  static esp_partition_t view;
  view = *real;
  view.address = addr;
  return nvs_flash_init_partition_ptr(&view) == ESP_OK;
}

static void engNvsRestoreEnv()
{
  nvs_flash_deinit_partition("settings");
  nvs_flash_init_partition("settings");
}

static void engNvs()
{
  static String labels[3];
  static const char *pick[3];
  char b[32];

  snprintf(b, sizeof(b), "App env0 0x%06X", (unsigned)DES_SETTINGS_ENV0);
  labels[1] = b;
  snprintf(b, sizeof(b), "App env1 0x%06X", (unsigned)DES_SETTINGS_ENV1);
  labels[2] = b;

  for(;;)
  {
    labels[0] = "Recovery rec_settings";
    pick[0] = labels[0].c_str();
    pick[1] = labels[1].c_str();
    pick[2] = labels[2].c_str();

    int sel = ghRunList("NVS", "Choose NVS store", pick, 3);
    if(sel < 0) return;

    if(sel == 0)
    {
      engNvsBrowse(STORAGE_PARTITION, "rec_settings");
      continue;
    }

    uint32_t addr = (sel == 1) ? DES_SETTINGS_ENV0 : DES_SETTINGS_ENV1;
    if(!engNvsUseEnv(addr))
    {
      uiWarn("Cannot open this region");
      engNvsRestoreEnv();
      continue;
    }
    engNvsBrowse("settings", addr == DES_SETTINGS_ENV0 ? "app env0" : "app env1");
    engNvsRestoreEnv();
  }
}

// ---------------------------------------------------------------------------
// IN (live input diagnostics)
// ---------------------------------------------------------------------------

static void engInput()
{
  int32_t pos = 0;
  int32_t last = 0;
  uint32_t pressAt = 0;

  for(;;)
  {
    int8_t d = readEncoder(false);
    if(d)
    {
      last = d;
      pos += d;
    }
    bool down = (digitalRead(ENCODER_PUSH_BUTTON) == LOW);
    if(down && pressAt == 0) pressAt = millis();
    if(!down) pressAt = 0;

    // Raw battery ADC: same pin and settle as readBatteryVolts(), but shown
    // as the raw number as well so the divider can be checked by hand.
    uint32_t sum = 0;
    for(int i = 0; i < 8; i++) sum += analogRead(4);
    int raw = (int)(sum / 8);

    gSprite.fillScreen(COL_BG);
    uiDotGrid();
    drawHeader("IN");

    static const char *keys[8];
    static String vals[8];
    int n = 0;
    char b[48];
    keys[n] = "ENC DELTA"; snprintf(b, sizeof(b), "%d", (int)last);
    vals[n++] = b;
    keys[n] = "ENC POS";   snprintf(b, sizeof(b), "%ld", (long)pos);
    vals[n++] = b;
    keys[n] = "BUTTON";    vals[n++] = down ? "DOWN" : "up";
    keys[n] = "HOLD MS";   snprintf(b, sizeof(b), "%u",
                                    (unsigned)(pressAt ? millis() - pressAt : 0));
    vals[n++] = b;
    keys[n] = "BATT RAW";  snprintf(b, sizeof(b), "%d", raw); vals[n++] = b;
    keys[n] = "BATT VOLT"; snprintf(b, sizeof(b), "%.2f V",
                                    (double)readBatteryVolts()); vals[n++] = b;
    keys[n] = "GPIO 2";    vals[n++] = String(digitalRead(2));
    keys[n] = "GPIO 1";    vals[n++] = String(digitalRead(1));

    for(int i = 0; i < n; i++) engDrawKv(28 + i * 15, keys[i], vals[i]);
    uiHintBar("CLICK=RESET", "HOLD=BACK");
    gSprite.pushSprite(0, 0);

    BtnEvent ev = readButtonEvent();
    if(ev == BTN_HOLD) return;
    if(ev == BTN_CLICK) { pos = 0; last = 0; }
    delay(30);
  }
}

// ---------------------------------------------------------------------------
// DISP
// ---------------------------------------------------------------------------

static void engWaitAny()
{
  while(readButtonEvent() == BTN_NONE) delay(10);
}

static void engTestBars()
{
  static const uint16_t bars[8] = {
    0xF800, 0x07E0, 0x001F, 0xFFE0, 0xF81F, 0x07FF, 0xFFFF, 0x0000
  };
  gSprite.fillScreen(COL_BG);
  for(int i = 0; i < 8; i++)
    gSprite.fillRect(i * 40, 0, 40, SCR_H, bars[i]);
  gSprite.pushSprite(0, 0);
  engWaitAny();
}

static void engTestGradient()
{
  for(int x = 0; x < SCR_W; x++)
  {
    uint8_t r = (uint8_t)(x * 255 / (SCR_W - 1));
    gSprite.drawFastVLine(x, 0, SCR_H / 3, gSprite.color565(r, 0, 0));
    gSprite.drawFastVLine(x, SCR_H / 3, SCR_H / 3, gSprite.color565(0, r, 0));
    gSprite.drawFastVLine(x, 2 * SCR_H / 3, SCR_H - 2 * SCR_H / 3,
                          gSprite.color565(0, 0, r));
  }
  gSprite.pushSprite(0, 0);
  engWaitAny();
}

static void engTestGrid()
{
  gSprite.fillScreen(COL_BG);
  for(int x = 0; x < SCR_W; x += 8)
    gSprite.drawFastVLine(x, 0, SCR_H, COL_LINE);
  for(int y = 0; y < SCR_H; y += 8)
    gSprite.drawFastHLine(0, y, SCR_W, COL_LINE);
  gSprite.drawRect(0, 0, SCR_W, SCR_H, COL_TEXT);
  gSprite.drawFastHLine(0, SCR_H / 2, SCR_W, COL_WARN);
  gSprite.drawFastVLine(SCR_W / 2, 0, SCR_H, COL_WARN);
  gSprite.pushSprite(0, 0);
  engWaitAny();
}

static void engTestFonts()
{
  gSprite.fillScreen(COL_BG);
  gSprite.setTextDatum(TL_DATUM);
  gSprite.setTextColor(COL_TEXT, COL_BG);
  gSprite.drawString("Font4  ABCxyz 0123", 8, 8, FONT_LARGE);
  gSprite.drawString("Font2  ABCxyz 0123", 8, 44, FONT_SMALL);
  gSprite.drawString("Font0  ABCxyz 0123", 8, 72, FONT_TINY);
  gSprite.drawString("!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~", 8, 96, FONT_TINY);
  gSprite.pushSprite(0, 0);
  engWaitAny();
}

static void engTestTiming()
{
  uint32_t t0 = millis();
  const int frames = 20;
  for(int i = 0; i < frames; i++)
  {
    gSprite.fillScreen(COL_BG);
    gSprite.fillRect(8, 8, 100, 40, COL_ACC);
    gSprite.pushSprite(0, 0);
  }
  uint32_t dt = millis() - t0;

  gSprite.fillScreen(COL_BG);
  gSprite.setTextDatum(TL_DATUM);
  gSprite.setTextColor(COL_TEXT, COL_BG);
  char b[64];
  snprintf(b, sizeof(b), "%d frames in %lu ms", frames, (unsigned long)dt);
  gSprite.drawString(b, 10, 40, FONT_SMALL);
  snprintf(b, sizeof(b), "%.1f ms/frame, %.1f fps",
           dt / (double)frames, frames * 1000.0 / (double)(dt ? dt : 1));
  gSprite.drawString(b, 10, 66, FONT_SMALL);
  gSprite.setTextColor(COL_MUTED, COL_BG);
  gSprite.drawString("fillScreen + pushSprite at the current clock", 10, 92,
                     FONT_TINY);
  gSprite.pushSprite(0, 0);
  engWaitAny();
}

static void engTestBacklight()
{
  for(int pct = 0; pct <= 100; pct += 2)
  {
    ledcWrite(PIN_LCD_BL, (pct * 255) / 100);
    delay(12);
  }
  for(int pct = 100; pct >= 0; pct -= 2)
  {
    ledcWrite(PIN_LCD_BL, (pct * 255) / 100);
    delay(6);
  }
  applyBrightness(loadBrightness());
  uiToast("Backlight restored");
  delay(600);
}

static void engDisp()
{
  static const char *items[] = {
    "Colour bars", "Gradient", "Pixel grid", "Fonts", "Draw timing",
    "Backlight sweep", "Back"
  };

  for(;;)
  {
    int sel = ghRunList("DISP", "CLICK=RUN", items, 7);
    if(sel < 0 || sel == 6) return;
    if(sel == 0) engTestBars();
    else if(sel == 1) engTestGradient();
    else if(sel == 2) engTestGrid();
    else if(sel == 3) engTestFonts();
    else if(sel == 4) engTestTiming();
    else if(sel == 5) engTestBacklight();
  }
}

// ---------------------------------------------------------------------------
// NET
// ---------------------------------------------------------------------------

static void engNetInfo()
{
  static const char *keys[10];
  static String vals[10];
  int n = 0;
  char b[48];

  keys[n] = "MODE"; vals[n++] = (WiFi.getMode() == WIFI_MODE_NULL) ? "off"
             : ((WiFi.status() == WL_CONNECTED) ? "STA connected" : "STA/AP");
  keys[n] = "MAC";  vals[n++] = WiFi.macAddress();
  keys[n] = "EFUSE MAC"; snprintf(b, sizeof(b), "%04X%08X",
                                  (unsigned)(ESP.getEfuseMac() >> 32),
                                  (unsigned)ESP.getEfuseMac());
  vals[n++] = b;
  keys[n] = "IP";   vals[n++] = WiFi.localIP().toString();
  keys[n] = "GATEWAY"; vals[n++] = WiFi.gatewayIP().toString();
  keys[n] = "DNS";  vals[n++] = WiFi.dnsIP().toString();
  keys[n] = "SSID"; vals[n++] = WiFi.SSID();
  if(WiFi.status() == WL_CONNECTED)
  {
    snprintf(b, sizeof(b), "%d dBm", (int)WiFi.RSSI()); vals[n++] = b;
    keys[n] = "CHANNEL"; snprintf(b, sizeof(b), "%d", (int)WiFi.channel());
    vals[n++] = b;
  }
  keys[n] = "AP IP"; vals[n++] = WiFi.softAPIP().toString();
  keys[n] = "TX POWER"; snprintf(b, sizeof(b), "%d", (int)WiFi.getTxPower());
  vals[n++] = b;

  engKvScreen("NET", keys, vals, n);
}

static void engNetScan()
{
  if(WiFi.getMode() == WIFI_MODE_NULL) { uiWarn("WiFi is off"); return; }
  engProgress("Scanning WiFi", 30);
  int n = WiFi.scanNetworks();
  if(n <= 0) { WiFi.scanDelete(); uiWarn("No networks"); return; }

  static String labels[20];
  static const char *pick[20];
  int count = (n > 20) ? 20 : n;
  for(int i = 0; i < count; i++)
  {
    char b[64];
    snprintf(b, sizeof(b), "%s  %d dBm  ch%d", WiFi.SSID(i).c_str(),
             (int)WiFi.RSSI(i), (int)WiFi.channel(i));
    labels[i] = b;
    pick[i] = labels[i].c_str();
  }
  String hint = String(count) + " networks";
  ghRunList("NET SCAN", hint.c_str(), pick, count);
  WiFi.scanDelete();
}

static void engNetLatency()
{
  if(WiFi.status() != WL_CONNECTED) { uiWarn("WiFi not connected"); return; }
  engProgress("Testing 1.1.1.1:53", 20);

  uint32_t total = 0;
  int ok = 0;
  for(int i = 0; i < 3; i++)
  {
    WiFiClient c;
    uint32_t t0 = millis();
    if(c.connect("1.1.1.1", 53, 3000))
    {
      total += millis() - t0;
      ok++;
    }
    c.stop();
  }

  gSprite.fillScreen(COL_BG);
  uiDotGrid();
  drawHeader("NET LATENCY");
  gSprite.setTextDatum(TL_DATUM);
  gSprite.setTextColor(COL_TEXT, COL_BG);
  char b[64];
  snprintf(b, sizeof(b), "%d/3 connects, avg %lu ms", ok,
           (unsigned long)(ok ? total / ok : 0));
  gSprite.drawString(b, 10, 60, FONT_SMALL);
  gSprite.setTextColor(COL_MUTED, COL_BG);
  gSprite.drawString("TCP connect to 1.1.1.1:53 (3 s timeout)", 10, 86,
                     FONT_TINY);
  gSprite.pushSprite(0, 0);
  engWaitAny();
}

static void engNet()
{
  static const char *items[] = {"Info", "AP scan", "Latency", "Back"};
  for(;;)
  {
    int sel = ghRunList("NET", "CLICK=OPEN", items, 4);
    if(sel < 0 || sel == 3) return;
    if(sel == 0) engNetInfo();
    else if(sel == 1) engNetScan();
    else if(sel == 2) engNetLatency();
  }
}

// ---------------------------------------------------------------------------
// MISC (system experiments)
// ---------------------------------------------------------------------------

static void saveEngExtras()
{
  if(!prefs.begin("engcfg", false, STORAGE_PARTITION)) return;
  prefs.putBool("enc", gEngEncReverse);
  prefs.putBool("acc", gEngEncAccel);
  prefs.putInt("wait", gEngBootWaitMs);
  prefs.end();
}

static void engRotTest()
{
  for(int r = 0; r < 4; r++)
  {
    tft.setRotation(r);
    tft.fillScreen(COL_BG);
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(COL_TEXT, COL_BG);
    char b[24];
    snprintf(b, sizeof(b), "ROTATION %d", r);
    tft.drawString(b, 6, 6, FONT_SMALL);
    tft.drawRect(0, 0, tft.width(), tft.height(), COL_WARN);
    tft.drawString("W x H", 6, 26, FONT_TINY);
    snprintf(b, sizeof(b), "%d x %d", (int)tft.width(), (int)tft.height());
    tft.drawString(b, 6, 42, FONT_TINY);
    delay(1000);
  }
  tft.setRotation(3);
  tft.fillScreen(COL_BG);
  gSprite.fillScreen(COL_BG);
  uiToast("Rotation restored");
  delay(600);
}

static void engPanicTest()
{
  if(!confirmDialog("PANIC TEST", "Triggers a CPU panic", "Device restarts"))
    return;
  abort();
}

static void engWatchdogTest()
{
  if(!confirmDialog("WATCHDOG TEST", "Busy loop until the", "task WDT fires"))
    return;
  for(;;) { }                                 // no yield: task WDT resets
}

static void engFormatLittleFs()
{
  if(!confirmDialog("FORMAT LittleFS", "All files are erased", "Cannot be undone"))
    return;
  engProgress("Formatting LittleFS", 50);
  if(LittleFS.format()) uiToast("LittleFS formatted");
  else uiWarn("Format failed");
  delay(900);
}

static void engFormatNvs()
{
  if(!confirmDialog("FORMAT NVS", "ALL settings are erased", "Callsign and gate too!"))
    return;
  if(!confirmDialog("ARE YOU SURE", "Boot slot is kept", "Boot menu always reset"))
    return;
  engProgress("Erasing rec_settings", 50);
  esp_err_t err = nvs_flash_erase_partition(STORAGE_PARTITION);
  nvs_flash_init_partition(STORAGE_PARTITION);
  if(err == ESP_OK) uiToast("NVS erased");
  else uiWarn(nvsErrText(err));
  delay(1200);
}

static void engMisc()
{
  static const int waits[5] = {1000, 3000, 5000, 10000, 30000};
  static String items[9];
  static const char *pick[9];

  for(;;)
  {
    char b[48];
    items[0] = String("Boot wait: ") + String(gEngBootWaitMs / 1000) + " s";
    items[1] = String("Encoder: ") + (gEngEncReverse ? "REVERSE" : "normal");
    items[2] = String("Accel: ") + (gEngEncAccel ? "ON" : "OFF");
    items[3] = "Rotation test";
    items[4] = "Panic test";
    items[5] = "Watchdog test";
    items[6] = "Format LittleFS";
    items[7] = "Format NVS (all!)";
    items[8] = "Back";
    for(int i = 0; i < 9; i++) pick[i] = items[i].c_str();

    int sel = ghRunList("MISC", "System experiments", pick, 9);
    if(sel < 0 || sel == 8) return;

    if(sel == 0)
    {
      int next = 0;
      for(int i = 0; i < 4; i++)
        if(waits[i] == gEngBootWaitMs) { next = waits[i + 1]; break; }
      if(gEngBootWaitMs == 30000) next = 1000;
      gEngBootWaitMs = next;
      saveEngExtras();
      snprintf(b, sizeof(b), "Boot wait %d s", next / 1000);
      uiToast(b);
    }
    else if(sel == 1)
    {
      gEngEncReverse = !gEngEncReverse;
      saveEngExtras();
      uiToast(gEngEncReverse ? "Encoder reversed" : "Encoder normal");
    }
    else if(sel == 2)
    {
      gEngEncAccel = !gEngEncAccel;
      saveEngExtras();
      uiToast(gEngEncAccel ? "Acceleration ON" : "Acceleration OFF");
    }
    else if(sel == 3) engRotTest();
    else if(sel == 4) engPanicTest();
    else if(sel == 5) engWatchdogTest();
    else if(sel == 6) engFormatLittleFs();
    else if(sel == 7) engFormatNvs();
  }
}

// ---------------------------------------------------------------------------
// FW
// ---------------------------------------------------------------------------

static void engFwInfo()
{
  static const char *keys[12];
  static String vals[12];
  int n = 0;
  char b[64];

  keys[n] = "VERSION"; vals[n++] = RECOVERY_VERSION;
  keys[n] = "BUILD";   vals[n++] = String(__DATE__) + " " + __TIME__;
  keys[n] = "BOOT SLOT"; vals[n++] = gBootSlot;

  const esp_partition_t *p0 = esp_partition_find_first(
    ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, NULL);
  const esp_partition_t *p1 = esp_partition_find_first(
    ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_1, NULL);
  keys[n] = "APP0 SIZE"; vals[n++] = p0 ? sizeLabel((int)p0->size) : "-";
  keys[n] = "APP1 SIZE"; vals[n++] = p1 ? sizeLabel((int)p1->size) : "-";

  esp_app_desc_t d;
  if(p0 && esp_ota_get_partition_description(p0, &d) == ESP_OK)
  {
    keys[n] = "APP0 FW"; vals[n++] = String(d.version) + " " + d.project_name;
  }
  else { keys[n] = "APP0 FW"; vals[n++] = "empty"; }
  if(p1 && esp_ota_get_partition_description(p1, &d) == ESP_OK)
  {
    keys[n] = "APP1 FW"; vals[n++] = String(d.version) + " " + d.project_name;
  }
  else { keys[n] = "APP1 FW"; vals[n++] = "empty"; }

  snprintf(b, sizeof(b), "%u/%u kB", (unsigned)(LittleFS.usedBytes() / 1024),
           (unsigned)(LittleFS.totalBytes() / 1024));
  keys[n] = "LITTLEFS"; vals[n++] = b;
  keys[n] = "TAG APP0"; vals[n++] = loadFwTag(0).length() ? loadFwTag(0) : "-";
  keys[n] = "TAG APP1"; vals[n++] = loadFwTag(1).length() ? loadFwTag(1) : "-";

  engKvScreen("FW", keys, vals, n);
}

static void engFwFiles()
{
  static String files[32];
  static const char *pick[32];
  int count = fsListFiles(files, 32);
  if(count == 0) { uiWarn("No files"); return; }
  for(int i = 0; i < count; i++) pick[i] = files[i].c_str();
  String hint = String(count) + " in LittleFS";
  ghRunList("FILES", hint.c_str(), pick, count);
}

static void engFw()
{
  static const char *items[] = {"Info", "Files", "Backup menu", "Back"};
  for(;;)
  {
    int sel = ghRunList("FW", "Firmware and storage", items, 4);
    if(sel < 0 || sel == 3) return;
    if(sel == 0) engFwInfo();
    else if(sel == 1) engFwFiles();
    else if(sel == 2) runBackupMenu();
  }
}

// ---------------------------------------------------------------------------
// Tab screen
// ---------------------------------------------------------------------------

static int engSummary(int tab, String *out, int max)
{
  int n = 0;
  char b[64];

  switch(tab)
  {
    case 0:  // SYS
      out[n++] = String("Chip: ") + ESP.getChipModel();
      snprintf(b, sizeof(b), "CPU %d MHz", (int)ESP.getCpuFreqMHz());
      out[n++] = b;
      snprintf(b, sizeof(b), "Heap %u kB free", (unsigned)(ESP.getFreeHeap() / 1024));
      out[n++] = b;
      snprintf(b, sizeof(b), "PSRAM %u kB free", (unsigned)(ESP.getFreePsram() / 1024));
      out[n++] = b;
      out[n++] = String("IDF ") + ESP.getSdkVersion();
      out[n++] = String("Up ") + engUptime();
      break;
    case 1:  // CPU
      snprintf(b, sizeof(b), "Now %d MHz", (int)ESP.getCpuFreqMHz());
      out[n++] = b;
      out[n++] = String("Boot override: ") +
                 (gEngCpuBoot ? String(gEngCpuBoot) + " MHz" : String("off"));
      out[n++] = "Click to change";
      break;
    case 2:  // PART
      out[n++] = "Flash partition table";
      out[n++] = "Erase / backup / write";
      out[n++] = "otadata and boot slot";
      break;
    case 3:  // NVS
      out[n++] = "Recovery + app NVS";
      out[n++] = "env0 / env1 settings,";
      out[n++] = "keys, values, delete";
      break;
    case 4:  // IN
      snprintf(b, sizeof(b), "Battery %.2f V",
               (double)readBatteryVolts());
      out[n++] = b;
      out[n++] = "Encoder, button, GPIO";
      break;
    case 5:  // DISP
      out[n++] = "Colour bars, gradient,";
      out[n++] = "grid, fonts, timing,";
      out[n++] = "backlight sweep";
      break;
    case 6:  // NET
      out[n++] = WiFi.macAddress();
      out[n++] = String("IP ") + WiFi.localIP().toString();
      snprintf(b, sizeof(b), "RSSI %d dBm", (int)WiFi.RSSI());
      out[n++] = b;
      break;
    case 7:  // MISC
      out[n++] = String("Boot wait ") + String(gEngBootWaitMs / 1000) + " s";
      out[n++] = String("Encoder ") + (gEngEncReverse ? "reversed" : "normal");
      out[n++] = "Rotation, panic, WDT,";
      out[n++] = "format LittleFS/NVS";
      break;
    case 8:  // FW
      out[n++] = String("DBFM ") + RECOVERY_VERSION;
      out[n++] = String("Slot ") + gBootSlot;
      out[n++] = "Firmware, files, backup";
      break;
  }
  return (n > max) ? max : n;
}

static void engDrawTabs(int tab)
{
  gSprite.fillScreen(COL_BG);
  uiDotGrid();
  drawHeader("ENGINEERING");

  for(int i = 0; i < ENG_TABS; i++)
  {
    int y = 26 + i * 13;
    bool on = (i == tab);
    uint16_t acc = engTabAcc[i];
    gSprite.fillRoundRect(6, y, 64, 12, 4, on ? COL_HL : COL_PANEL);
    gSprite.drawRoundRect(6, y, 64, 12, 4, on ? acc : COL_LINE);
    gSprite.setTextDatum(TL_DATUM);
    gSprite.setTextColor(on ? acc : COL_MUTED, on ? COL_HL : COL_PANEL);
    gSprite.drawString(engTabNames[i], 14, y + 2, FONT_TINY);
  }

  gSprite.drawFastVLine(74, 26, 120, COL_LINE);

  String sum[8];
  int n = engSummary(tab, sum, 8);
  for(int i = 0; i < n; i++)
  {
    gSprite.setTextDatum(TL_DATUM);
    gSprite.setTextColor(i == 0 ? COL_TEXT : COL_MUTED, COL_BG);
    gSprite.drawString(sum[i].c_str(), 80, 32 + i * 17, FONT_TINY);
  }

  uiHintBar("TURN=TAB", "CLICK=OPEN  HOLD=EXIT");
  gSprite.pushSprite(0, 0);
}

static void runEngineering()
{
  if(!engDisclaimer()) return;

  gEngCpuBoot = loadEngCpuBoot();
  gEngTab = 0;
  engDrawTabs(gEngTab);

  for(;;)
  {
    int8_t d = readEncoder();
    if(d)
    {
      gEngTab = (gEngTab + d) % ENG_TABS;
      if(gEngTab < 0) gEngTab += ENG_TABS;
      engDrawTabs(gEngTab);
    }

    BtnEvent ev = readButtonEvent();
    if(ev == BTN_HOLD) return;
    if(ev == BTN_CLICK)
    {
      if(gEngTab == 0) engSys();
      else if(gEngTab == 1) engCpu();
      else if(gEngTab == 2) engPart();
      else if(gEngTab == 3) engNvs();
      else if(gEngTab == 4) engInput();
      else if(gEngTab == 5) engDisp();
      else if(gEngTab == 6) engNet();
      else if(gEngTab == 7) engMisc();
      else engFw();
      engDrawTabs(gEngTab);
    }
    delay(10);
  }
}
