// SPDX-FileCopyrightText: 2025-2026 JIN (GNBD)
// SPDX-License-Identifier: MIT
// Part of ats-mini-recovery-theme. Included by the main .ino in this order.

// ---------------------------------------------------------------------------
// NVS manager
//
// One screen per store: the recovery store, App0 env0 and App1 env1. Each
// store lists its namespaces, each namespace its keys, and each key can be
// viewed, edited, dumped as bytes, deleted or exported.
//
// Extra tools (hex dump, raw write, image backup, JSON export) can be hidden
// individually with the NVS_SHOW_* flags below.
// ---------------------------------------------------------------------------

#include <cJSON.h>

#define NVS_SHOW_HEX       1   // partition hex dump
#define NVS_SHOW_BACKUP    1   // partition image backup / restore
#define NVS_SHOW_JSON      1   // JSON export / import
#define NVS_SHOW_RAWWRITE  1   // raw byte write into the partition

#define NVS_MAX_NS   32
#define NVS_MAX_KEYS 48

static void nvsSortNames(String *a, int n, nvs_type_t *t);

struct NvsStore
{
  const char *label;
  const char *part;        // NVS partition name
  uint32_t addr;           // 0 = real partition, else settings view address
};

static const NvsStore kNvsStores[4] = {
  {"Recovery rec_settings", STORAGE_PARTITION, 0},
  {"App0 env0", "settings", DES_SETTINGS_ENV0},
  {"App1 env1", "settings", DES_SETTINGS_ENV1},
  {"System nvs", "nvs", 0},
};

static String nvsTag(const NvsStore &s)
{
  String t = s.label;
  t.replace(" ", "_");
  t.replace("(", "");
  t.replace(")", "");
  return t;
}

static bool nvsPartView(const NvsStore &s, esp_partition_t &view)
{
  const esp_partition_t *p = esp_partition_find_first(
    ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, s.part);
  if(!p) return false;
  view = *p;
  if(s.addr) view.address = s.addr;
  return true;
}

static bool nvsHexNibble(char c, uint8_t &v)
{
  if(c >= '0' && c <= '9') { v = c - '0'; return true; }
  if(c >= 'a' && c <= 'f') { v = c - 'a' + 10; return true; }
  if(c >= 'A' && c <= 'F') { v = c - 'A' + 10; return true; }
  return false;
}

// "01 02 ff" -> bytes. Returns the count, 0 when malformed.
static int nvsParseHex(const String &text, uint8_t *out, int max)
{
  int n = 0;
  int hi = -1;
  for(size_t i = 0; i < text.length() && n < max; i++)
  {
    char c = text[i];
    if(c == ' ' || c == ',' || c == '-' || c == ':') { hi = -1; continue; }
    uint8_t v;
    if(!nvsHexNibble(c, v)) return 0;
    if(hi < 0) hi = v;
    else { out[n++] = (uint8_t)((hi << 4) | v); hi = -1; }
  }
  return (hi < 0) ? n : 0;
}

// ---------------------------------------------------------------------------
// Key screen
// ---------------------------------------------------------------------------

