// SPDX-FileCopyrightText: 2025-2026 JIN (GNBD)
// SPDX-License-Identifier: MIT
// Part of ats-mini-recovery-theme. Included by the main .ino in this order.

// ---------------------------------------------------------------------------
// Web NVS API (used by the System tab)
//
// The device-side manager lives in 19_nvs.h; this file exposes the same
// stores over HTTP. App stores are opened by re-registering the settings
// partition for the duration of one request, then restored.
// ---------------------------------------------------------------------------

static const NvsStore *nvsWebPick(const String &id)
{
  if(id == "sys") return &kNvsStores[0];
  if(id == "env0") return &kNvsStores[1];
  if(id == "env1") return &kNvsStores[2];
  if(id == "sysnvs") return &kNvsStores[3];
  return nullptr;
}

static bool nvsWebOpen(const NvsStore &s)
{
  if(s.addr)
  {
    if(!engNvsUseEnv(s.addr)) { engNvsRestoreEnv(); return false; }
    if(nvs_flash_init_partition(s.part) != ESP_OK)
    {
      engNvsRestoreEnv();
      return false;
    }
    return true;
  }
  return nvs_flash_init_partition(s.part) == ESP_OK;
}

static void nvsWebClose(const NvsStore &s)
{
  if(s.addr) engNvsRestoreEnv();
}

static uint32_t nvsWebKeySize(const char *part, const String &ns,
                              const String &key, nvs_type_t t)
{
  switch(t)
  {
    case NVS_TYPE_U8:
    case NVS_TYPE_I8: return 1;
    case NVS_TYPE_U16:
    case NVS_TYPE_I16: return 2;
    case NVS_TYPE_U32:
    case NVS_TYPE_I32: return 4;
    case NVS_TYPE_U64:
    case NVS_TYPE_I64: return 8;
    default: break;
  }
  if(!prefs.begin(ns.c_str(), true, part)) return 0;
  size_t n = 0;
  if(t == NVS_TYPE_STR) n = prefs.getString(key.c_str(), "").length();
  else if(t == NVS_TYPE_BLOB) n = prefs.getBytesLength(key.c_str());
  prefs.end();
  return (uint32_t)n;
}

static void handleNvsNs()
{
  if(!webAuthed()) return;
  const NvsStore *s = nvsWebPick(server.arg("store"));
  if(!s || !nvsWebOpen(*s))
  {
    server.send(500, "application/json", "{\"ok\":false}");
    return;
  }

  nvs_stats_t st;
  bool ok = nvs_get_stats(s->part, &st) == ESP_OK;

  static String ns[NVS_MAX_NS];
  int n = engNvsNamespaces(s->part, ns, NVS_MAX_NS);
  nvsSortNames(ns, n);

  String out = "{\"ok\":true,\"stats\":{\"used\":";
  out += String(ok ? (unsigned)st.used_entries : 0);
  out += ",\"total\":";
  out += String(ok ? (unsigned)st.total_entries : 0);
  out += ",\"ns\":";
  out += String(ok ? (unsigned)st.namespace_count : 0);
  out += "},\"list\":[";
  for(int i = 0; i < n; i++)
  {
    static String keys[NVS_MAX_KEYS];
    static nvs_type_t types[NVS_MAX_KEYS];
    int kc = engNvsKeys(s->part, ns[i], keys, types, NVS_MAX_KEYS);
    if(i) out += ",";
    out += "{\"name\":\"" + jsonEsc(ns[i]) + "\",\"keys\":" + String(kc) + "}";
  }
  out += "]}";
  nvsWebClose(*s);
  server.send(200, "application/json", out);
}

