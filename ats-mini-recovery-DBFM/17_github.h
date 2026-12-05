// ---------------------------------------------------------------------------
// GitHub firmware hub (4.3.8)
//
// Link-only by design: the device lists releases published on GitHub and
// downloads the chosen .bin straight from GitHub's own release CDN. Nothing
// is mirrored or re-hosted here, so every binary stays under its author's
// licence and terms. The repository list itself comes from our server and is
// cached in NVS as the offline fallback.
//
// Releases come from the Atom feed and the expanded-assets fragment of each
// release page, not from the REST API: the API allows 60 requests per hour
// per address and would run out during one visit. The one exception is the
// repository search (its own 10/min search limit, one call per search).
// Only the boot-menu Update Check still uses the API, one call per check.
//
// Flow: repository list -> release list -> .bin list -> confirm -> download
// -> verify -> flash. Each level backs out one step; the repository list
// leaves the hub and returns to the OTA source list.
// ---------------------------------------------------------------------------

#include <cJSON.h>

#define GH_MAX_REPOS   32
#define GH_MAX_REL      8
#define GH_MAX_ASSETS   6
#define GH_MAX_SEARCH   8

// Repository search is hidden for now; flip to 1 to bring the row back.
#define GH_SHOW_SEARCH 0

// One release (tag + date) from the Atom feed, and the .bin assets of the
// release the user actually opened. Static because both lists are shared by
// every screen of the hub and must not be rebuilt on each redraw.
struct GhRelease
{
  String tag;
  String date;
};

struct GhAsset
{
  String name;
  String url;
  int size;                       // parsed from the page, 0 when unknown
};

static int gGhRelCount = 0;
static GhRelease gGhRel[GH_MAX_REL];
static int gGhAssetCount = 0;
static GhAsset gGhAsset[GH_MAX_ASSETS];

// Last status of the one remaining API call (the Update Check), so a spent
// rate limit is reported as itself instead of "no releases".
static int gGhApiStatus = 0;
static String gGhApiReset;        // "HH:MM" when GitHub sent a reset time

static int gGhWebCode = 0;        // status of the last non-API fetch

// ---------------------------------------------------------------------------
// Repository list
// ---------------------------------------------------------------------------

// One line of github_url.txt: https://github.com/owner/repo. Trailing slash,
// query and fragment are stripped; anything that is not a plain repository
// URL is ignored.
static bool ghParseRepoLine(String line, String &path)
{
  line.trim();
  int q = line.indexOf('?');
  if(q > 0) line = line.substring(0, q);
  int h = line.indexOf('#');
  if(h > 0) line = line.substring(0, h);
  while(line.endsWith("/")) line.remove(line.length() - 1);

  String p = line;
  if(p.startsWith("https://")) p = p.substring(8);
  else if(p.startsWith("http://")) p = p.substring(7);
  else return false;
  if(p.startsWith("www.")) p = p.substring(4);
  if(!p.startsWith("github.com/")) return false;
  p = p.substring(11);                       // strlen("github.com/")

  int slash = p.indexOf('/');
  if(slash <= 0) return false;
  String owner = p.substring(0, slash);
  String repo = p.substring(slash + 1);
  if(owner.length() == 0 || repo.length() == 0) return false;
  if(repo.indexOf('/') >= 0) return false;   // deeper path: not a repository
  path = owner + "/" + repo;
  return true;
}

static void ghAppendRepos(const String &text, String *repos, int maxCount, int &n)
{
  int start = 0;
  while(start < (int)text.length() && n < maxCount)
  {
    int nl = text.indexOf('\n', start);
    String line = (nl < 0) ? text.substring(start) : text.substring(start, nl);
    start = (nl < 0) ? text.length() : nl + 1;

    String path;
    if(!ghParseRepoLine(line, path)) continue;
    bool dup = false;
    for(int i = 0; i < n; i++)
      if(repos[i] == path) { dup = true; break; }
    if(!dup) repos[n++] = path;
  }
}

static String ghCacheRead()
{
  if(!prefs.begin("ghlist", true, STORAGE_PARTITION)) return "";
  String v = prefs.getString("list", "");
  prefs.end();
  return v;
}

// Only written when the list actually changed: the hub may be opened many
// times per charge and NVS wear counts.
static void ghCacheWrite(const String &body)
{
  if(ghCacheRead() == body) return;
  if(!prefs.begin("ghlist", false, STORAGE_PARTITION)) return;
  prefs.putString("list", body);
  prefs.end();
}

// Server copy first, then the last good list from NVS, then the compiled
// default, so the hub still opens with no network at all.
static int ghLoadRepos(String *repos, int maxCount)
{
  int n = 0;

  if(WiFi.status() == WL_CONNECTED && REMOTE_GITHUB_URL_TXT[0])
  {
    String body;
    if(fetchTextUrl(REMOTE_GITHUB_URL_TXT, body))
    {
      ghAppendRepos(body, repos, maxCount, n);
      if(n) ghCacheWrite(body);
    }
  }

  if(n == 0)
  {
    String cached = ghCacheRead();
    if(cached.length()) ghAppendRepos(cached, repos, maxCount, n);
  }

  if(n == 0)
  {
    const int defCount = sizeof(DEFAULT_GITHUB_REPOS) / sizeof(DEFAULT_GITHUB_REPOS[0]);
    for(int i = 0; i < defCount && n < maxCount; i++)
      repos[n++] = DEFAULT_GITHUB_REPOS[i];
  }
  return n;
}

// ---------------------------------------------------------------------------
// Repository search (hidden while GH_SHOW_SEARCH is 0)
// ---------------------------------------------------------------------------

#if GH_SHOW_SEARCH
static int gGhHitCount = 0;
static String gGhHit[GH_MAX_SEARCH];
static int gGhSearchStatus = 0;

// Accepts a bare "owner/repo" as well as a github.com URL.
static bool ghParseRepoPath(const String &raw, String &path)
{
  String line = raw;
  line.trim();
  if(line.indexOf("://") >= 0) return ghParseRepoLine(line, path);
  if(line.startsWith("www.")) line = line.substring(4);
  if(line.startsWith("github.com/"))
    return ghParseRepoLine("https://" + line, path);

  int slash = line.indexOf('/');
  if(slash <= 0 || slash >= (int)line.length() - 1) return false;
  if(line.indexOf('/', slash + 1) >= 0) return false;
  for(int i = 0; i < (int)line.length(); i++)
  {
    char c = line[i];
    if(c == '/' || c == '-' || c == '_' || c == '.' ||
       isalnum((unsigned char)c)) continue;
    return false;
  }
  path = line;
  return true;
}

