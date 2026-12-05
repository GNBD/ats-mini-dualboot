// SPDX-FileCopyrightText: 2025-2026 JIN (GNBD)
// SPDX-License-Identifier: MIT
// ATS Mini standalone recovery firmware (beta) - Boot Manager
// Network update + WiFi setting beta. Runs from its own partition.
//
// Boot sequence:
//   1. Power ON -> recovery always boots first
//   2. Wait 1 second for encoder press
//   3. No encoder -> auto boot to app0
//   4. Encoder held -> recovery menu (STA WiFi, WiFi section, update, etc.)
//   5. Web server runs in a background task (STA, or AP when not connected)
//   6. Recovery always sets itself as next boot target before jumping to app
#include <LovyanGFX.hpp>
#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <LittleFS.h>
#include <esp_littlefs.h>
#include <Preferences.h>
#include <esp_wifi.h>
#include <esp_partition.h>
#include <esp_flash.h>
#include <esp_ota_ops.h>
#include <esp_app_desc.h>
#include <nvs_flash.h>
#include <MD5Builder.h>
#include <qrcode.h>
#include "Display.h"
#include "encoder.h"
#include <freertos/task.h>
#include <time.h>

#define PIN_LCD_BL          38
#define ENCODER_PIN_A        2
#define ENCODER_PIN_B        1
#define ENCODER_PUSH_BUTTON 21
// v4.x DES: the recovery keeps its own NVS so wificfg/uicfg survive an
// environment switch. v4.x.md rule 4 allows exactly this one line.
#define STORAGE_PARTITION    "rec_settings"

#define WIFI_PAGE_SIZE       5
#define FILE_PAGE_SIZE       4
#define MAX_SCAN_NETWORKS    20
#define MAX_URLS             8
#define WIFI_CONNECT_TIMEOUT 15000
#define BOOT_CONNECT_TIMEOUT 5000
#define KB_MAX_KEYS          48
#define HOLD_NOTICE_MS       500

// Engineering mode gate is an NVS flag, not a callsign keyword: set
// rec_settings/dbfm/engmd (u8) to 1 from the NVS manager. 0 or a missing key
// closes the gate again; the engineering settings stay stored.

static constexpr const lgfx::IFont* FONT_LARGE = &lgfx::fonts::Font4;
static constexpr const lgfx::IFont* FONT_SMALL = &lgfx::fonts::Font2;
static constexpr const lgfx::IFont* FONT_TINY  = &lgfx::fonts::Font0;

#define SCR_W 320
#define SCR_H 170

// UiKit palette (shared with the "mini game" firmware). Black shell, the rest
// is coloured.
#define RGB(r, g, b) ((uint16_t)((((r) & 31) << 11) | (((g) & 63) << 5) | ((b) & 31)))

// miniradio default palette (UI theme 0): near-black shell, teal/green accents.
#define COL_BG      0x0862            // RGB(1,3,2)
#define COL_PANEL   0x18C4            // RGB(3,6,4)
#define COL_PANEL2  0x1148            // RGB(2,10,8)
#define COL_HL      0x1148            // RGB(2,10,8)
#define COL_CELL    0x10A3            // RGB(2,5,3)
#define COL_LINE    0x2987            // RGB(5,12,7)
#define COL_TRACK   0x2146            // RGB(4,10,6)
#define COL_TEXT    0xF79E            // RGB(30,60,30)
#define COL_MUTED   0x8C73            // RGB(17,35,19)
#define COL_DIM     0x4A8B            // RGB(9,20,11)
#define COL_ACC     0x0C3F            // RGB(1,33,31) teal
#define COL_ACC2    0x1F12            // RGB(3,54,50)
#define COL_GOLD    0xFCE2            // RGB(31,39,2)
#define COL_OK      0x368B            // RGB(6,52,11)
#define COL_WARN    0xFA27            // RGB(31,17,7)
#define COL_VIOLET  0xFCE2            // gold
#define COL_ROSE    0x1F12            // teal
#define COL_AP      0xFCE2            // gold
#define COL_KEY     0x10A3            // RGB(2,5,3)
#define COL_KEYSEL  0x1A0D            // RGB(3,16,13)

#define RECOVERY_VERSION "4.3.8"

// Network firmware URLs live in /update_url.txt (LittleFS), entered from the
// keypad or the web UI. This compiled list is only a factory fallback.
static const char *DEFAULT_UPDATE_URLS[MAX_URLS] = {};

// GitHub hub: repository list, one https://github.com/owner/repo per line.
// The server copy wins, the last good list stays in NVS, and this compiled
// copy is the last resort so the hub still opens offline.
static const char *REMOTE_GITHUB_URL_TXT =
  "https://gnbdatsmini.netlify.app/github_url_release.TXT";