static void handleNvsKeys()
{
  if(!webAuthed()) return;
  const NvsStore *s = nvsWebPick(server.arg("store"));
  String ns = server.arg("ns");
  if(!s || ns.length() == 0 || !nvsWebOpen(*s))
  {
    server.send(500, "application/json", "{\"ok\":false}");
    return;
  }

  static String keys[NVS_MAX_KEYS];
  static nvs_type_t types[NVS_MAX_KEYS];
  int n = engNvsKeys(s->part, ns, keys, types, NVS_MAX_KEYS);
  nvsSortNames(keys, n, types);

  String out = "{\"ok\":true,\"list\":[";
  for(int i = 0; i < n; i++)
  {
    if(i) out += ",";
    out += "{\"key\":\"" + jsonEsc(keys[i]) + "\",\"type\":\"";
    out += engNvsTypeName(types[i]);
    out += "\",\"size\":" + String(nvsWebKeySize(s->part, ns, keys[i], types[i]));
    out += ",\"value\":\"" + jsonEsc(engNvsValue(s->part, ns, keys[i], types[i])) + "\"}";
  }
  out += "]}";
  nvsWebClose(*s);
  server.send(200, "application/json", out);
}

static bool nvsWebPut(const char *part, const String &ns, const String &key,
                      const String &type, const String &value)
{
  if(!prefs.begin(ns.c_str(), false, part)) return false;
  bool ok = true;
  if(type == "str") prefs.putString(key.c_str(), value);
  else if(type == "u8") prefs.putUChar(key.c_str(), (uint8_t)value.toInt());
  else if(type == "i8") prefs.putChar(key.c_str(), (int8_t)value.toInt());
  else if(type == "u16") prefs.putUShort(key.c_str(), (uint16_t)value.toInt());
  else if(type == "i16") prefs.putShort(key.c_str(), (int16_t)value.toInt());
  else if(type == "u32") prefs.putUInt(key.c_str(), (uint32_t)value.toInt());
  else if(type == "i32") prefs.putInt(key.c_str(), (int)value.toInt());
  else if(type == "u64") prefs.putULong64(key.c_str(), (uint64_t)value.toInt());
  else if(type == "i64") prefs.putLong64(key.c_str(), (int64_t)value.toInt());
  else ok = false;
  prefs.end();
  return ok;
}

static void handleNvsSet()
{
  if(!webAuthed()) return;
  if(gFlashBusy || uploadBusy())
  {
    server.send(409, "application/json", "{\"ok\":false,\"err\":\"busy\"}");
    return;
  }
  const NvsStore *s = nvsWebPick(server.arg("store"));
  String ns = server.arg("ns");
  String key = server.arg("key");
  String type = server.arg("type");
  String value = server.arg("value");
  if(!s || ns.length() == 0 || key.length() == 0 || !nvsWebOpen(*s))
  {
    server.send(400, "application/json", "{\"ok\":false}");
    return;
  }
  bool ok = nvsWebPut(s->part, ns, key, type, value);
  nvsWebClose(*s);
  server.send(ok ? 200 : 400, "application/json",
              ok ? "{\"ok\":true}" : "{\"ok\":false}");
}

static void handleNvsDel()
{
  if(!webAuthed()) return;
  if(gFlashBusy || uploadBusy())
  {
    server.send(409, "application/json", "{\"ok\":false,\"err\":\"busy\"}");
    return;
  }
  const NvsStore *s = nvsWebPick(server.arg("store"));
  String ns = server.arg("ns");
  String key = server.arg("key");
  if(!s || ns.length() == 0 || key.length() == 0 || !nvsWebOpen(*s))
  {
    server.send(400, "application/json", "{\"ok\":false}");
    return;
  }
  if(prefs.begin(ns.c_str(), false, s->part))
  {
    prefs.remove(key.c_str());
    prefs.end();
  }
  nvsWebClose(*s);
  server.send(200, "application/json", "{\"ok\":true}");
}