static void nvsHexValue(const char *part, const String &ns, const String &key,
                        nvs_type_t t)
{
  uint8_t buf[256];
  size_t len = 0;

  if(!prefs.begin(ns.c_str(), true, part)) { uiWarn("Open failed"); return; }
  if(t == NVS_TYPE_BLOB) len = prefs.getBytesLength(key.c_str());
  else if(t == NVS_TYPE_STR) len = prefs.getString(key.c_str(), "").length();
  prefs.end();
  if(len > sizeof(buf)) len = sizeof(buf);

  if(!prefs.begin(ns.c_str(), true, part)) return;
  if(t == NVS_TYPE_BLOB) prefs.getBytes(key.c_str(), buf, len);
  else if(t == NVS_TYPE_STR)
  {
    String v = prefs.getString(key.c_str(), "");
    memcpy(buf, v.c_str(), len);
  }
  prefs.end();

  // 8 bytes per row, four rows per page.
  const int perPage = 32;
  int pages = (int)((len + perPage - 1) / perPage);
  if(pages < 1) pages = 1;
  int page = 0;

  while(true)
  {
    gSprite.fillScreen(COL_BG);
    drawHeader("NVS HEX");
    char hdr[64];
    snprintf(hdr, sizeof(hdr), "%s / %u B  %d/%d",
             key.c_str(), (unsigned)len, page + 1, pages);
    gSprite.setTextColor(COL_MUTED, COL_BG);
    gSprite.drawString(hdr, 8, 28, FONT_TINY);

    for(int r = 0; r < 8; r++)
    {
      int o = page * perPage + r * 8;
      if(o >= (int)len) break;
      char line[48];
      int p = snprintf(line, sizeof(line), "%03X ", (unsigned)o);
      for(int i = 0; i < 8 && o + i < (int)len; i++)
        p += snprintf(line + p, sizeof(line) - p, "%02X ", buf[o + i]);
      gSprite.setTextColor(COL_TEXT, COL_BG);
      gSprite.drawString(line, 10, 46 + r * 12, FONT_TINY);
    }

    uiHintBar("TURN=PAGE", "CLICK=NEXT  HOLD=BACK");
    gSprite.pushSprite(0, 0);

    int8_t d = readEncoder();
    if(d)
    {
      page = (page + d) % pages;
      if(page < 0) page += pages;
      continue;
    }
    BtnEvent ev = readButtonEvent();
    if(ev == BTN_HOLD) return;
    if(ev == BTN_CLICK)
    {
      page = (page + 1) % pages;
      continue;
    }
    delay(10);
  }
}

static void nvsKey(const char *part, const String &ns, const String &key,
                   nvs_type_t t)
{
  for(;;)
  {
    String val = engNvsValue(part, ns, key, t);
    String shown = val;
    if(shown.length() > 40) shown = shown.substring(0, 40) + "...";

    static String lines[4];
    static const char *items[4];
    static const char *metas[4];
    lines[0] = String("Value: ") + shown;
    items[0] = lines[0].c_str();
    metas[0] = engNvsTypeName(t);
    items[1] = (t == NVS_TYPE_STR || t == NVS_TYPE_BLOB) ? "Hex view"
                                                         : "Type info";
    metas[1] = "HEX";
    items[2] = "Delete key";
    metas[2] = "DEL";
    items[3] = "Back";
    metas[3] = "BACK";

    static const uint16_t kAcc[4] = {COL_GOLD, COL_GOLD, COL_WARN, COL_MUTED};
    int sel = ghRunListAcc("NVS KEY", "Click the value to edit", items, metas,
                          4, kAcc);
    if(sel < 0 || sel == 3) return;

    // The value row itself opens the editor; blobs open the hex view instead.
    if(sel == 0)
    {
      if(t == NVS_TYPE_BLOB)
      {
        nvsHexValue(part, ns, key, t);
        continue;
      }
      String value;
      if(!runTextInput("NVS VALUE", val, value, nullptr, true)) continue;
      if(!prefs.begin(ns.c_str(), false, part)) { uiWarn("Open failed"); continue; }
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
      continue;
    }

    if(sel == 1)
    {
      if(t == NVS_TYPE_STR || t == NVS_TYPE_BLOB)
      {
        nvsHexValue(part, ns, key, t);
      }
      else
      {
        char b[64];
        snprintf(b, sizeof(b), "Type: %s  Size: %u B", engNvsTypeName(t),
                 (unsigned)(t == NVS_TYPE_U64 || t == NVS_TYPE_I64 ? 8 : 4));
        uiWarn(b);
      }
      continue;
    }

    if(sel == 2)
    {
      if(!confirmDialog("DELETE KEY", key.c_str(), "This cannot be undone"))
        continue;
      if(prefs.begin(ns.c_str(), false, part))
      {
        prefs.remove(key.c_str());
        prefs.end();
      }
      uiToast("Deleted");
      return;
    }
  }
}

// ---------------------------------------------------------------------------
// Add key
// ---------------------------------------------------------------------------

