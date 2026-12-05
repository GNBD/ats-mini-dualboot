/* DBFM site i18n — en / ko / ja / zh / ru
 * Auto-detects the browser language, falls back to English.
 * Manual choice is stored in localStorage "dbfm-lang".
 */
(function () {
  "use strict";

  var SUPPORTED = ["en", "ko", "ja", "zh", "ru"];
  var LABELS = { en: "English", ko: "한국어", ja: "日本語", zh: "中文", ru: "Русский" };

  var STR = {
    en: {
      lang_name: "English",
      nav_home: "Home", nav_install: "Install", nav_backup: "Backup",
      nav_guide: "Guide", nav_github: "GitHub", nav_cta: "Install",
      footer_releases: "Releases",
      footer_privacy: "No analytics or cookies. Nothing is collected.",
      footer_disclaimer: "DBFM is a project name, not a registered trademark. No affiliation with other products; no code or design from other projects is copied. All other names belong to their owners.",

      idx_h1: "Dual-boot manager<br>for the ATS Mini",
      idx_lead: "A boot manager for the ATS Mini. Two firmware slots, Wi-Fi updates, settings tools and other useful features.",
      idx_cta1: "Install",
      idx_cta2: "Backup",
      idx_map_title: "flash layout",
      idx_sec_features: "Features",
      idx_sec_flash: "Flash layout",
      idx_f1_t: "Dual slots",
      idx_f1_d: "app0 and app1 hold two firmwares, with the boot slot selected at startup.",
      idx_f2_t: "Updates",
      idx_f2_d: "Firmware updates over Wi-Fi, with image verification.",
      idx_f3_t: "Partitions and settings",
      idx_f3_d: "Partition, NVS and LittleFS management on the device.",
      idx_f4_t: "Web interface",
      idx_f4_d: "Files, settings and backups from a browser on the same network.",
      idx_sec_support: "Install and support",
      s1_t: "Install",
      s1_d: "Bootloader, partition table and recovery from the browser.",
      s1_go: "Open installer",
      s2_t: "Backup",
      s2_d: "Full flash image with SHA-256 checksum.",
      s2_go: "Open backup",
      s3_t: "Documentation",
      s3_d: "Partition layout and recovery procedure.",
      s3_go: "Open guide",
      idx_footer: "DBFM · MIT License",

      bak_title: "Flash backup",
      bak_lead: "Save the full flash to a file, or write a saved image back to the device.",
      bak_restore_t: "Restore",
      bak_pick: "Choose file",
      bak_restore_go: "Restore",
      bak_size: "Size",
      bak_sha: "SHA-256",
      bak_ask: "Overwrite the entire flash with this image?",
      bak_yes: "Restore",
      bak_no: "Cancel",
      bak_bad_size: "Not a 16 MB full-flash image.",
      bak_ready: "File loaded.",
      bak_restore_writing: "Writing…",
      bak_restore_done: "Restore complete. The device reboots.",
      bak_connect: "Connect USB",
      bak_start: "Start backup",
      bak_idle: "Idle",
      bak_chip: "Chip", bak_region: "Region", bak_read: "Read", bak_file: "File",
      bak_connecting: "Select the USB port…",
      bak_connected: "Connected.",
      bak_reading: "Reading…",
      bak_done: "Saved.",
      bak_fail: "Failed: ",
      bak_conn_fail: "Connection failed: ",
      bak_noserial: "Web Serial is not available in this browser.",
      bak_mismatch: "Read size mismatch: ",
      bak_saved: "saved: ",
      bak_unit_mb: "MB", bak_unit_kb: "KB"
    },

    ko: {
      lang_name: "한국어",
      nav_home: "홈", nav_install: "설치", nav_backup: "백업",
      nav_guide: "가이드", nav_github: "GitHub", nav_cta: "설치",
      footer_releases: "릴리스",
      footer_privacy: "분석 도구나 쿠키를 사용하지 않으며, 어떤 데이터도 수집하지 않습니다.",
      footer_disclaimer: "DBFM은 프로젝트 이름이며 등록 상표가 아닙니다. 다른 제품과 제휴하지 않으며, 다른 프로젝트의 코드나 디자인을 복제하지 않았습니다. 그 외 이름은 각 소유자에게 있습니다.",

      idx_h1: "ATS Mini용<br>듀얼부트 매니저",
      idx_lead: "ATS Mini를 위한 부트 매니저입니다. 두 개의 펌웨어 슬롯, Wi-Fi 업데이트, 설정 도구, 그 외 유용한 기능을 제공합니다.",
      idx_cta1: "설치",
      idx_cta2: "백업",
      idx_map_title: "플래시 구조",
      idx_sec_features: "주요 기능",
      idx_sec_flash: "플래시 구조",
      idx_f1_t: "듀얼 슬롯",
      idx_f1_d: "app0와 app1에 두 개의 펌웨어를 두고, 부팅 시 슬롯을 선택합니다.",
      idx_f2_t: "업데이트",
      idx_f2_d: "Wi-Fi로 펌웨어를 업데이트하며, 이미지를 검증합니다.",
      idx_f3_t: "파티션과 설정",
      idx_f3_d: "기기에서 파티션, NVS, LittleFS를 관리합니다.",
      idx_f4_t: "웹 인터페이스",
      idx_f4_d: "같은 네트워크의 브라우저에서 파일, 설정, 백업에 접근합니다.",
      idx_sec_support: "설치 및 지원",
      s1_t: "설치",
      s1_d: "브라우저에서 부트로더, 파티션 테이블, 리커버리를 설치합니다.",
      s1_go: "설치 페이지",
      s2_t: "백업",
      s2_d: "SHA-256 체크섬과 함께 전체 플래시 이미지를 저장합니다.",
      s2_go: "백업 페이지",
      s3_t: "문서",
      s3_d: "파티션 구조와 복구 절차를 설명합니다.",
      s3_go: "가이드 열기",
      idx_footer: "DBFM · MIT 라이선스",

      bak_title: "플래시 백업",
      bak_lead: "전체 플래시를 파일로 저장하거나, 저장한 이미지를 기기에 다시 씁니다.",
      bak_restore_t: "복원",
      bak_pick: "파일 선택",
      bak_restore_go: "복원",
      bak_size: "크기",
      bak_sha: "SHA-256",
      bak_ask: "이 이미지로 전체 플래시를 덮어쓸까요?",
      bak_yes: "복원",
      bak_no: "취소",
      bak_bad_size: "16MB 전체 플래시 이미지가 아닙니다.",
      bak_ready: "파일을 읽었습니다.",
      bak_restore_writing: "쓰는 중…",
      bak_restore_done: "복원 완료. 기기가 재시작됩니다.",
      bak_connect: "USB 연결",
      bak_start: "백업 시작",
      bak_idle: "대기 중",
      bak_chip: "칩", bak_region: "영역", bak_read: "읽기", bak_file: "파일",
      bak_connecting: "USB 포트 선택 중…",
      bak_connected: "연결되었습니다.",
      bak_reading: "읽는 중…",
      bak_done: "저장되었습니다.",
      bak_fail: "실패: ",
      bak_conn_fail: "연결 실패: ",
      bak_noserial: "이 브라우저에서는 Web Serial을 사용할 수 없습니다.",
      bak_mismatch: "읽기 크기 불일치: ",
      bak_saved: "저장됨: ",
      bak_unit_mb: "MB", bak_unit_kb: "KB"
    },

    ja: {
      lang_name: "日本語",
      nav_home: "ホーム", nav_install: "インストール", nav_backup: "バックアップ",
      nav_guide: "ガイド", nav_github: "GitHub", nav_cta: "インストール",
      footer_releases: "リリース",
      footer_privacy: "解析ツールや Cookie は使用せず、いかなるデータも収集しません。",
      footer_disclaimer: "DBFM はプロジェクト名であり、登録商標ではありません。他の製品との提携はなく、他のプロジェクトのコードやデザインを複製していません。その他の名称は各所有者に帰属します。",

      idx_h1: "ATS Mini 用<br>デュアルブートマネージャー",
      idx_lead: "ATS Mini 用のブートマネージャーです。2 つのファームウェアスロット、Wi-Fi 更新、設定ツール、その他の便利な機能を提供します。",
      idx_cta1: "インストール",
      idx_cta2: "バックアップ",
      idx_map_title: "フラッシュ構成",
      idx_sec_features: "主な機能",
      idx_sec_flash: "フラッシュ構成",
      idx_f1_t: "デュアルスロット",
      idx_f1_d: "app0 と app1 に 2 つのファームウェアを置き、起動時にスロットを選択します。",
      idx_f2_t: "アップデート",
      idx_f2_d: "Wi-Fi でファームウェアを更新し、イメージを検証します。",
      idx_f3_t: "パーティションと設定",
      idx_f3_d: "デバイス上でパーティション、NVS、LittleFS を管理します。",
      idx_f4_t: "Web インターフェース",
      idx_f4_d: "同じネットワークのブラウザーからファイル、設定、バックアップにアクセスします。",
      idx_sec_support: "インストールとサポート",
      s1_t: "インストール",
      s1_d: "ブラウザーからブートローダー、パーティションテーブル、リカバリーを書き込みます。",
      s1_go: "インストーラーを開く",
      s2_t: "バックアップ",
      s2_d: "SHA-256 チェックサム付きのフラッシュ全体イメージ。",
      s2_go: "バックアップを開く",
      s3_t: "ドキュメント",
      s3_d: "パーティション構成と復旧手順。",
      s3_go: "ガイドを開く",
      idx_footer: "DBFM · MIT ライセンス",

      bak_title: "フラッシュのバックアップ",
      bak_lead: "フラッシュ全体をファイルに保存するか、保存したイメージをデバイスに書き戻します。",
      bak_restore_t: "復元",
      bak_pick: "ファイルを選択",
      bak_restore_go: "復元",
      bak_size: "サイズ",
      bak_sha: "SHA-256",
      bak_ask: "このイメージでフラッシュ全体を上書きしますか？",
      bak_yes: "復元",
      bak_no: "キャンセル",
      bak_bad_size: "16MB のフラッシュ全体イメージではありません。",
      bak_ready: "ファイルを読み込みました。",
      bak_restore_writing: "書き込み中…",
      bak_restore_done: "復元完了。デバイスを再起動します。",
      bak_connect: "USB 接続",
      bak_start: "バックアップ開始",
      bak_idle: "待機中",
      bak_chip: "チップ", bak_region: "領域", bak_read: "読み取り", bak_file: "ファイル",
      bak_connecting: "USB ポートを選択中…",
      bak_connected: "接続しました。",
      bak_reading: "読み取り中…",
      bak_done: "保存しました。",
      bak_fail: "失敗: ",
      bak_conn_fail: "接続失敗: ",
      bak_noserial: "このブラウザーでは Web Serial を利用できません。",
      bak_mismatch: "読み取りサイズが一致しません: ",
      bak_saved: "保存: ",
      bak_unit_mb: "MB", bak_unit_kb: "KB"
    },

    zh: {
      lang_name: "中文",
      nav_home: "首页", nav_install: "安装", nav_backup: "备份",
      nav_guide: "指南", nav_github: "GitHub", nav_cta: "安装",
      footer_releases: "版本",
      footer_privacy: "本站不使用分析工具或 Cookie，不收集任何数据。",
      footer_disclaimer: "DBFM 是项目名称，并非注册商标。与其他产品无关联，也未复制其他项目的代码或设计。其他名称归其各自所有者所有。",

      idx_h1: "ATS Mini<br>双启动管理器",
      idx_lead: "面向 ATS Mini 的引导管理器，提供两个固件槽位、Wi-Fi 更新、设置工具及其他实用功能。",
      idx_cta1: "安装",
      idx_cta2: "备份",
      idx_map_title: "闪存结构",
      idx_sec_features: "主要功能",
      idx_sec_flash: "闪存结构",
      idx_f1_t: "双槽位",
      idx_f1_d: "在 app0 与 app1 中放置两套固件，启动时选择槽位。",
      idx_f2_t: "更新",
      idx_f2_d: "通过 Wi-Fi 更新固件，并校验镜像。",
      idx_f3_t: "分区与设置",
      idx_f3_d: "在设备上管理分区、NVS 与 LittleFS。",
      idx_f4_t: "网页界面",
      idx_f4_d: "在同一网络的浏览器中访问文件、设置与备份。",
      idx_sec_support: "安装与支持",
      s1_t: "安装",
      s1_d: "在浏览器中写入引导程序、分区表和恢复系统。",
      s1_go: "打开安装页",
      s2_t: "备份",
      s2_d: "带 SHA-256 校验值的完整闪存镜像。",
      s2_go: "打开备份页",
      s3_t: "文档",
      s3_d: "分区结构与恢复流程。",
      s3_go: "打开指南",
      idx_footer: "DBFM · MIT 许可证",

      bak_title: "闪存备份",
      bak_lead: "将完整闪存保存为文件，或把保存的镜像写回设备。",
      bak_restore_t: "恢复",
      bak_pick: "选择文件",
      bak_restore_go: "恢复",
      bak_size: "大小",
      bak_sha: "SHA-256",
      bak_ask: "用此镜像覆盖整个闪存？",
      bak_yes: "恢复",
      bak_no: "取消",
      bak_bad_size: "不是 16MB 完整闪存镜像。",
      bak_ready: "已读取文件。",
      bak_restore_writing: "写入中…",
      bak_restore_done: "恢复完成，设备将重启。",
      bak_connect: "连接 USB",
      bak_start: "开始备份",
      bak_idle: "空闲",
      bak_chip: "芯片", bak_region: "区域", bak_read: "读取", bak_file: "文件",
      bak_connecting: "正在选择 USB 端口…",
      bak_connected: "已连接。",
      bak_reading: "读取中…",
      bak_done: "已保存。",
      bak_fail: "失败：",
      bak_conn_fail: "连接失败：",
      bak_noserial: "此浏览器不支持 Web Serial。",
      bak_mismatch: "读取大小不一致：",
      bak_saved: "已保存：",
      bak_unit_mb: "MB", bak_unit_kb: "KB"
    },

    ru: {
      lang_name: "Русский",
      nav_home: "Главная", nav_install: "Установка", nav_backup: "Бэкап",
      nav_guide: "Руководство", nav_github: "GitHub", nav_cta: "Установить",
      footer_releases: "Релизы",
      footer_privacy: "Без аналитики и cookie. Данные не собираются.",
      footer_disclaimer: "DBFM — название проекта, а не зарегистрированный товарный знак. Проект не связан с другими продуктами и не копирует их код или дизайн. Остальные названия принадлежат их владельцам.",

      idx_h1: "Двухзагрузочный<br>менеджер для ATS Mini",
      idx_lead: "Загрузочный менеджер для ATS Mini: два слота прошивки, обновления по Wi-Fi, инструменты настроек и другие полезные функции.",
      idx_cta1: "Установить",
      idx_cta2: "Резервная копия",
      idx_map_title: "структура flash",
      idx_sec_features: "Возможности",
      idx_sec_flash: "Структура flash",
      idx_f1_t: "Два слота",
      idx_f1_d: "app0 и app1 содержат две прошивки; слот выбирается при запуске.",
      idx_f2_t: "Обновления",
      idx_f2_d: "Обновление прошивки по Wi-Fi с проверкой образа.",
      idx_f3_t: "Разделы и настройки",
      idx_f3_d: "Управление разделами, NVS и LittleFS на устройстве.",
      idx_f4_t: "Веб-интерфейс",
      idx_f4_d: "Файлы, настройки и резервные копии из браузера в той же сети.",
      idx_sec_support: "Установка и поддержка",
      s1_t: "Установка",
      s1_d: "Загрузчик, таблица разделов и восстановление из браузера.",
      s1_go: "Открыть установщик",
      s2_t: "Резервная копия",
      s2_d: "Полный образ flash с контрольной суммой SHA-256.",
      s2_go: "Открыть копирование",
      s3_t: "Документация",
      s3_d: "Структура разделов и порядок восстановления.",
      s3_go: "Открыть руководство",
      idx_footer: "DBFM · лицензия MIT",

      bak_title: "Резервная копия flash",
      bak_lead: "Сохраните всю flash в файл или запишите сохранённый образ обратно на устройство.",
      bak_restore_t: "Восстановление",
      bak_pick: "Выбрать файл",
      bak_restore_go: "Восстановить",
      bak_size: "Размер",
      bak_sha: "SHA-256",
      bak_ask: "Перезаписать всю flash этим образом?",
      bak_yes: "Восстановить",
      bak_no: "Отмена",
      bak_bad_size: "Это не полный образ flash на 16 МБ.",
      bak_ready: "Файл загружен.",
      bak_restore_writing: "Запись…",
      bak_restore_done: "Восстановление завершено. Устройство перезагрузится.",
      bak_connect: "Подключить USB",
      bak_start: "Начать копирование",
      bak_idle: "Ожидание",
      bak_chip: "Чип", bak_region: "Область", bak_read: "Чтение", bak_file: "Файл",
      bak_connecting: "Выбор USB-порта…",
      bak_connected: "Подключено.",
      bak_reading: "Чтение…",
      bak_done: "Сохранено.",
      bak_fail: "Ошибка: ",
      bak_conn_fail: "Ошибка подключения: ",
      bak_noserial: "Web Serial недоступен в этом браузере.",
      bak_mismatch: "Размер чтения не совпадает: ",
      bak_saved: "сохранено: ",
      bak_unit_mb: "МБ", bak_unit_kb: "КБ"
    }
  };

  var current = "en";
  var listeners = [];

  function normalize(tag) {
    var n = String(tag || "").toLowerCase().split("-")[0];
    if (n === "zh") return "zh";
    return SUPPORTED.indexOf(n) >= 0 ? n : null;
  }

  function detect() {
    var saved = null;
    try { saved = localStorage.getItem("dbfm-lang"); } catch (e) {}
    if (saved && SUPPORTED.indexOf(saved) >= 0) return saved;
    var list = navigator.languages && navigator.languages.length
      ? navigator.languages
      : [navigator.language || navigator.userLanguage || "en"];
    for (var i = 0; i < list.length; i++) {
      var n = normalize(list[i]);
      if (n) return n;
    }
    return "en";
  }

  function t(key) {
    var v = STR[current][key];
    if (v == null) v = STR.en[key];
    return v == null ? key : v;
  }

  function apply(lang) {
    if (SUPPORTED.indexOf(lang) < 0) lang = "en";
    current = lang;
    var html = document.documentElement;
    html.lang = lang === "zh" ? "zh-CN" : lang;

    var nodes = document.querySelectorAll("[data-i18n]");
    for (var i = 0; i < nodes.length; i++) {
      nodes[i].textContent = t(nodes[i].getAttribute("data-i18n"));
    }
    var htmlNodes = document.querySelectorAll("[data-i18n-html]");
    for (var j = 0; j < htmlNodes.length; j++) {
      htmlNodes[j].innerHTML = t(htmlNodes[j].getAttribute("data-i18n-html"));
    }
    var phNodes = document.querySelectorAll("[data-i18n-ph]");
    for (var k = 0; k < phNodes.length; k++) {
      phNodes[k].setAttribute("placeholder", t(phNodes[k].getAttribute("data-i18n-ph")));
    }

    var label = document.getElementById("langlabel");
    if (label) label.textContent = LABELS[lang];
    var menu = document.getElementById("langmenu");
    if (menu) {
      var btns = menu.querySelectorAll("[data-lang]");
      for (var b = 0; b < btns.length; b++) {
        btns[b].classList.toggle("on", btns[b].getAttribute("data-lang") === lang);
      }
    }

    for (var l = 0; l < listeners.length; l++) {
      try { listeners[l](lang); } catch (e) {}
    }
    try {
      document.dispatchEvent(new CustomEvent("dbfm:lang", { detail: { lang: lang } }));
    } catch (e) {}
  }

  function set(lang) {
    if (SUPPORTED.indexOf(lang) < 0) lang = "en";
    try { localStorage.setItem("dbfm-lang", lang); } catch (e) {}
    apply(lang);
  }

  function init() {
    var box = document.getElementById("langs");
    if (box) {
      var cur = document.getElementById("langcur");
      if (cur) {
        cur.addEventListener("click", function (e) {
          e.stopPropagation();
          box.classList.toggle("open");
          cur.setAttribute("aria-expanded", box.classList.contains("open") ? "true" : "false");
        });
      }
      var menu = document.getElementById("langmenu");
      if (menu) {
        menu.addEventListener("click", function (e) {
          var btn = e.target.closest ? e.target.closest("[data-lang]") : null;
          if (!btn) return;
          set(btn.getAttribute("data-lang"));
          box.classList.remove("open");
          if (cur) cur.setAttribute("aria-expanded", "false");
        });
      }
      document.addEventListener("click", function () { box.classList.remove("open"); });
      document.addEventListener("keydown", function (e) {
        if (e.key === "Escape") box.classList.remove("open");
      });
    }
    apply(detect());
  }

  window.DBFMi18n = {
    t: t,
    apply: apply,
    set: set,
    detect: detect,
    get lang() { return current; },
    onChange: function (fn) { if (typeof fn === "function") listeners.push(fn); }
  };

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", init);
  } else {
    init();
  }
})();