static void handleNvsErase()
{
  if(!webAuthed()) return;
  if(gFlashBusy || uploadBusy())
  {
    server.send(409, "application/json", "{\"ok\":false,\"err\":\"busy\"}");
    return;
  }
  const NvsStore *s = nvsWebPick(server.arg("store"));
  String ns = server.arg("ns");
  bool all = server.hasArg("all") && server.arg("all") == "1";
  if(!s || !nvsWebOpen(*s))
  {
    server.send(400, "application/json", "{\"ok\":false}");
    return;
  }

  static String names[NVS_MAX_NS];
  int n = engNvsNamespaces(s->part, names, NVS_MAX_NS);
  nvs_handle_t h;
  if(all)
  {
    for(int i = 0; i < n; i++)
    {
      if(nvs_open_from_partition(s->part, names[i].c_str(), NVS_READWRITE, &h) == ESP_OK)
      {
        nvs_erase_all(h);
        nvs_commit(h);
        nvs_close(h);
      }
    }
  }
  else if(ns.length() &&
          nvs_open_from_partition(s->part, ns.c_str(), NVS_READWRITE, &h) == ESP_OK)
  {
    nvs_erase_all(h);
    nvs_commit(h);
    nvs_close(h);
  }
  nvsWebClose(*s);
  server.send(200, "application/json", "{\"ok\":true}");
}

static void handleNvsBackup()
{
  if(!webAuthed()) return;
  const NvsStore *s = nvsWebPick(server.arg("store"));
  esp_partition_t view;
  if(!s || !nvsPartView(*s, view))
  {
    server.send(400, "text/plain", "bad store");
    return;
  }

  String fn = "nvs_" + nvsTag(*s) + ".bin";
  server.sendHeader("Content-Disposition", "attachment; filename=\"" + fn + "\"");
  server.setContentLength(view.size);
  server.send(200, "application/octet-stream", "");

  uint8_t buf[512];
  for(uint32_t off = 0; off < view.size; off += sizeof(buf))
  {
    uint32_t n = view.size - off;
    if(n > sizeof(buf)) n = sizeof(buf);
    if(esp_partition_read(&view, off, buf, n) != ESP_OK) break;
    server.sendContent((const char *)buf, n);
  }
}

static void handleNvsJson()
{
  if(!webAuthed()) return;
  const NvsStore *s = nvsWebPick(server.arg("store"));
  if(!s || !nvsWebOpen(*s))
  {
    server.send(400, "application/json", "{\"ok\":false}");
    return;
  }

  static String names[NVS_MAX_NS];
  static String keys[NVS_MAX_KEYS];
  static nvs_type_t types[NVS_MAX_KEYS];

  int n = engNvsNamespaces(s->part, names, NVS_MAX_NS);
  String out = "{\"store\":\"" + jsonEsc(s->label) + "\",\"namespaces\":{";
  for(int i = 0; i < n; i++)
  {
    if(i) out += ",";
    out += "\"" + jsonEsc(names[i]) + "\":{";
    int k = engNvsKeys(s->part, names[i], keys, types, NVS_MAX_KEYS);
    for(int j = 0; j < k; j++)
    {
      if(j) out += ",";
      out += "\"" + jsonEsc(keys[j]) + "\":{\"type\":\"";
      out += engNvsTypeName(types[j]);
      out += "\",\"value\":\"";
      out += jsonEsc(engNvsValue(s->part, names[i], keys[j], types[j]));
      out += "\"}";
    }
    out += "}";
  }
  out += "}}";
  nvsWebClose(*s);

  String fn = "nvs_" + nvsTag(*s) + ".json";
  server.sendHeader("Content-Disposition", "attachment; filename=\"" + fn + "\"");
  server.send(200, "application/json", out);
}