static void nvsAddKey(const char *part, const String &ns)
{
  static const char *types[5] = {"String", "i32", "u32", "u8", "i8"};
  static const char *tmeta[5] = {"STR", "I32", "U32", "U8", "I8"};
  static const int32_t tkind[5] = {NVS_TYPE_STR, NVS_TYPE_I32, NVS_TYPE_U32,
                                   NVS_TYPE_U8, NVS_TYPE_I8};

  String key;
  if(!runTextInput("KEY NAME", "", key, nullptr, false)) return;

  int ti = ghRunListEx("TYPE", key.c_str(), types, tmeta, 5, -1, COL_GOLD);
  if(ti < 0) return;

  String value;
  if(!runTextInput("VALUE", "", value, nullptr, true)) return;

  if(!prefs.begin(ns.c_str(), false, part))
  {
    uiWarn("Open failed");
    return;
  }
  switch(tkind[ti])
  {
    case NVS_TYPE_STR: prefs.putString(key.c_str(), value); break;
    case NVS_TYPE_I32: prefs.putInt(key.c_str(), (int)value.toInt()); break;
    case NVS_TYPE_U32: prefs.putUInt(key.c_str(), (uint32_t)value.toInt()); break;
    case NVS_TYPE_U8:  prefs.putUChar(key.c_str(), (uint8_t)value.toInt()); break;
    case NVS_TYPE_I8:  prefs.putChar(key.c_str(), (int8_t)value.toInt()); break;
  }
  prefs.end();
  uiToast("Added");
}

// ---------------------------------------------------------------------------
// Namespace screen
// ---------------------------------------------------------------------------

static void nvsNamespace(const char *part, const String &ns)
{
  static String names[NVS_MAX_KEYS];
  static nvs_type_t types[NVS_MAX_KEYS];
  static String metas[NVS_MAX_KEYS + 2];
  static const char *items[NVS_MAX_KEYS + 2];
  static const char *mpick[NVS_MAX_KEYS + 2];

  for(;;)
  {
    int n = engNvsKeys(part, ns, names, types, NVS_MAX_KEYS);
    nvsSortNames(names, n, types);
    int row = 0;
    for(int i = 0; i < n; i++)
    {
      items[row] = names[i].c_str();
      metas[row] = engNvsTypeName(types[i]);
      mpick[row] = metas[row].c_str();
      row++;
    }
    items[row] = "Add key";
    mpick[row++] = "NEW";
    items[row] = "Erase namespace";
    mpick[row++] = "DEL";

    static uint16_t accs[NVS_MAX_KEYS + 2];
    for(int i = 0; i < row; i++) accs[i] = (i < n) ? COL_GOLD : COL_WARN;

    String title = "NVS / ";
    title += ns;
    int sel = ghRunListAcc(title.c_str(), "Keys:", items, mpick, row, accs);
    if(sel < 0) return;
    if(sel == n) { nvsAddKey(part, ns); continue; }
    if(sel == n + 1)
    {
      if(!confirmDialog("ERASE NAMESPACE", ns.c_str(), "All keys are deleted"))
        continue;
      nvs_handle_t h;
      if(nvs_open_from_partition(part, ns.c_str(), NVS_READWRITE, &h) == ESP_OK)
      {
        nvs_erase_all(h);
        nvs_commit(h);
        nvs_close(h);
      }
      uiToast("Namespace erased");
      continue;
    }
    nvsKey(part, ns, names[sel], types[sel]);
  }
}

// ---------------------------------------------------------------------------
// Extra tools
// ---------------------------------------------------------------------------

