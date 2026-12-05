/* Guide page translations — follows the site language. */
(function () {
  "use strict";
  var G = {
    en: {
      g_title: "Guide",
      g_lead: "How DBFM boots, installs, backs up and recovers the device.",
      g_s1_h: "Overview",
      g_s1_p: "DBFM is the boot manager for the ATS Mini (ESP32-S3 + SI4732). It runs before app0 and app1 and provides slot selection, updates, backup and settings tools.",
      g_s2_h: "Boot flow",
      g_s2_p: "Bootloader, then DBFM, then the selected app. DBFM boots the last used slot after a short countdown; if the image is missing or damaged it returns to the menu.",
      g_s3_h: "Slots and DES",
      g_s3_p: "app0 and app1 can hold different firmwares. Each slot uses its own settings NVS, so settings never mix. ACTIVE marks the current boot slot, STANDBY the other.",
      g_s4_h: "Install",
      g_s4_p: "Open the install page in Chrome or Edge and connect over a USB data cable. The bootloader, partition table and recovery are written together.",
      g_s4_note: "Chrome or Edge on desktop, plus a USB data cable.",
      g_s5_h: "Backup and restore",
      g_s5_p: "The backup page saves the full 16 MB flash and shows its SHA-256. Restore writes a saved image back from address 0x0.",
      g_s6_h: "Updates",
      g_s6_p: "Firmware is downloaded over Wi-Fi from DBFM OTA and written to a slot after verification. Updating from the device over USB is not supported.",
      g_s7_h: "Menu and controls",
      g_s7_p: "APP0, APP1, OTA, Partition and Settings.",
      g_s7_l1: "Turn the knob to move.",
      g_s7_l2: "Click to select.",
      g_s7_l3: "Hold to go back.",
      g_s8_h: "Web UI",
      g_s8_p: "On the same network the browser can manage files, NVS, backups and device status. Web login can be enabled.",
      g_s9_h: "Flash layout",
      g_s9_p: "Addresses for the 16 MB N16R8 layout.",
      g_s10_h: "Troubleshooting",
      g_s10_p: "EMPTY means the slot has no valid image. Write a firmware image or switch to the other slot.",
      g_s10_p2: "If the bootloader is damaged, enter USB download mode and rewrite the bootloader, partition table and recovery with esptool.",
      g_s11_h: "Notices",
      g_s11_p: "DBFM is released under the MIT License. The name is a project name, not a registered trademark; the project is not affiliated with other products and does not copy code or design from other projects."
    },
    ko: {
      g_title: "가이드",
      g_lead: "DBFM의 부팅, 설치, 백업, 복구 절차를 정리한 문서입니다.",
      g_s1_h: "개요",
      g_s1_p: "DBFM은 ATS Mini(ESP32-S3 + SI4732)의 부트 매니저입니다. app0/app1보다 먼저 실행되어 슬롯 선택, 업데이트, 백업, 설정 도구를 제공합니다.",
      g_s2_h: "부팅 흐름",
      g_s2_p: "부트로더 → DBFM → 선택한 앱 순서로 실행됩니다. 짧은 카운트다운 후 마지막으로 사용한 슬롯으로 부팅하며, 이미지가 없거나 손상되었으면 메뉴로 돌아옵니다.",
      g_s3_h: "슬롯과 DES",
      g_s3_p: "app0과 app1에 서로 다른 펌웨어를 둘 수 있습니다. 슬롯마다 settings NVS를 따로 사용해 설정이 섞이지 않습니다. ACTIVE는 현재 부팅 슬롯, STANDBY는 대기 슬롯입니다.",
      g_s4_h: "설치",
      g_s4_p: "Chrome 또는 Edge에서 설치 페이지를 열고 USB 데이터 케이블로 연결합니다. 부트로더, 파티션 테이블, 리커버리가 함께 기록됩니다.",
      g_s4_note: "데스크톱 Chrome/Edge와 USB 데이터 케이블이 필요합니다.",
      g_s5_h: "백업과 복원",
      g_s5_p: "백업 페이지에서 16MB 플래시 전체를 저장하고 SHA-256을 표시합니다. 복원은 저장한 이미지를 0x0부터 다시 기록합니다.",
      g_s6_h: "업데이트",
      g_s6_p: "DBFM OTA에서 Wi-Fi로 펌웨어를 내려받아 검증한 뒤 슬롯에 기록합니다. 기기에서 USB로 업데이트하는 방식은 지원하지 않습니다.",
      g_s7_h: "메뉴와 조작",
      g_s7_p: "APP0, APP1, OTA, Partition, Settings로 구성됩니다.",
      g_s7_l1: "노브를 돌려 이동합니다.",
      g_s7_l2: "눌러 선택합니다.",
      g_s7_l3: "길게 눌러 뒤로 갑니다.",
      g_s8_h: "웹 UI",
      g_s8_p: "같은 네트워크에서 브라우저로 파일, NVS, 백업, 기기 상태를 관리할 수 있습니다. 웹 로그인을 켤 수 있습니다.",
      g_s9_h: "플래시 구조",
      g_s9_p: "16MB N16R8 레이아웃 기준 주소입니다.",
      g_s10_h: "문제 해결",
      g_s10_p: "EMPTY는 해당 슬롯에 유효한 이미지가 없다는 뜻입니다. 펌웨어를 설치하거나 다른 슬롯으로 전환합니다.",
      g_s10_p2: "부트로더가 손상되었다면 USB 다운로드 모드에서 esptool로 부트로더, 파티션 테이블, 리커버리를 다시 기록합니다.",
      g_s11_h: "고지",
      g_s11_p: "DBFM은 MIT 라이선스로 배포됩니다. 이 이름은 프로젝트 이름이며 등록 상표가 아닙니다. 다른 제품과 제휴하지 않으며 다른 프로젝트의 코드나 디자인을 복제하지 않았습니다."
    },
    ja: {
      g_title: "ガイド",
      g_lead: "DBFM の起動、インストール、バックアップ、復旧手順をまとめたドキュメントです。",
      g_s1_h: "概要",
      g_s1_p: "DBFM は ATS Mini (ESP32-S3 + SI4732) のブートマネージャーです。app0/app1 より先に起動し、スロット選択、更新、バックアップ、設定ツールを提供します。",
      g_s2_h: "起動の流れ",
      g_s2_p: "ブートローダー → DBFM → 選択したアプリの順に実行されます。短いカウントダウンの後、最後に使ったスロットで起動し、イメージがない・壊れている場合はメニューに戻ります。",
      g_s3_h: "スロットと DES",
      g_s3_p: "app0 と app1 に別々のファームウェアを置けます。スロットごとに settings NVS を分けて使うため、設定は混ざりません。ACTIVE は現在の起動スロット、STANDBY は待機側です。",
      g_s4_h: "インストール",
      g_s4_p: "Chrome または Edge でインストールページを開き、USB データケーブルで接続します。ブートローダー、パーティションテーブル、リカバリーがまとめて書き込まれます。",
      g_s4_note: "デスクトップ版 Chrome/Edge と USB データケーブルが必要です。",
      g_s5_h: "バックアップと復元",
      g_s5_p: "バックアップページで 16MB 全体を保存し、SHA-256 を表示します。復元は保存したイメージを 0x0 から書き戻します。",
      g_s6_h: "アップデート",
      g_s6_p: "DBFM OTA で Wi-Fi からファームウェアを取得し、検証後にスロットへ書き込みます。本体からの USB 更新には対応していません。",
      g_s7_h: "メニューと操作",
      g_s7_p: "APP0、APP1、OTA、Partition、Settings で構成されます。",
      g_s7_l1: "ノブを回して移動します。",
      g_s7_l2: "押して選択します。",
      g_s7_l3: "長押しで戻ります。",
      g_s8_h: "Web UI",
      g_s8_p: "同じネットワークなら、ブラウザーからファイル、NVS、バックアップ、状態を管理できます。Web ログインも有効にできます。",
      g_s9_h: "フラッシュ構成",
      g_s9_p: "16MB N16R8 レイアウトのアドレスです。",
      g_s10_h: "トラブルシューティング",
      g_s10_p: "EMPTY はそのスロットに有効なイメージがない状態です。ファームウェアを書き込むか、別のスロットに切り替えます。",
      g_s10_p2: "ブートローダーが壊れた場合は、USB ダウンロードモードで esptool を使い、ブートローダー、パーティションテーブル、リカバリーを書き直します。",
      g_s11_h: "表記",
      g_s11_p: "DBFM は MIT ライセンスで公開されています。名称はプロジェクト名であり登録商標ではありません。他の製品と提携せず、他のプロジェクトのコードやデザインを複製していません。"
    },
    zh: {
      g_title: "指南",
      g_lead: "DBFM 的启动、安装、备份与恢复流程说明。",
      g_s1_h: "概述",
      g_s1_p: "DBFM 是 ATS Mini（ESP32-S3 + SI4732）的引导管理器。它先于 app0/app1 启动，提供槽位选择、更新、备份和设置工具。",
      g_s2_h: "启动流程",
      g_s2_p: "依次为引导程序 → DBFM → 所选应用。短暂倒计时后从上次使用的槽位启动；镜像缺失或损坏时返回菜单。",
      g_s3_h: "槽位与 DES",
      g_s3_p: "app0 与 app1 可放置不同固件。每个槽位使用独立的 settings NVS，设置不会混淆。ACTIVE 表示当前启动槽位，STANDBY 为另一槽位。",
      g_s4_h: "安装",
      g_s4_p: "在 Chrome 或 Edge 中打开安装页，用 USB 数据线连接。引导程序、分区表和恢复系统会一起写入。",
      g_s4_note: "需要桌面版 Chrome/Edge 和 USB 数据线。",
      g_s5_h: "备份与恢复",
      g_s5_p: "备份页保存完整 16MB 闪存并显示 SHA-256。恢复会把保存的镜像从 0x0 写回。",
      g_s6_h: "更新",
      g_s6_p: "通过 DBFM OTA 从 Wi-Fi 下载固件，校验后写入槽位。不支持在设备上通过 USB 更新。",
      g_s7_h: "菜单与操作",
      g_s7_p: "由 APP0、APP1、OTA、Partition、Settings 组成。",
      g_s7_l1: "旋转旋钮移动。",
      g_s7_l2: "按下选择。",
      g_s7_l3: "长按返回。",
      g_s8_h: "网页 UI",
      g_s8_p: "在同一网络中，可用浏览器管理文件、NVS、备份和设备状态。可启用网页登录。",
      g_s9_h: "闪存结构",
      g_s9_p: "以下为 16MB N16R8 布局的地址。",
      g_s10_h: "故障排查",
      g_s10_p: "EMPTY 表示该槽位没有有效镜像。请写入固件或切换到另一槽位。",
      g_s10_p2: "若引导程序损坏，进入 USB 下载模式，用 esptool 重新写入引导程序、分区表和恢复系统。",
      g_s11_h: "声明",
      g_s11_p: "DBFM 以 MIT 许可证发布。名称是项目名称，并非注册商标；本项目与其他产品无关联，也未复制其他项目的代码或设计。"
    },
    ru: {
      g_title: "Руководство",
      g_lead: "Как DBFM загружается, устанавливается, делает резервную копию и восстанавливает устройство.",
      g_s1_h: "Обзор",
      g_s1_p: "DBFM — загрузочный менеджер для ATS Mini (ESP32-S3 + SI4732). Он запускается раньше app0/app1 и предоставляет выбор слота, обновления, резервное копирование и инструменты настроек.",
      g_s2_h: "Порядок загрузки",
      g_s2_p: "Загрузчик → DBFM → выбранное приложение. После короткого отсчёта DBFM запускает последний использованный слот; если образ отсутствует или повреждён, возвращается в меню.",
      g_s3_h: "Слоты и DES",
      g_s3_p: "app0 и app1 могут содержать разные прошивки. У каждого слота свой settings NVS, поэтому настройки не смешиваются. ACTIVE — текущий слот загрузки, STANDBY — второй.",
      g_s4_h: "Установка",
      g_s4_p: "Откройте страницу установки в Chrome или Edge и подключите устройство кабелем USB для передачи данных. Загрузчик, таблица разделов и восстановление записываются вместе.",
      g_s4_note: "Нужны Chrome или Edge на компьютере и кабель USB для передачи данных.",
      g_s5_h: "Резервная копия и восстановление",
      g_s5_p: "Страница сохраняет все 16 МБ flash и показывает SHA-256. Восстановление записывает сохранённый образ обратно с адреса 0x0.",
      g_s6_h: "Обновления",
      g_s6_p: "Прошивка загружается по Wi-Fi через DBFM OTA и после проверки записывается в слот. Обновление с устройства по USB не поддерживается.",
      g_s7_h: "Меню и управление",
      g_s7_p: "APP0, APP1, OTA, Partition и Settings.",
      g_s7_l1: "Поверните ручку, чтобы перемещаться.",
      g_s7_l2: "Нажмите для выбора.",
      g_s7_l3: "Удерживайте, чтобы вернуться.",
      g_s8_h: "Веб-интерфейс",
      g_s8_p: "В той же сети браузер позволяет управлять файлами, NVS, резервными копиями и состоянием устройства. Можно включить вход в веб-интерфейс.",
      g_s9_h: "Структура flash",
      g_s9_p: "Адреса для раскладки 16 МБ N16R8.",
      g_s10_h: "Неполадки",
      g_s10_p: "EMPTY означает, что в слоте нет действительного образа. Запишите прошивку или переключитесь на другой слот.",
      g_s10_p2: "Если загрузчик повреждён, войдите в режим USB-загрузки и перезапишите загрузчик, таблицу разделов и восстановление через esptool.",
      g_s11_h: "Уведомления",
      g_s11_p: "DBFM распространяется по лицензии MIT. Название является именем проекта, а не зарегистрированным товарным знаком; проект не связан с другими продуктами и не копирует их код или дизайн."
    }
  };

  function pick() {
    var saved = null;
    try { saved = localStorage.getItem("dbfm-lang"); } catch (e) {}
    if (saved && G[saved]) return saved;
    var list = (navigator.languages && navigator.languages.length)
      ? navigator.languages : [navigator.language || "en"];
    for (var i = 0; i < list.length; i++) {
      var n = String(list[i] || "").toLowerCase().split("-")[0];
      if (n === "zh") return "zh";
      if (G[n]) return n;
    }
    return "en";
  }

  function apply(lang) {
    if (!G[lang]) lang = "en";
    document.documentElement.lang = lang === "zh" ? "zh-CN" : lang;
    var nodes = document.querySelectorAll("[data-g]");
    for (var i = 0; i < nodes.length; i++) {
      var v = G[lang][nodes[i].getAttribute("data-g")];
      if (v != null) nodes[i].textContent = v;
    }
    document.title = "DBFM — " + G[lang].g_title;
  }

  document.addEventListener("dbfm:lang", function (e) {
    if (e && e.detail && e.detail.lang) apply(e.detail.lang);
  });

  var start = (window.DBFMi18n && window.DBFMi18n.lang) ? window.DBFMi18n.lang : pick();
  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", function () {
      apply((window.DBFMi18n && window.DBFMi18n.lang) || pick());
    });
  } else {
    apply(start);
  }
})();