static void handleNvsImport()
{
  if(!webAuthed()) return;
  if(gFlashBusy || uploadBusy())
  {
    server.send(409, "application/json", "{\"ok\":false,\"err\":\"busy\"}");
    return;
  }
  const NvsStore *s = nvsWebPick(server.arg("store"));
  if(!s || !nvsWebOpen(*s))
  {
    server.send(400, "application/json", "{\"ok\":false}");
    return;
  }

  String path = "/nvs_" + nvsTag(*s) + ".json";
  File f = LittleFS.open(path, "r");
  if(!f)
  {
    nvsWebClose(*s);
    server.send(404, "application/json", "{\"ok\":false}");
    return;
  }
  String body = f.readString();
  f.close();

  cJSON *root = cJSON_Parse(body.c_str());
  cJSON *namespaces = root ? cJSON_GetObjectItem(root, "namespaces") : nullptr;
  bool ok = cJSON_IsObject(namespaces);
  if(ok)
  {
    cJSON *ns = nullptr;
    cJSON_ArrayForEach(ns, namespaces)
    {
      if(!cJSON_IsObject(ns)) continue;
      cJSON *kv = nullptr;
      cJSON_ArrayForEach(kv, ns)
      {
        cJSON *tv = cJSON_GetObjectItem(kv, "type");
        cJSON *vv = cJSON_GetObjectItem(kv, "value");
        if(!cJSON_IsString(tv) || !cJSON_IsString(vv)) continue;
        nvsWebPut(s->part, String(ns->string), String(kv->string),
                  String(tv->valuestring), String(vv->valuestring));
      }
    }
  }
  if(root) cJSON_Delete(root);
  nvsWebClose(*s);
  server.send(ok ? 200 : 400, "application/json",
              ok ? "{\"ok\":true}" : "{\"ok\":false}");
}

static void handleNvsRestore()
{
  if(!webAuthed()) return;
  if(gFlashBusy || uploadBusy())
  {
    server.send(409, "application/json", "{\"ok\":false,\"err\":\"busy\"}");
    return;
  }
  const NvsStore *s = nvsWebPick(server.arg("store"));
  esp_partition_t view;
  if(!s || !nvsPartView(*s, view))
  {
    server.send(400, "application/json", "{\"ok\":false}");
    return;
  }

  String path = "/nvs_" + nvsTag(*s) + ".bin";
  File f = LittleFS.open(path, "r");
  if(!f)
  {
    server.send(404, "application/json", "{\"ok\":false}");
    return;
  }

  bool ok = esp_partition_erase_range(&view, 0, view.size) == ESP_OK;
  uint8_t buf[512];
  uint32_t off = 0;
  while(ok && f.available())
  {
    size_t n = f.read(buf, sizeof(buf));
    if(!n) break;
    if(esp_partition_write(&view, off, buf, n) != ESP_OK) ok = false;
    off += n;
  }
  f.close();
  server.send(ok ? 200 : 500, "application/json",
              ok ? "{\"ok\":true}" : "{\"ok\":false}");
}

static void handleNvsHex()
{
  if(!webAuthed()) return;
  const NvsStore *s = nvsWebPick(server.arg("store"));
  esp_partition_t view;
  if(!s || !nvsPartView(*s, view))
  {
    server.send(400, "text/plain", "bad store");
    return;
  }

  uint32_t off = server.hasArg("off") ? strtoul(server.arg("off").c_str(), nullptr, 16) : 0;
  if(off >= view.size) off = 0;
  uint32_t len = 256;
  if(off + len > view.size) len = view.size - off;

  uint8_t buf[256];
  if(esp_partition_read(&view, off, buf, len) != ESP_OK) len = 0;

  String out;
  for(uint32_t i = 0; i < len; i += 16)
  {
    char line[80];
    int p = snprintf(line, sizeof(line), "%06X  ", (unsigned)(off + i));
    for(uint32_t j = 0; j < 16 && i + j < len; j++)
      p += snprintf(line + p, sizeof(line) - p, "%02X ", buf[i + j]);
    out += line;
    out += "\n";
  }
  server.send(200, "text/plain", out);
}

static void nvsWebBegin()
{
  server.on("/nvs/ns", HTTP_GET, handleNvsNs);
  server.on("/nvs/keys", HTTP_GET, handleNvsKeys);
  server.on("/nvs/set", HTTP_GET, handleNvsSet);
  server.on("/nvs/del", HTTP_GET, handleNvsDel);
  server.on("/nvs/erase", HTTP_GET, handleNvsErase);
  server.on("/nvs/backup", HTTP_GET, handleNvsBackup);
  server.on("/nvs/json", HTTP_GET, handleNvsJson);
  server.on("/nvs/import", HTTP_GET, handleNvsImport);
  server.on("/nvs/restore", HTTP_GET, handleNvsRestore);
  server.on("/nvs/hex", HTTP_GET, handleNvsHex);
}