#if NVS_SHOW_HEX
static void nvsHexDump(const NvsStore &s)
{
  esp_partition_t view;
  if(!nvsPartView(s, view)) { uiWarn("Partition not found"); return; }

  const uint32_t perPage = 64;             // 4 rows x 16 bytes
  uint32_t pages = (view.size + perPage - 1) / perPage;
  uint32_t page = 0;

  while(true)
  {
    gSprite.fillScreen(COL_BG);
    drawHeader("NVS HEX");

    uint8_t buf[perPage];
    uint32_t off = page * perPage;
    uint32_t len = (view.size - off < perPage) ? (view.size - off) : perPage;
    if(esp_partition_read(&view, off, buf, len) != ESP_OK) len = 0;

    char hdr[64];
    snprintf(hdr, sizeof(hdr), "%06X..%06X  %u/%u",
             (unsigned)off, (unsigned)(off + len), (unsigned)(page + 1),
             (unsigned)pages);
    gSprite.setTextColor(COL_MUTED, COL_BG);
    gSprite.drawString(hdr, 8, 28, FONT_TINY);

    for(int r = 0; r < 4; r++)
    {
      char line[64];
      int p = snprintf(line, sizeof(line), "%04X  ", (unsigned)(off + r * 16));
      for(int i = 0; i < 16; i++)
      {
        uint32_t o = r * 16 + i;
        if(o < len) p += snprintf(line + p, sizeof(line) - p, "%02X ", buf[o]);
        else p += snprintf(line + p, sizeof(line) - p, "   ");
      }
      gSprite.setTextColor(COL_TEXT, COL_BG);
      gSprite.drawString(line, 8, 48 + r * 22, FONT_TINY);
    }

    uiHintBar("TURN=PAGE", "CLICK=NEXT  HOLD=BACK");
    gSprite.pushSprite(0, 0);

    int8_t d = readEncoder();
    if(d)
    {
      page = (uint32_t)((int32_t)page + d) % pages;
      continue;
    }
    BtnEvent ev = readButtonEvent();
    if(ev == BTN_HOLD) return;
    if(ev == BTN_CLICK) { page = (page + 1) % pages; continue; }
    delay(10);
  }
}
#endif

#if NVS_SHOW_BACKUP
static void nvsBackup(const NvsStore &s)
{
  esp_partition_t view;
  if(!nvsPartView(s, view)) { uiWarn("Partition not found"); return; }

  String path = "/nvs_" + nvsTag(s) + ".bin";
  File f = LittleFS.open(path, "w");
  if(!f) { uiWarn("Open failed"); return; }

  uint8_t buf[512];
  bool ok = true;
  for(uint32_t off = 0; off < view.size; off += sizeof(buf))
  {
    uint32_t n = view.size - off;
    if(n > sizeof(buf)) n = sizeof(buf);
    if(esp_partition_read(&view, off, buf, n) != ESP_OK) { ok = false; break; }
    if(f.write(buf, n) != n) { ok = false; break; }
  }
  f.close();
  uiToast(ok ? "Backed up" : "Backup failed");
}

static void nvsRestore(const NvsStore &s)
{
  esp_partition_t view;
  if(!nvsPartView(s, view)) { uiWarn("Partition not found"); return; }

  String path = "/nvs_" + nvsTag(s) + ".bin";
  File f = LittleFS.open(path, "r");
  if(!f) { uiWarn("No backup file"); return; }
  if(!confirmDialog("RESTORE NVS", path.c_str(), "Erase and restore this store?"))
  {
    f.close();
    return;
  }

  if(esp_partition_erase_range(&view, 0, view.size) != ESP_OK)
  {
    f.close();
    uiWarn("Erase failed");
    return;
  }

  uint8_t buf[512];
  uint32_t off = 0;
  bool ok = true;
  while(f.available())
  {
    size_t n = f.read(buf, sizeof(buf));
    if(!n) break;
    if(esp_partition_write(&view, off, buf, n) != ESP_OK) { ok = false; break; }
    off += n;
  }
  f.close();
  uiToast(ok ? "Restored" : "Restore failed");
}
#endif

#if NVS_SHOW_RAWWRITE
static void nvsRawWrite(const NvsStore &s)
{
  esp_partition_t view;
  if(!nvsPartView(s, view)) { uiWarn("Partition not found"); return; }

  String offs, bytes;
  if(!runTextInput("OFFSET (HEX)", "0", offs, nullptr, false)) return;
  uint32_t off = strtoul(offs.c_str(), nullptr, 16);
  if(off >= view.size) { uiWarn("Out of range"); return; }

  if(!runTextInput("BYTES (HEX)", "", bytes, nullptr, false)) return;
  uint8_t buf[64];
  int n = nvsParseHex(bytes, buf, sizeof(buf));
  if(n <= 0) { uiWarn("Bad hex"); return; }
  if(off + n > view.size) n = view.size - off;

  if(!confirmDialog("RAW WRITE", s.label, "Write bytes into the NVS store?"))
    return;

  if(esp_partition_write(&view, off, buf, n) != ESP_OK)
    uiWarn("Write failed");
  else
    uiToast("Written");
}
#endif