static String ghUrlEncode(const String &s)
{
  String out;
  char buf[4];
  for(int i = 0; i < (int)s.length(); i++)
  {
    unsigned char c = (unsigned char)s[i];
    if(isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += (char)c;
    else if(c == ' ') out += '+';
    else
    {
      snprintf(buf, sizeof(buf), "%02X", c);
      out += '%';
      out += buf;
    }
  }
  return out;
}

// One search call. The unauthenticated limit is 10 per minute, far above what
// a manual visit spends; 403/429 is reported as the limit, not as "no hits".
static bool ghSearchRepos(const String &query)
{
  gGhHitCount = 0;
  gGhSearchStatus = 0;
  String url = "https://api.github.com/search/repositories?per_page=8&q=" +
               ghUrlEncode(query);

  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(8000);
  if(!http.begin(url)) return false;
  http.addHeader("User-Agent", "ats-mini-dbfm");
  http.addHeader("Accept", "application/vnd.github+json");
  int code = http.GET();
  gGhSearchStatus = code;
  String body = (code == HTTP_CODE_OK) ? http.getString() : String();
  http.end();
  if(body.length() == 0) return false;

  cJSON *root = cJSON_Parse(body.c_str());
  if(!root) return false;
  cJSON *items = cJSON_GetObjectItem(root, "items");
  if(cJSON_IsArray(items))
  {
    cJSON *it = nullptr;
    cJSON_ArrayForEach(it, items)
    {
      if(gGhHitCount >= GH_MAX_SEARCH) break;
      cJSON *fn = cJSON_GetObjectItem(it, "full_name");
      if(!cJSON_IsString(fn) || !fn->valuestring || !fn->valuestring[0]) continue;
      gGhHit[gGhHitCount++] = fn->valuestring;
    }
  }
  cJSON_Delete(root);
  return gGhHitCount > 0;
}
#endif  // GH_SHOW_SEARCH

// ---------------------------------------------------------------------------
// Releases — web endpoints, not the API
//
// The unauthenticated REST API allows 60 requests per hour per address and
// the hub spends that in minutes, so the release list comes from the Atom
// feed and a release's .bin assets from the expanded-assets fragment of its
// page. Neither is rate limited. Drafts are not in the feed and a release
// with no .bin asset is skipped when its assets are read.
// ---------------------------------------------------------------------------

// GitHub escapes names and titles in both formats.
static String ghUnescape(String s)
{
  s.replace("&amp;", "&");
  s.replace("&lt;", "<");
  s.replace("&gt;", ">");
  s.replace("&quot;", "\"");
  s.replace("&#39;", "'");
  return s;
}

// "19.5 KB" -> bytes. Returns 0 when the text is not a size.
static int ghParseSize(const String &raw)
{
  String s = raw;
  s.trim();
  int i = 0;
  while(i < (int)s.length() &&
        (isDigit(s[i]) || s[i] == '.' || s[i] == ' '))
    i++;
  double v = s.substring(0, i).toDouble();
  String unit = s.substring(i);
  unit.trim();
  unit.toUpperCase();
  if(unit.startsWith("G")) v *= 1073741824.0;
  else if(unit.startsWith("M")) v *= 1048576.0;
  else if(unit.startsWith("K")) v *= 1024.0;
  else if(unit.length() && !unit.startsWith("B")) return 0;
  return (int)(v + 0.5);
}

// Newest releases of one repository from releases.atom: tag from the
// alternate link, date from <updated>. Drafts never appear in the feed.
static bool ghParseAtom(const String &body)
{
  gGhRelCount = 0;
  int pos = 0;
  while(gGhRelCount < GH_MAX_REL)
  {
    int from = body.indexOf("<entry>", pos);
    if(from < 0) break;
    int to = body.indexOf("</entry>", from);
    if(to < 0) break;
    String entry = body.substring(from, to);
    pos = to + 8;

    String tag;
    int link = entry.indexOf("releases/tag/");
    if(link >= 0)
    {
      int start = link + 13;
      int end = entry.indexOf('"', start);
      if(end > start) tag = entry.substring(start, end);
    }
    if(tag.length() == 0) continue;

    String date;
    int upd = entry.indexOf("<updated>");
    if(upd >= 0)
    {
      int start = upd + 9;
      int end = entry.indexOf('<', start);
      if(end - start >= 10) date = entry.substring(start, start + 10);
    }

    gGhRel[gGhRelCount].tag = ghUnescape(tag);
    gGhRel[gGhRelCount].date = date;
    gGhRelCount++;
  }
  return gGhRelCount > 0;
}

// Fetches the release list of one repository from its Atom feed.
static bool ghFetchReleases(const String &repoPath)
{
  gGhRelCount = 0;
  gGhAssetCount = 0;
  String url = "https://github.com/" + repoPath + "/releases.atom";

  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(8000);
  if(!http.begin(url)) return false;
  http.addHeader("User-Agent", "ats-mini-dbfm");
  int code = http.GET();
  String body = (code == HTTP_CODE_OK) ? http.getString() : String();
  http.end();
  gGhWebCode = code;

  if(body.length() == 0) return false;
  return ghParseAtom(body);
}

// The .bin assets of one release, read from the expanded-assets fragment of
// its page: name, download URL and size, in the order the page lists them.
static bool ghFetchAssets(const String &repoPath, const String &tag)
{
  gGhAssetCount = 0;
  String url = "https://github.com/" + repoPath + "/releases/expanded_assets/" +
               tag;

  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(8000);
  if(!http.begin(url)) return false;
  http.addHeader("User-Agent", "ats-mini-dbfm");
  int code = http.GET();
  String body = (code == HTTP_CODE_OK) ? http.getString() : String();
  http.end();
  gGhWebCode = code;
  if(body.length() == 0) return false;

  int pos = 0;
  while(gGhAssetCount < GH_MAX_ASSETS)
  {
    int from = body.indexOf("releases/download/", pos);
    if(from < 0) break;
    // The href starts before the path; the path ends at the closing quote.
    int href = body.lastIndexOf("href=\"", from);
    int start = (href >= 0) ? href + 6 : from;
    int end = body.indexOf('"', from);
    if(end <= start) break;
    String path = body.substring(start, end);
    pos = end;

    int slash = path.lastIndexOf('/');
    String name = (slash >= 0) ? path.substring(slash + 1) : path;
    if(!name.endsWith(".bin")) continue;      // zips and checksums are skipped

    // Size sits in the sibling span after the digest: take the text of the
    // first tag that opens after the link, not its class attribute.
    int size = 0;
    int sFrom = body.indexOf("text-right", end);
    if(sFrom > 0)
    {
      int gt = body.indexOf('>', sFrom);
      int lt = (gt > 0) ? body.indexOf('<', gt + 1) : -1;
      if(lt > gt) size = ghParseSize(body.substring(gt + 1, lt));
    }

    gGhAsset[gGhAssetCount].name = ghUnescape(name);
    gGhAsset[gGhAssetCount].url =
      path.startsWith("http") ? path : "https://github.com" + path;
    gGhAsset[gGhAssetCount].size = size;
    gGhAssetCount++;
  }
  return gGhAssetCount > 0;
}

// Newest non-prerelease tag of one repository, for the boot-menu Update
// Check. This stays on /releases/latest because only the API knows which
// release GitHub marks as the latest one.
static bool ghFetchLatest(const String &repoPath, String &tag)
{
  String url = "https://api.github.com/repos/" + repoPath + "/releases/latest";

  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(3000);                     // the check must stay short
  if(!http.begin(url)) return false;
  http.addHeader("User-Agent", "ats-mini-dbfm");
  http.addHeader("Accept", "application/vnd.github+json");
  const char *keys[] = {"X-RateLimit-Remaining", "X-RateLimit-Reset"};
  http.collectHeaders(keys, 2);
  int code = http.GET();
  gGhApiStatus = code;

  // A spent hour is reported as itself, not as "check failed".
  gGhApiReset = "";
  if(code == 403 || code == 429)
  {
    long reset = http.header("X-RateLimit-Reset").toInt();
    if(reset > 0)
    {
      time_t rt = (time_t)reset;
      struct tm tmv;
      if(localtime_r(&rt, &tmv))
      {
        char hb[8];
        snprintf(hb, sizeof(hb), "%02d:%02d", tmv.tm_hour, tmv.tm_min);
        gGhApiReset = hb;
      }
    }
  }

  String body = (code == HTTP_CODE_OK) ? http.getString() : String();
  http.end();
  if(!body.length()) return false;

  cJSON *root = cJSON_Parse(body.c_str());
  if(!root) return false;
  cJSON *t = cJSON_GetObjectItem(root, "tag_name");
  bool ok = cJSON_IsString(t) && t->valuestring && t->valuestring[0];
  if(ok) tag = t->valuestring;
  cJSON_Delete(root);
  return ok;
}

// ---------------------------------------------------------------------------
// Screens
// ---------------------------------------------------------------------------

static void ghDrawRow(const char *item, const char *meta, int row,
                      bool focused, bool failed, int scrollX, uint16_t acc)
{
  int y = 48 + row * 25;
  uint16_t a = failed ? COL_WARN : acc;
  uint16_t bg = (focused && !failed) ? COL_HL : COL_PANEL;

  gSprite.fillRoundRect(8, y, 304, 23, 6, bg);
  gSprite.drawRoundRect(8, y, 304, 23, 6, (focused || failed) ? a : COL_LINE);
  gSprite.fillRoundRect(10, y + 4, 4, 15, 2, failed ? COL_WARN : (focused ? a : shade16(a, -10)));

  int metaW = meta ? gSprite.textWidth(meta, FONT_TINY) + 10 : 0;
  gSprite.setTextColor(failed ? COL_WARN : (focused ? a : COL_TEXT), bg);
  gSprite.setTextDatum(TL_DATUM);
  gSprite.setClipRect(18, y, 304 - 18 - metaW, 23);
  gSprite.drawString(item, 24 - scrollX, y + 3, FONT_SMALL);
  gSprite.clearClipRect();

  if(meta)
  {
    gSprite.setTextDatum(TR_DATUM);
    gSprite.setTextColor(failed ? COL_WARN : (focused ? a : COL_MUTED), bg);
    gSprite.drawString(meta, 306, y + 6, FONT_TINY);
    gSprite.setTextDatum(TL_DATUM);
  }
}

// `metas` (optional) is right-aligned per row: release date, asset size, or a
// SEARCH tag on the first repository row. `acc` colours the level: repository
// list teal, release list gold, .bin list green.
static void ghDrawList(const char *title, const char *hint,
                       const char **items, const char **metas, int count,
                       int selected, int failIdx, uint16_t acc,
                       const uint16_t *rowAcc = nullptr)
{
  gSprite.fillScreen(COL_BG);
  drawHeader(title);

  gSprite.setTextColor(COL_MUTED, COL_BG);
  gSprite.drawString(hint, 8, 28, FONT_SMALL);

  int page = selected / FILE_PAGE_SIZE;
  int start = page * FILE_PAGE_SIZE;
  int end = start + FILE_PAGE_SIZE;
  if(end > count) end = count;
  for(int i = start; i < end; i++)
  {
    const char *meta = (i == failIdx) ? "FAILED" : (metas ? metas[i] : nullptr);
    uint16_t a = rowAcc ? rowAcc[i] : acc;
    ghDrawRow(items[i], meta, i - start, i == selected, i == failIdx, 0, a);
  }

  // Thin scrollbar on the right edge, like the repository cards.
  if(count > FILE_PAGE_SIZE)
  {
    const int tx = 314, tw = 3, ty = 48;
    const int th = FILE_PAGE_SIZE * 25 - 2;
    int pages = (count + FILE_PAGE_SIZE - 1) / FILE_PAGE_SIZE;
    gSprite.fillRoundRect(tx, ty, tw, th, 1, COL_TRACK);
    int thumbH = th / pages;
    if(thumbH < 14) thumbH = 14;
    int span = th - thumbH;
    int pageMax = pages - 1;
    int thumbY = ty + (pageMax > 0 ? span * page / pageMax : 0);
    gSprite.fillRoundRect(tx, thumbY, tw, thumbH, 1, acc);
  }

  char pageBuf[48] = "";
  if(count > FILE_PAGE_SIZE)
  {
    int pages = (count + FILE_PAGE_SIZE - 1) / FILE_PAGE_SIZE;
    snprintf(pageBuf, sizeof(pageBuf), "%d/%d  %d items", page + 1, pages, count);
  }
  else if(count > 1)
  {
    snprintf(pageBuf, sizeof(pageBuf), "%d items", count);
  }
  uiHintBar(pageBuf, "CLICK=OPEN  HOLD=BACK");
  gSprite.pushSprite(0, 0);
}

static int ghRunListCore(const char *title, const char *hint,
                         const char **items, const char **metas, int count,
                         int failIdx, uint16_t acc, const uint16_t *rowAcc)
{
  if(count <= 0) return -1;

  int selected = 0;
  ghDrawList(title, hint, items, metas, count, selected, failIdx, acc, rowAcc);

  // Marquee for a focused row wider than its box, as in runChoice().
  int32_t scroll = 0;
  int32_t step = 1;
  uint32_t scrollAt = millis();

  while(true)
  {
    int8_t d = readEncoder();
    if(d)
    {
      selected = (selected + d) % count;
      if(selected < 0) selected += count;
      scroll = 0;
      scrollAt = millis();
      ghDrawList(title, hint, items, metas, count, selected, failIdx, acc, rowAcc);
    }

    const char *meta = (selected == failIdx) ? "FAILED"
                       : (metas ? metas[selected] : nullptr);
    int metaW = meta ? gSprite.textWidth(meta, FONT_TINY) + 10 : 0;
    int32_t width = gSprite.textWidth(items[selected], FONT_SMALL);
    if(width > 304 - 18 - metaW && millis() - scrollAt >= 250)
    {
      scrollAt = millis();
      if(scroll == 0)
      {
        step = (width + 45) / 40;
        if(step < 1) step = 1;
      }
      scroll += step;
      if(scroll > width + 5) scroll = 0;
      int page = selected / FILE_PAGE_SIZE;
      uint16_t a = rowAcc ? rowAcc[selected] : acc;
      ghDrawRow(items[selected], meta, selected - page * FILE_PAGE_SIZE,
                true, selected == failIdx, scroll, a);
      gSprite.pushSprite(0, 0);
    }

    BtnEvent ev = readButtonEvent();
    if(ev == BTN_CLICK) return selected;
    if(ev == BTN_HOLD) return -1;
    delay(10);
  }
}

// Like runChoice(), but without its 15 item cap (the repository list is
// longer) and with one row that can be marked as failed in red.
static int ghRunListEx(const char *title, const char *hint,
                       const char **items, const char **metas, int count,
                       int failIdx = -1, uint16_t acc = COL_ACC)
{
  return ghRunListCore(title, hint, items, metas, count, failIdx, acc, nullptr);
}

// Same list with a colour per row (NVS keys vs tools).
static int ghRunListAcc(const char *title, const char *hint,
                        const char **items, const char **metas, int count,
                        const uint16_t *rowAcc)
{
  return ghRunListCore(title, hint, items, metas, count, -1,
                       rowAcc ? rowAcc[0] : COL_ACC, rowAcc);
}

// Plain list without the metadata column, kept for the engineering screens.
static int ghRunList(const char *title, const char *hint,
                     const char **items, int count, int failIdx = -1)
{
  return ghRunListEx(title, hint, items, nullptr, count, failIdx, COL_ACC);
}

// Full-screen notice; either button dismisses it.
static void ghMessage(const char *title, const char *line1,
                      const char *line2 = nullptr)
{
  gSprite.fillScreen(COL_BG);
  uiDotGrid();
  drawHeader(title);

  gSprite.setTextColor(COL_TEXT, COL_BG);
  gSprite.drawString(line1, 8, 64, FONT_SMALL);
  if(line2)
  {
    gSprite.setTextColor(COL_MUTED, COL_BG);
    gSprite.drawString(line2, 8, 86, FONT_SMALL);
  }

  uiHintBar("", "CLICK or HOLD=BACK");
  gSprite.pushSprite(0, 0);
  while(readButtonEvent() == BTN_NONE) delay(10);
}

// Consent screen shown before the hub opens. "No" is the default, so a stray
// press never accepts anything.
static void ghDrawDisclaimer(bool go)
{
  gSprite.fillScreen(COL_BG);
  uiDotGrid();
  drawHeader("GITHUB");

  gSprite.fillRoundRect(8, 10, 304, 150, 10, COL_PANEL);
  gSprite.drawRoundRect(8, 10, 304, 150, 10, COL_ACC);
  gSprite.setTextDatum(TC_DATUM);
  gSprite.setTextColor(COL_ACC, COL_PANEL);
  gSprite.drawString("Download from GitHub", 160, 18, FONT_LARGE);
  gSprite.fillRect(20, 44, 280, 1, COL_LINE);

  static const char *lines[] = {
    "Firmware comes straight from",
    "GitHub release pages. Nothing",
    "is re-hosted here. Third-party",
    "firmware is not official; some",
    "repos may not be downloadable.",
    "Flash at your own risk."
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
    uint16_t acc = (i == 0) ? COL_ACC : COL_OK;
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

static bool ghDisclaimer()
{
  bool go = false;
  ghDrawDisclaimer(go);
  for(;;)
  {
    int8_t d = readEncoder();
    if(d)
    {
      go = !go;
      ghDrawDisclaimer(go);
    }
    BtnEvent ev = readButtonEvent();
    if(ev == BTN_CLICK) return go;
    if(ev == BTN_HOLD) return false;
    delay(10);
  }
}

#if GH_SHOW_SEARCH
// Search screen: text input -> REST search -> result list. A bare
// "owner/repo" is accepted directly without a network call. Returns true with
// `out` set to the chosen repository.
static bool ghRunSearch(String &out)
{
  String query;
  if(!runTextInput("SEARCH GITHUB", "", query, nullptr, false)) return false;

  String direct;
  if(ghParseRepoPath(query, direct))
  {
    out = direct;
    return true;
  }

  if(WiFi.status() != WL_CONNECTED)
  {
    ghMessage("GITHUB", "WiFi not connected", "Settings > Network");
    return false;
  }

  showNetworkWait("Searching GitHub");
  waitAnimStart();
  bool got = ghSearchRepos(query);
  waitAnimStop();

  if(!got)
  {
    if(gGhSearchStatus == 403 || gGhSearchStatus == 429)
      ghMessage("GITHUB", "Search limit reached", "try again in a minute");
    else if(gGhSearchStatus == 422)
      ghMessage("GITHUB", "Invalid search", query.c_str());
    else
      ghMessage("GITHUB", "No repositories found", query.c_str());
    return false;
  }

  static String hitLabels[GH_MAX_SEARCH];
  static const char *hitPick[GH_MAX_SEARCH];
  for(int i = 0; i < gGhHitCount; i++)
  {
    hitLabels[i] = gGhHit[i];
    hitPick[i] = hitLabels[i].c_str();
  }

  String hint = "Results for \"";
  hint += query;
  hint += "\":";
  int sel = ghRunListEx("GITHUB", hint.c_str(), hitPick, nullptr, gGhHitCount);
  if(sel < 0) return false;
  out = gGhHit[sel];
  return true;
}
#endif  // GH_SHOW_SEARCH

// ---------------------------------------------------------------------------
// Repository cards: stars, last release age, release count, latest tag
// ---------------------------------------------------------------------------

#define GH_REPO_PAGE 3
#define GH_REPO_ROW_H 36
#define GH_REPO_TOP 24
#define GH_ROW_W 296

struct GhRepoInfo
{
  String name;                 // repository this entry belongs to
  bool tried = false;
  int releases = -1;
  String tag;
  String date;                 // YYYY-MM-DD of the latest release
};

static GhRepoInfo gRepoInfo[GH_MAX_REPOS + 1];

// Small NVS cache so a repository's details survive a reboot.
static uint32_t ghRepoKey(const String &repo)
{
  uint32_t h = 2166136261u;    // FNV-1a
  for(size_t i = 0; i < repo.length(); i++)
  {
    h ^= (uint8_t)repo[i];
    h *= 16777619u;
  }
  return h;
}

static bool ghCacheGet(const String &repo, GhRepoInfo &info)
{
  if(!prefs.begin("ghinfo", true, STORAGE_PARTITION)) return false;
  char key[12];
  snprintf(key, sizeof(key), "r%08X", (unsigned)ghRepoKey(repo));
  String v = prefs.getString(key, "");
  prefs.end();
  if(v.length() == 0) return false;

  int p1 = v.indexOf('|');
  int p2 = (p1 < 0) ? -1 : v.indexOf('|', p1 + 1);
  if(p2 < 0) return false;
  info.tag = v.substring(0, p1);
  info.date = v.substring(p1 + 1, p2);
  info.releases = v.substring(p2 + 1).toInt();
  info.name = repo;
  info.tried = true;
  return true;
}

static void ghCachePut(const String &repo, const GhRepoInfo &info)
{
  if(!info.tried || info.tag.length() == 0) return;  // keep failures retryable
  if(!prefs.begin("ghinfo", false, STORAGE_PARTITION)) return;
  char key[12];
  snprintf(key, sizeof(key), "r%08X", (unsigned)ghRepoKey(repo));
  prefs.putString(key, info.tag + "|" + info.date + "|" + String(info.releases));
  prefs.end();
}

static bool ghHttpGet(const String &url, String &out, int timeoutMs)
{
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(timeoutMs);
  if(!http.begin(url)) return false;
  http.addHeader("User-Agent", "ats-mini-dbfm");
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

// "2026-12-01" -> "3d ago". Falls back to the raw date without a clock.
static String ghAgeFromDate(const String &date)
{
  if(date.length() != 10) return date;
  time_t now = time(nullptr);
  if(now < 1600000000L) return date;

  struct tm t = {};
  t.tm_year = atoi(date.substring(0, 4).c_str()) - 1900;
  t.tm_mon = atoi(date.substring(5, 7).c_str()) - 1;
  t.tm_mday = atoi(date.substring(8, 10).c_str());
  time_t then = mktime(&t);
  long days = (long)((now - then) / 86400L);
  if(days < 0) days = 0;

  char b[24];
  if(days < 1) snprintf(b, sizeof(b), "today");
  else if(days < 7) snprintf(b, sizeof(b), "%ldd ago", days);
  else if(days < 30) snprintf(b, sizeof(b), "%ldw ago", days / 7);
  else if(days < 365) snprintf(b, sizeof(b), "%ldmo ago", days / 30);
  else snprintf(b, sizeof(b), "%ldy ago", days / 365);
  return String(b);
}

// The repo page embeds the star count in its JSON payload. Read it off the
// stream instead of buffering the whole (large) page.

static void ghFetchRepoInfo(const String &repo, GhRepoInfo &info)
{
  info.name = repo;
  info.tried = true;
  info.releases = -1;
  info.tag = "";
  info.date = "";

  String body;
  if(ghHttpGet("https://github.com/" + repo + "/releases.atom", body, 5000))
  {
    int pos = 0, count = 0;
    String tag, date;
    while(count < 10)
    {
      int from = body.indexOf("<entry>", pos);
      if(from < 0) break;
      int to = body.indexOf("</entry>", from);
      if(to < 0) break;
      String entry = body.substring(from, to);
      pos = to + 8;
      if(count == 0)
      {
        int l = entry.indexOf("releases/tag/");
        if(l >= 0)
        {
          int s = l + 13;
          int e = entry.indexOf('"', s);
          if(e > s) tag = entry.substring(s, e);
        }
        int u = entry.indexOf("<updated>");
        if(u >= 0)
        {
          int s = u + 9;
          int e = entry.indexOf('<', s);
          if(e - s >= 10) date = entry.substring(s, s + 10);
        }
      }
      count++;
    }
    if(tag.length())
    {
      info.tag = ghUnescape(tag);
      info.releases = count;               // the feed lists at most 10
      info.date = date;
    }
  }
}

// Details are fetched on a background task so the encoder never blocks on a
// TLS request while the list is on screen.
static SemaphoreHandle_t gGhLock = nullptr;
static TaskHandle_t gGhTask = nullptr;
static String *gGhRepos = nullptr;
static volatile int gGhRepoCount = 0;
static volatile int gGhReq = -1;
static volatile bool gGhDirty = false;

static void ghInfoTask(void *)
{
  for(;;)
  {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    int idx = gGhReq;
    if(idx < 0 || !gGhRepos || idx >= gGhRepoCount) continue;

    String repo = gGhRepos[idx];
    GhRepoInfo tmp;
    ghFetchRepoInfo(repo, tmp);
    if(gGhLock && xSemaphoreTake(gGhLock, pdMS_TO_TICKS(300)) == pdTRUE)
    {
      gRepoInfo[idx] = tmp;
      xSemaphoreGive(gGhLock);
    }
    ghCachePut(repo, tmp);
    gGhDirty = true;
    gGhReq = -1;
  }
}

static void ghInfoTaskStart()
{
  if(gGhTask) return;
  gGhLock = xSemaphoreCreateMutex();
  xTaskCreatePinnedToCore(ghInfoTask, "ghinfo", 10240, nullptr, 1, &gGhTask, 0);
}

static void ghRepoDetail(const GhRepoInfo &info, char *buf, size_t n)
{
  buf[0] = 0;
  String age = ghAgeFromDate(info.date);
  if(age.length()) snprintf(buf, n, "%s", age.c_str());
  if(info.releases >= 0)
  {
    size_t l = strlen(buf);
    if(info.releases >= 10) snprintf(buf + l, n - l, "%sRel 10+", l ? " | " : "");
    else snprintf(buf + l, n - l, "%sRel %d", l ? " | " : "", info.releases);
  }
}

static void ghDrawRepoList(String *repos, int count, int selected)
{
  if(gGhLock) xSemaphoreTake(gGhLock, portMAX_DELAY);
  gSprite.fillScreen(COL_BG);
  drawHeader("GITHUB");

  int page = selected / GH_REPO_PAGE;
  int start = page * GH_REPO_PAGE;
  int end = start + GH_REPO_PAGE;
  if(end > count) end = count;

  for(int i = start; i < end; i++)
  {
    int y = GH_REPO_TOP + (i - start) * (GH_REPO_ROW_H + 4);
    bool on = (i == selected);
    uint16_t bg = on ? COL_HL : COL_PANEL;
    gSprite.fillRoundRect(8, y, GH_ROW_W, GH_REPO_ROW_H, 7, bg);
    gSprite.drawRoundRect(8, y, GH_ROW_W, GH_REPO_ROW_H, 7, on ? COL_ACC : COL_LINE);

    GhRepoInfo &info = gRepoInfo[i];
    bool have = info.tried && info.name == repos[i];
    int badgeW = 0;
    if(have && info.tag.length())
    {
      badgeW = gSprite.textWidth(info.tag.c_str(), FONT_TINY) + 12;
      int bx = 8 + GH_ROW_W - badgeW - 6;
      uint16_t bbg = on ? COL_PANEL : COL_PANEL2;
      gSprite.fillRoundRect(bx, y + 2, badgeW, 12, 6, bbg);
      gSprite.drawRoundRect(bx, y + 2, badgeW, 12, 6, on ? COL_ACC : COL_LINE);
      gSprite.setTextDatum(TC_DATUM);
      gSprite.setTextColor(on ? COL_ACC : COL_MUTED, bbg);
      gSprite.drawString(info.tag.c_str(), bx + badgeW / 2, y + 3, FONT_TINY);
      gSprite.setTextDatum(TL_DATUM);
    }

    char detail[64];
    if(have) ghRepoDetail(info, detail, sizeof(detail));
    else detail[0] = 0;

    gSprite.setTextDatum(TL_DATUM);
    gSprite.setTextColor(on ? COL_ACC : COL_TEXT, bg);
    gSprite.setClipRect(16, y + 2, GH_ROW_W - 10 - badgeW - 6, 16);
    gSprite.drawString(repos[i].c_str(), 16, y + 3, FONT_SMALL);
    gSprite.clearClipRect();

    if(detail[0])
    {
      gSprite.setTextColor(COL_MUTED, bg);
      gSprite.setClipRect(16, y + 19, GH_ROW_W - 22, 13);
      gSprite.drawString(detail, 16, y + 19, FONT_TINY);
      gSprite.clearClipRect();
    }
  }

  // Scrollbar: thumb size tracks how much of the list is on screen.
  const int trackX = 310, trackW = 4;
  const int trackY = GH_REPO_TOP;
  const int trackH = GH_REPO_PAGE * GH_REPO_ROW_H + (GH_REPO_PAGE - 1) * 4;
  gSprite.fillRoundRect(trackX, trackY, trackW, trackH, 2, COL_TRACK);
  if(count > GH_REPO_PAGE)
  {
    int thumbH = trackH * GH_REPO_PAGE / count;
    if(thumbH < 16) thumbH = 16;
    int span = trackH - thumbH;
    int maxStart = count - GH_REPO_PAGE;
    int thumbY = trackY + (maxStart > 0 ? span * start / maxStart : 0);
    gSprite.fillRoundRect(trackX, thumbY, trackW, thumbH, 2, COL_ACC);
  }
  else
  {
    gSprite.fillRoundRect(trackX, trackY, trackW, trackH, 2, COL_ACC);
  }

  char cnt[16];
  snprintf(cnt, sizeof(cnt), "%d/%d", selected + 1, count);
  uiHintBar(cnt, "CLICK=OPEN  HOLD=BACK");
  if(gGhLock) xSemaphoreGive(gGhLock);
  gSprite.pushSprite(0, 0);
}

// First repository on the visible page whose details are not loaded yet.
static int ghVisiblePending(String *repos, int count, int selected)
{
  int start = (selected / GH_REPO_PAGE) * GH_REPO_PAGE;
  int end = start + GH_REPO_PAGE;
  if(end > count) end = count;
  for(int i = start; i < end; i++)
    if(!(gRepoInfo[i].tried && gRepoInfo[i].name == repos[i])) return i;
  return -1;
}

static int ghRunRepoList(String *repos, int count)
{
  if(count <= 0) return -1;

  ghInfoTaskStart();
  gGhRepos = repos;
  gGhRepoCount = count;

  int selected = 0;
  ghDrawRepoList(repos, count, selected);

  while(true)
  {
    if(gGhDirty)
    {
      gGhDirty = false;
      ghDrawRepoList(repos, count, selected);
    }

    int8_t d = readEncoder();
    if(d)
    {
      selected = (selected + d) % count;
      if(selected < 0) selected += count;
      ghDrawRepoList(repos, count, selected);
    }

    BtnEvent ev = readButtonEvent();
    if(ev == BTN_CLICK) return selected;
    if(ev == BTN_HOLD) return -1;

    // Queue one uncached row for the background task; no network here.
    if(gGhReq < 0)
    {
      int pending = ghVisiblePending(repos, count, selected);
      if(pending >= 0)
      {
        bool cached = false;
        if(gGhLock && xSemaphoreTake(gGhLock, pdMS_TO_TICKS(50)) == pdTRUE)
        {
          cached = ghCacheGet(repos[pending], gRepoInfo[pending]);
          xSemaphoreGive(gGhLock);
        }
        if(cached) gGhDirty = true;
        else
        {
          gGhReq = pending;
          xTaskNotifyGive(gGhTask);
        }
      }
    }

    delay(10);
  }
}

// ---------------------------------------------------------------------------
// Hub
// ---------------------------------------------------------------------------

static void ghRunHub(int targetSlot, const String &prefRepo)
{
  if(WiFi.status() != WL_CONNECTED)
  {
    ghMessage("GITHUB", "WiFi not connected",
              "Settings > Network");
    return;
  }

  static String repos[GH_MAX_REPOS];

  showNetworkWait("Fetching repository list");
  waitAnimStart();
  int repoCount = ghLoadRepos(repos, GH_MAX_REPOS);
  waitAnimStop();
  if(repoCount == 0)
  {
    ghMessage("GITHUB", "No repositories found",
              "Upload github_url list");
    return;
  }

  // Update Check enters with the repository already known; the repository
  // list is still one level up from the releases.
  int repoSel = -1;
  String fetched;                            // repo whose feed is loaded
  String assetKey;                           // "repo@tag" whose .bin list is
  if(prefRepo.length())
  {
    for(int i = 0; i < repoCount; i++)
      if(repos[i] == prefRepo) { repoSel = i; break; }
    if(repoSel < 0 && repoCount < GH_MAX_REPOS)
    {
      repos[repoCount] = prefRepo;
      repoSel = repoCount;
      repoCount++;
    }
  }

  for(;;)
  {
    if(repoSel < 0)
    {
      int sel = ghRunRepoList(repos, repoCount);
      if(sel < 0) return;                   // one level up: the source list
      repoSel = sel;
    }

    // The feed is fetched once per repository per visit: backing out of the
    // .bin list must not download it again.
    if(fetched != repos[repoSel])
    {
      showNetworkWait("Fetching releases");
      waitAnimStart();
      bool got = ghFetchReleases(repos[repoSel]);
      waitAnimStop();
      if(!got)
      {
        // The feed is not rate limited; a failure here is a dead repository
        // (404) or no network at all.
        if(gGhWebCode == 404)
          ghMessage("GITHUB", "Repository not found", repos[repoSel].c_str());
        else
          ghMessage("GITHUB", "Could not load releases",
                    repos[repoSel].c_str());
        repoSel = -1;
        continue;
      }
      fetched = repos[repoSel];
    }

    static String relLabels[GH_MAX_REL];
    static const char *relPick[GH_MAX_REL];
    static const char *relMeta[GH_MAX_REL];
    for(int i = 0; i < gGhRelCount; i++)
    {
      relLabels[i] = gGhRel[i].tag;
      relPick[i] = relLabels[i].c_str();
      relMeta[i] = gGhRel[i].date.length() ? gGhRel[i].date.c_str() : nullptr;
    }

    String hint = repos[repoSel];
    hint += " releases:";
    int relSel = ghRunListEx("GITHUB", hint.c_str(), relPick, relMeta,
                             gGhRelCount, -1, COL_GOLD);
    if(relSel < 0) { repoSel = -1; continue; }   // one level up: repositories

    GhRelease &rel = gGhRel[relSel];

    // Assets are read when the release is opened, so one visit costs the
    // feed plus the releases actually looked at.
    if(assetKey != repos[repoSel] + "@" + rel.tag)
    {
      showNetworkWait("Fetching .bin list");
      waitAnimStart();
      bool gotAssets = ghFetchAssets(repos[repoSel], rel.tag);
      waitAnimStop();
      if(!gotAssets)
      {
        if(gGhWebCode == 200)
          ghMessage("GITHUB", "No .bin files in", rel.tag.c_str());
        else
          ghMessage("GITHUB", "Could not load files", rel.tag.c_str());
        continue;                             // one level up: releases
      }
      assetKey = repos[repoSel] + "@" + rel.tag;
    }

    static String aLabels[GH_MAX_ASSETS];
    static const char *aPick[GH_MAX_ASSETS];
    static String aMeta[GH_MAX_ASSETS];
    static const char *aMetaPick[GH_MAX_ASSETS];
    for(int i = 0; i < gGhAssetCount; i++)
    {
      aLabels[i] = gGhAsset[i].name;
      aPick[i] = aLabels[i].c_str();
      aMeta[i] = gGhAsset[i].size > 0 ? sizeLabel(gGhAsset[i].size) : "";
      aMetaPick[i] = aMeta[i].length() ? aMeta[i].c_str() : nullptr;
    }

    String relHint = rel.tag;
    relHint += "  .bin files:";
    int failIdx = -1;

    for(;;)
    {
      int binSel = ghRunListEx("GITHUB", relHint.c_str(), aPick, aMetaPick,
                               gGhAssetCount, failIdx, COL_OK);
      if(binSel < 0) break;                 // one level up: the release list

      if(gFlashBusy || uploadBusy())
      {
        uiWarn("Web flash running");
        continue;
      }

      String fname = gGhAsset[binSel].name;

      // The slot is chosen after the file, so the flow is source -> repo ->
      // release -> .bin -> slot. Update Check already knows the slot.
      int slot = targetSlot;
      if(slot < 0)
      {
        static const char *slotNames[] = {"App0", "App1"};
        static const int slotIcons[] = {ICON_SLOT0, ICON_SLOT1};
        static const uint16_t slotAccs[] = {COL_OK, COL_VIOLET};
        slot = runTileChoice("FIRMWARE", "Select target slot:",
                             "CLICK=OPEN  HOLD=BACK",
                             slotNames, slotIcons, slotAccs, 2);
        if(slot < 0) continue;              // one step back: the .bin list
      }

      if(!firmwareConfirmModal("GitHub Flash", fname, gGhAsset[binSel].size,
                               slot, "Source URL:", gGhAsset[binSel].url))
        continue;                           // redrawn by the next ghRunList

      if(!downloadToFile(gGhAsset[binSel].url, fname))
      {
        // Half a file must not stay behind: it would show up in Local files.
        LittleFS.remove("/" + fname);
        failIdx = binSel;
        uiWarn("Download failed");
        continue;
      }

      gFlashBusy = true;
      bool ok = flashFirmware(fname, slot);
      gFlashBusy = false;
      if(!ok)
      {
        failIdx = binSel;                   // flashFirmware showed the reason
        continue;
      }

      // The hub is the only path that knows the release tag, so the slot's
      // provenance is recorded here, just before the reboot.
      saveFwTag((uint8_t)slot, repos[repoSel], rel.tag);
      if(!setBootSlot(slot))
      {
        uiWarn("Could not select boot slot");
        continue;
      }
      LittleFS.remove("/" + fname);         // temporary cache, as with Network
      otaSetTarget(slot);
      gOta.step = 3;
      gOta.failStep = -1;
      gOta.got = gOta.total;
      gOta.bps = 0;
      drawOtaProgress(100, "Booting...", fname.c_str());
      delay(600);
      ESP.restart();
    }
  }
}

// ---------------------------------------------------------------------------
// Update Check (boot menu)
// ---------------------------------------------------------------------------

static void ghSetUpd(int state, const char *desc)
{
  gUpdState = state;
  snprintf(gUpdDesc, sizeof(gUpdDesc), "%s", desc);
}

static void ghDrawUpdateModal(const String &installed, const String &latest,
                              bool go)
{
  gSprite.fillScreen(COL_BG);
  uiDotGrid();
  drawHeader("UPDATE CHECK");

  gSprite.fillRoundRect(8, 10, 304, 150, 10, COL_PANEL);
  gSprite.drawRoundRect(8, 10, 304, 150, 10, COL_GOLD);
  gSprite.setTextDatum(TC_DATUM);
  gSprite.setTextColor(COL_GOLD, COL_PANEL);
  gSprite.drawString("Update available", 160, 18, FONT_LARGE);
  gSprite.fillRect(20, 44, 280, 1, COL_LINE);

  gSprite.setTextDatum(TL_DATUM);
  gSprite.setTextColor(COL_MUTED, COL_PANEL);
  gSprite.drawString("Installed:", 20, 54, FONT_TINY);
  gSprite.drawString("Latest:", 20, 68, FONT_TINY);
  gSprite.setClipRect(96, 50, 200, 30);
  gSprite.setTextColor(COL_TEXT, COL_PANEL);
  gSprite.drawString(installed, 96, 54, FONT_TINY);
  gSprite.setTextColor(COL_OK, COL_PANEL);
  gSprite.drawString(latest, 96, 68, FONT_TINY);
  gSprite.clearClipRect();

  gSprite.setTextColor(COL_MUTED, COL_PANEL);
  gSprite.drawString("Downloaded from GitHub release pages.", 20, 92, FONT_TINY);
  gSprite.drawString("Third-party firmware is not official;", 20, 104, FONT_TINY);
  gSprite.drawString("flash it at your own risk.", 20, 116, FONT_TINY);

  const int by = 132, bw = 132, bh = 22;
  const int bx[2] = {18, 170};
  gSprite.setTextDatum(TC_DATUM);
  for(int i = 0; i < 2; i++)
  {
    bool sel = (i == 0) ? !go : go;
    uint16_t acc = (i == 0) ? COL_ACC : COL_GOLD;
    uint16_t bg = sel ? ((i == 0) ? COL_PANEL2 : COL_GOLD) : COL_PANEL;
    uint16_t fg = sel ? ((i == 0) ? COL_TEXT : COL_BG) : COL_MUTED;
    gSprite.fillRoundRect(bx[i], by, bw, bh, 6, bg);
    gSprite.drawRoundRect(bx[i], by, bw, bh, 6, sel ? acc : COL_LINE);
    gSprite.setTextColor(fg, bg);
    gSprite.drawString(i == 0 ? "NO" : "YES", bx[i] + bw / 2, by + 5, FONT_SMALL);
  }
  gSprite.setTextDatum(TL_DATUM);
  gSprite.pushSprite(0, 0);
}

static bool ghUpdateModal(const String &installed, const String &latest)
{
  bool go = false;
  ghDrawUpdateModal(installed, latest, go);
  for(;;)
  {
    int8_t d = readEncoder();
    if(d)
    {
      go = !go;
      ghDrawUpdateModal(installed, latest, go);
    }
    BtnEvent ev = readButtonEvent();
    if(ev == BTN_CLICK) return go;
    if(ev == BTN_HOLD) return false;
    delay(10);
  }
}

// Compares the tag recorded for this slot with the repository's latest
// release. Bounded by the Wi-Fi timeout and a 3 s HTTP timeout, so the boot
// menu never hangs on a dead network. Returns true when the slot is current.
static bool ghCheckForUpdate(bool isApp1)
{
  uint8_t slot = isApp1 ? 1 : 0;
  String repo = loadFwRepo(slot);
  String installed = loadFwTag(slot);
  if(repo.length() == 0 || installed.length() == 0)
  {
    ghSetUpd(5, "No GitHub source");
    ghMessage("UPDATE CHECK", "No GitHub source for",
              "this slot (local flash)");
    return false;
  }

  if(WiFi.status() != WL_CONNECTED)
  {
    String ssid, pass;
    if(!loadWifiCredentials(ssid, pass) || ssid.length() == 0)
    {
      ghSetUpd(4, "WiFi not configured");
      ghMessage("UPDATE CHECK", "WiFi is not configured");
      return false;
    }
    ghSetUpd(1, "Connecting WiFi...");
    showNetworkWait("Connecting WiFi");
    waitAnimStart();
    bool ok = wifiConnectBlocking(ssid, pass, WIFI_CONNECT_TIMEOUT);
    waitAnimStop();
    if(!ok)
    {
      ghSetUpd(4, "WiFi connection failed");
      ghMessage("UPDATE CHECK", "WiFi connection failed");
      return false;
    }
  }

  ghSetUpd(1, "Checking GitHub...");
  showNetworkWait("Checking for updates");
  waitAnimStart();
  String latest;
  bool got = ghFetchLatest(repo, latest);
  waitAnimStop();
  if(!got)
  {
    // 403/429 means the hour is spent, not that the check itself broke.
    if(gGhApiStatus == 403 || gGhApiStatus == 429)
    {
      ghSetUpd(4, "GitHub rate limit");
      if(gGhApiReset.length())
        ghMessage("UPDATE CHECK", "GitHub limit reached,",
                  ("retry at " + gGhApiReset).c_str());
      else
        ghMessage("UPDATE CHECK", "GitHub rate limit reached",
                  "try again later");
      return false;
    }
    ghSetUpd(4, "Check failed");
    ghMessage("UPDATE CHECK", "Could not reach GitHub", repo.c_str());
    return false;
  }

  if(latest == installed)
  {
    ghSetUpd(2, "Up to date");
    ghMessage("UPDATE CHECK", "You have the latest",
              latest.c_str());
    return true;
  }

  ghSetUpd(3, "Update available");
  if(!ghUpdateModal(installed, latest)) return false;
  ghRunHub(slot, repo);
  return true;
}