static const char *DEFAULT_GITHUB_REPOS[] = {
  "AnTruongTV/ats-mini-airband",
  "barchiesi/ats-mini",
  "cdburgess75/AirTime",
  "ep3mhb/resonik-ats-mini",
  "esp32-si4732/ats-mini",
  "F4DHY/ats-mini",
  "fernandofatech/ats-mini-pu2qtf",
  "GNBD/ats-mini-dualboot",
  "GNBD/miniradio",
  "isod89/nova-firmware",
  "ivanessb/ATS-MINI-websdr",
  "jh78bb/ats-mini-kr-ui",
  "kizomanizo/ats-mini-kizito",
  "satan666000/ATS-MINI-FIRMWARE",
  "lsongdev/tinyradio",
  "khanfar/diamond-radio-ats-mini",
  "eldontyrellcorp/ats-mini-extended-edition",
  "openwrt-1983/ats-mini-cn",
  "openwrt-1983/ats-mini-cn-net",
  "phys1csgamez/phys1cs-radio",
  "PV2KSM/ats-mini-pv2ksm",
  "wendells01/bruce-ats-mini",
  "wsalmi/ats-mini-salmer"
};

LGFX tft;

// All drawing goes to this off-screen buffer; screens are pushed to the LCD
// once they are complete, so a redraw no longer flickers. It lives in PSRAM.
static LGFX_Sprite gSprite(&tft);
WebServer server(80);
Preferences prefs;

static String apIP;
static volatile bool apModeActive = false;
static bool serverRunning = false;
static volatile bool gWebEnabled = true;
static volatile bool gWifiConnecting = false;
static volatile bool gBattHidden = false;
static volatile bool gUiQuiet = false;
static volatile bool gUiRefresh = false;
static TaskHandle_t webTaskHandle = nullptr;

static const char *gBootSlot = "App0";
static bool gBootIsApp1 = false;

// Set when the littlefs volume could not be repaired. Nothing may mount it
// then and the app must not start either: the stale superblock trips a
// lfs_fs_grow_ assert and the board reboots forever.
static bool gLittleFsBlocked = false;

// Set by the one-shot flash task while it erases/writes a slot. Up here
// because batteryTick() guards its redraw on it, and the sketch preprocessor
// emits forward declarations above everything past this point.
static volatile bool gFlashBusy = false;

// Sketch preprocessor forward declares drawEraseList()/runEraseList() above
// their definition, so the type they take has to exist that early too.
struct EraseList;

static const char *menu[] = {
  "app0",
  "app1",
  "OTA",
  "Partition",
  "Settings"
};
#define MENU_COUNT (sizeof(menu) / sizeof(menu[0]))

// Tiles that fit one page of the main menu (a 3x2 grid).
#define MENU_PAGE_TILES 6

// Settings > ...  (Network / DBFM OTA / Erase / Brightness / LittleFS /
// Backup / Guide / Callsign / Boot menu / More)
static const char *settingsMenu[] = {
  "Network",
  "DBFM OTA",
  "Erase",
  "Brightness",
  "LittleFS",
  "Backup",
  "Guide",
  "Callsign",
  "Boot menu",
  "More"
};
#define SETTINGS_COUNT (sizeof(settingsMenu) / sizeof(settingsMenu[0]))

static const char *wifiMenu[] = {
  "WiFi",
  "Network About"
};
#define WIFI_MENU_COUNT (sizeof(wifiMenu) / sizeof(wifiMenu[0]))

static const char *bootModeMenu[] = {
  "Default boot",
  "Hold mode",
  "Info",
  "Update"
};
#define BOOT_MODE_COUNT (sizeof(bootModeMenu) / sizeof(bootModeMenu[0]))

// Description shown on the Update tile of the boot menu; written by the
// GitHub check so the tile keeps the last result (0 idle, 1 checking,
// 2 up to date, 3 update available, 4 failed, 5 no GitHub source).
static int gUpdState = 0;
static char gUpdDesc[40] = "Check GitHub for a newer release";

// Engineering extras (see 18_eng.h). Loaded in loadUiIdentity() so the input
// layer and the boot menu can read them without touching NVS themselves.
static bool gEngEncReverse = false;   // swap the encoder direction
static bool gEngEncAccel = true;      // acceleration on/off
static int  gEngBootWaitMs = 5000;    // boot-menu idle auto-boot delay
static bool gEngIgnoreEnvFail = false; // boot even if the DES switch fails
static bool gEngIgnoreFlashCheck = false; // skip the bootloader/table check
static bool gEngForceBoot = false;      // skip DBFM's app image check entirely
static bool gEngForceFlash = false;     // skip flash image validation
static bool gEngBypassAll = false;      // master bypass: all integrity checks
static bool gEngMode = false;           // engineering gate enabled


// Split sections, in the original source order.
#include "prototypes.h"

#include "01_input.h"
#include "02_ui.h"
#include "03_device.h"
#include "04_boot.h"
#include "05_menus.h"
#include "06_update.h"
#include "07_storage.h"
#include "08_keyboard.h"
#include "09_web.h"
#include "10_about.h"
#include "11_wifi.h"
#include "12_textinput.h"
#include "13_files.h"
#include "14_partition.h"
#include "15_backup.h"
#include "16_main.h"
#include "17_github.h"
#include "18_eng.h"
#include "19_nvs.h"
#include "20_nvsweb.h"