// ---------------------------------------------------------------------------
// JSON export / import
// ---------------------------------------------------------------------------

#if NVS_SHOW_JSON
static void nvsJsonExport(const NvsStore &s)
{
  static String nsNames[NVS_MAX_NS];
  static String keys[NVS_MAX_KEYS];
  static nvs_type_t types[NVS_MAX_KEYS];

  cJSON *root = cJSON_CreateObject();
  if(!root) { uiWarn("No memory"); return; }
  cJSON_AddStringToObject(root, "store", s.label);

  int nsCount = engNvsNamespaces(s.part, nsNames, NVS_MAX_NS);
  cJSON *nsObj = cJSON_CreateObject();
  cJSON_AddItemToObject(root, "namespaces", nsObj);
  for(int i = 0; i < nsCount; i++)
  {
    cJSON *o = cJSON_CreateObject();
    cJSON_AddItemToObject(nsObj, nsNames[i].c_str(), o);
    int n = engNvsKeys(s.part, nsNames[i], keys, types, NVS_MAX_KEYS);
    for(int k = 0; k < n; k++)
    {
      cJSON *kv = cJSON_CreateObject();
      cJSON_AddItemToObject(o, keys[k].c_str(), kv);
      cJSON_AddStringToObject(kv, "type", engNvsTypeName(types[k]));
      String val = engNvsValue(s.part, nsNames[i], keys[k], types[k]);
      cJSON_AddStringToObject(kv, "value", val.c_str());
    }
  }

  char *txt = cJSON_Print(root);
  cJSON_Delete(root);
  if(!txt) { uiWarn("Print failed"); return; }

  String path = "/nvs_" + nvsTag(s) + ".json";
  File f = LittleFS.open(path, "w");
  bool ok = f && f.print(txt) > 0;
  if(f) f.close();
  cJSON_free(txt);
  uiToast(ok ? "Exported" : "Export failed");
}

static void nvsJsonImport(const NvsStore &s)
{
  String path = "/nvs_" + nvsTag(s) + ".json";
  File f = LittleFS.open(path, "r");
  if(!f) { uiWarn("No JSON file"); return; }
  String body = f.readString();
  f.close();

  cJSON *root = cJSON_Parse(body.c_str());
  if(!root) { uiWarn("Bad JSON"); return; }
  cJSON *namespaces = cJSON_GetObjectItem(root, "namespaces");
  if(!cJSON_IsObject(namespaces))
  {
    cJSON_Delete(root);
    uiWarn("Bad JSON");
    return;
  }
  if(!confirmDialog("IMPORT JSON", path.c_str(), "Overwrite keys from this file?"))
  {
    cJSON_Delete(root);
    return;
  }

  cJSON *ns = nullptr;
  cJSON_ArrayForEach(ns, namespaces)
  {
    if(!cJSON_IsObject(ns)) continue;
    if(!prefs.begin(ns->string, false, s.part)) continue;
    cJSON *kv = nullptr;
    cJSON_ArrayForEach(kv, ns)
    {
      cJSON *tv = cJSON_GetObjectItem(kv, "type");
      cJSON *vv = cJSON_GetObjectItem(kv, "value");
      if(!cJSON_IsString(tv) || !cJSON_IsString(vv)) continue;
      String t = tv->valuestring;
      String v = vv->valuestring;
      if(t == "str") prefs.putString(kv->string, v);
      else if(t == "u8") prefs.putUChar(kv->string, (uint8_t)v.toInt());
      else if(t == "i8") prefs.putChar(kv->string, (int8_t)v.toInt());
      else if(t == "u16") prefs.putUShort(kv->string, (uint16_t)v.toInt());
      else if(t == "i16") prefs.putShort(kv->string, (int16_t)v.toInt());
      else if(t == "u32") prefs.putUInt(kv->string, (uint32_t)v.toInt());
      else if(t == "i32") prefs.putInt(kv->string, (int)v.toInt());
      else if(t == "u64") prefs.putULong64(kv->string, (uint64_t)v.toInt());
      else if(t == "i64") prefs.putLong64(kv->string, (int64_t)v.toInt());
    }
    prefs.end();
  }
  cJSON_Delete(root);
  uiToast("Imported");
}
#endif

// ---------------------------------------------------------------------------
// Ordering and labels
// ---------------------------------------------------------------------------

static void nvsSortNames(String *a, int n, nvs_type_t *t = nullptr)
{
  for(int i = 1; i < n; i++)
  {
    String k = a[i];
    nvs_type_t tv = t ? t[i] : NVS_TYPE_ANY;
    int j = i - 1;
    while(j >= 0 && a[j] > k)
    {
      a[j + 1] = a[j];
      if(t) t[j + 1] = t[j];
      j--;
    }
    a[j + 1] = k;
    if(t) t[j + 1] = tv;
  }
}

// Short tag for the namespaces DBFM itself writes, so system settings are
// not mixed in with firmware-owned keys.
static const char *nvsNsDesc(const String &ns)
{
  if(ns == "bootcfg") return "boot menu";
  if(ns == "wificfg") return "WiFi";
  if(ns == "webcfg") return "web auth";
  if(ns == "ghlist") return "GitHub";
  if(ns == "engcfg") return "engineering";
  if(ns == "rec") return "recovery";
  return "";
}

// ---------------------------------------------------------------------------
// Store tools (kept out of the namespace list)
// ---------------------------------------------------------------------------

static void nvsEraseStore(const NvsStore &s)
{
  if(!confirmDialog("ERASE STORE", s.label, "Erase every namespace?")) return;

  static String ns[NVS_MAX_NS];
  int n = engNvsNamespaces(s.part, ns, NVS_MAX_NS);
  nvs_handle_t h;
  for(int i = 0; i < n; i++)
  {
    if(nvs_open_from_partition(s.part, ns[i].c_str(), NVS_READWRITE, &h) == ESP_OK)
    {
      nvs_erase_all(h);
      nvs_commit(h);
      nvs_close(h);
    }
  }
  uiToast("Store erased");
}

static void nvsTools(const NvsStore &s)
{
  static const char *items[8];
  static const char *metas[8];
  int row = 0;
#if NVS_SHOW_HEX
  items[row] = "Hex dump";
  metas[row++] = "READ";
#endif
#if NVS_SHOW_BACKUP
  items[row] = "Backup image";
  metas[row++] = "SAVE";
  items[row] = "Restore image";
  metas[row++] = "LOAD";
#endif
#if NVS_SHOW_JSON
  items[row] = "Export JSON";
  metas[row++] = "SAVE";
  items[row] = "Import JSON";
  metas[row++] = "LOAD";
#endif
#if NVS_SHOW_RAWWRITE
  items[row] = "Raw write";
  metas[row++] = "RISK";
#endif
  items[row] = "Erase store";
  metas[row++] = "RISK";

  int sel = ghRunListEx("TOOLS", s.label, items, metas, row, -1, COL_WARN);
  if(sel < 0) return;

#if NVS_SHOW_HEX
  if(sel == 0) { nvsHexDump(s); return; }
  sel--;
#endif
#if NVS_SHOW_BACKUP
  if(sel == 0) { nvsBackup(s); return; }
  if(sel == 1) { nvsRestore(s); return; }
  sel -= 2;
#endif
#if NVS_SHOW_JSON
  if(sel == 0) { nvsJsonExport(s); return; }
  if(sel == 1) { nvsJsonImport(s); return; }
  sel -= 2;
#endif
#if NVS_SHOW_RAWWRITE
  if(sel == 0) { nvsRawWrite(s); return; }
  sel--;
#endif
  nvsEraseStore(s);
}

// ---------------------------------------------------------------------------
// Store screen
// ---------------------------------------------------------------------------

static void nvsStore(const NvsStore &s)
{
  bool env = s.addr != 0;
  if(env && !engNvsUseEnv(s.addr))
  {
    uiWarn("NVS open failed");
    engNvsRestoreEnv();
    return;
  }
  nvs_flash_init_partition(s.part);

  for(;;)
  {
    nvs_stats_t st;
    bool statsOk = nvs_get_stats(s.part, &st) == ESP_OK;

    static String ns[NVS_MAX_NS];
    static String meta[NVS_MAX_NS + 1];
    static const char *items[NVS_MAX_NS + 1];
    static const char *metas[NVS_MAX_NS + 1];

    int n = engNvsNamespaces(s.part, ns, NVS_MAX_NS);
    nvsSortNames(ns, n);

    int row = 0;
    items[row] = "Tools";
    metas[row++] = "HEX/JSON";
    for(int i = 0; i < n; i++)
    {
      static String keys[NVS_MAX_KEYS];
      static nvs_type_t types[NVS_MAX_KEYS];
      int kc = engNvsKeys(s.part, ns[i], keys, types, NVS_MAX_KEYS);
      String m = String(kc) + " keys";
      const char *d = nvsNsDesc(ns[i]);
      if(d && d[0])
      {
        m += " - ";
        m += d;
      }
      meta[i] = m;
      items[row] = ns[i].c_str();
      metas[row++] = meta[i].c_str();
    }

    char hint[96];
    const char *role = "";
    if(s.addr)
    {
      uint8_t e = desGetCurrentEnv();
      bool active = (s.addr == DES_SETTINGS_ENV0 && e == 0) ||
                    (s.addr == DES_SETTINGS_ENV1 && e == 1);
      role = active ? " (ACTIVE)" : " (PREVIOUS)";
    }
    if(statsOk)
      snprintf(hint, sizeof(hint), "%s%s  %u/%u", s.label, role,
               (unsigned)st.used_entries, (unsigned)st.total_entries);
    else
      snprintf(hint, sizeof(hint), "%s%s", s.label, role);

    static uint16_t accs[NVS_MAX_NS + 1];
    for(int i = 0; i < row; i++) accs[i] = (i == 0) ? COL_WARN : COL_GOLD;

    int sel = ghRunListAcc("NVS", hint, items, metas, row, accs);
    if(sel < 0)
    {
      if(env) engNvsRestoreEnv();
      return;
    }

    if(sel == 0) nvsTools(s);
    else nvsNamespace(s.part, ns[sel - 1]);
  }
}

// ---------------------------------------------------------------------------
// Entry point
// ---------------------------------------------------------------------------

static void nvsManager()
{
  static String labels[4];
  static String meta[4];
  static const char *items[4];
  static const char *metas[4];

  uint8_t env = desGetCurrentEnv();

  labels[0] = "DBFM system";
  meta[0] = "SYSTEM";
  char b0[24], b1[24];
  snprintf(b0, sizeof(b0), "App0  0x%06X", (unsigned)DES_SETTINGS_ENV0);
  snprintf(b1, sizeof(b1), "App1  0x%06X", (unsigned)DES_SETTINGS_ENV1);
  labels[1] = b0;
  meta[1] = "ENV0";
  labels[2] = b1;
  meta[2] = "ENV1";
  labels[3] = "System nvs";
  meta[3] = "0x009000";

  // The inactive environment holds the settings from before the last switch.
  if(env == 0) meta[1] += " (ACTIVE)";
  else if(env == 1) meta[1] += " (PREVIOUS)";
  if(env == 1) meta[2] += " (ACTIVE)";
  else if(env == 0) meta[2] += " (PREVIOUS)";

  for(int i = 0; i < 4; i++)
  {
    items[i] = labels[i].c_str();
    metas[i] = meta[i].c_str();
  }

  for(;;)
  {
    int sel = ghRunListEx("NVS", "Each firmware keeps its own settings",
                          items, metas, 4, -1, COL_GOLD);
    if(sel < 0) return;
    nvsStore(kNvsStores[sel]);
  }
}
