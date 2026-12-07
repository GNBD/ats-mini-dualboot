/* Language-aware December theme.
 *
 * ko/en : classic multicolour lights
 * ja    : red/gold lights (year end / New Year)
 * zh    : snow only, faint warm red glow
 * ru    : gold/white lights with a star, runs through Orthodox Christmas
 *         (7 January) until 14 January
 *
 * December only (ru also in early January). Respects prefers-reduced-motion.
 */
(function () {
  "use strict";
  if (window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches) return;

  var PROFILES = {
    def: {
      bulbs: ["#ffb347", "#ff6b6b", "#7bd88f", "#ffe08a", "#8fc7ff"],
      palette: ["#dcecff", "#dcecff", "#dcecff", "#ffd9a0", "#ffb3b3", "#b8ffcc"],
      lights: true, star: false, warm: "rgba(255,170,90,.08)"
    },
    ja: {
      bulbs: ["#ff6b6b", "#ffd166", "#fff3d6", "#ff9e7a"],
      palette: ["#ffffff", "#ffe6b0", "#ffd0d0", "#dcecff"],
      lights: true, star: false, warm: "rgba(220,120,90,.07)"
    },
    zh: {
      bulbs: [], palette: ["#dcecff", "#cfe6ff", "#ffd9d0"],
      lights: false, star: false, warm: "rgba(220,90,70,.06)"
    },
    ru: {
      bulbs: ["#ffd166", "#ffffff", "#8fc7ff", "#ffe6b0"],
      palette: ["#ffffff", "#ffe6b0", "#bcd9ff", "#ffffff"],
      lights: true, star: true, warm: "rgba(255,200,110,.09)"
    }
  };

  var dom = null;
  var running = false, raf = 0, last = 0;
  var palette = PROFILES.def.palette;
  var bulbs = PROFILES.def.bulbs;
  var star = false;
  var BULB_COLORS = bulbs;

  function currentLang() {
    var l = "";
    try { l = localStorage.getItem("dbfm-lang") || localStorage.getItem("ats-inst-lang") || ""; } catch (e) {}
    if (!l) l = document.documentElement.lang || "";
    return String(l).toLowerCase().slice(0, 2);
  }

  function profileFor(lang) {
    if (lang === "ja") return PROFILES.ja;
    if (lang === "zh") return PROFILES.zh;
    if (lang === "ru") return PROFILES.ru;
    return PROFILES.def;
  }

  function isActive(lang) {
    var d = new Date();
    var m = d.getMonth();
    if (m === 11) return true;
    if (m === 0 && lang === "ru" && d.getDate() <= 14) return true;
    return false;
  }

  function buildDom() {
    var style = document.createElement("style");
    style.textContent =
      "header{border-bottom-color:rgba(255,190,120,.30)!important}" +
      "main,footer{position:relative;z-index:1}" +
      "#winter-snow{position:fixed;inset:0;z-index:0;pointer-events:none}" +
      "#winter-lights{position:fixed;left:0;right:0;height:22px;z-index:21;pointer-events:none}" +
      "#winter-decor{position:fixed;inset:0;z-index:0;pointer-events:none;overflow:hidden}" +
      "#winter-decor svg{position:absolute;display:block}" +
      "";
    document.head.appendChild(style);

    var warm = document.createElement("div");
    warm.style.cssText = "position:fixed;inset:0;z-index:0;pointer-events:none;" +
      "background:radial-gradient(45% 35% at 85% -5%," + PROFILES.def.warm + ",transparent 70%)," +
      "radial-gradient(40% 30% at 5% -8%,rgba(120,220,160,.05),transparent 70%)";
    document.body.appendChild(warm);

    var cv = document.createElement("canvas");
    cv.id = "winter-snow";
    document.body.appendChild(cv);
    var ctx = cv.getContext("2d");

    var lights = document.createElement("canvas");
    lights.id = "winter-lights";
    document.body.appendChild(lights);
    var lctx = lights.getContext("2d");

    var decor = document.createElement("div");
    decor.id = "winter-decor";
    document.body.appendChild(decor);

    dom = { warm: warm, cv: cv, ctx: ctx, lights: lights, lctx: lctx, decor: decor };
  }

  var TREE = "M50 4 L79 44 H64 L86 82 H69 L94 122 H6 L31 82 H14 L36 44 H21 Z";
  var TRUNK = "M44 122 h12 v18 h-12 Z";

  function makeTree(h, star) {
    var svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
    svg.setAttribute("viewBox", "0 0 100 145");
    svg.setAttribute("height", h);
    svg.setAttribute("width", Math.round(h * 0.69));
    svg.innerHTML =
      '<path d="' + TREE + '" fill="currentColor"/>' +
      '<path d="' + TRUNK + '" fill="currentColor" opacity=".7"/>' +
      (star ? '<circle cx="50" cy="6" r="4" fill="#ffd166"/>' : '');
    return svg;
  }

  function makeHouse(h, lit) {
    var svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
    svg.setAttribute("viewBox", "0 0 120 100");
    svg.setAttribute("height", h);
    svg.setAttribute("width", Math.round(h * 1.2));
    svg.innerHTML =
      '<path d="M12 44 h96 v52 h-96 Z" fill="currentColor"/>' +
      '<path d="M2 46 L60 6 L118 46 Z" fill="currentColor"/>' +
      '<path d="M6 44 L60 8 L114 44" fill="none" stroke="rgba(220,240,255,.28)" stroke-width="3"/>' +
      '<rect x="30" y="62" width="16" height="16" rx="2" fill="#ffd166" opacity="' + (lit ? ".85" : ".45") + '"/>' +
      '<rect x="72" y="62" width="16" height="16" rx="2" fill="#ffd166" opacity="' + (lit ? ".7" : ".35") + '"/>';
    return svg;
  }

  function buildDecor(light, p) {
    var d = dom.decor;
    d.innerHTML = "";
    var w = window.innerWidth;
    if (light) return;
    else {
      if (w < 900) return;
      var t1 = makeTree(240, p.star); t1.style.left = "-40px"; t1.style.bottom = "30px";
      var t2 = makeTree(165, false); t2.style.right = "5%"; t2.style.bottom = "110px";
      var t3 = makeTree(100, false); t3.style.right = "14%"; t3.style.top = "42%";
      d.appendChild(t1); d.appendChild(t2); d.appendChild(t3);
      var h1 = makeHouse(96, true); h1.style.left = "118px"; h1.style.bottom = "10px";
      var h2 = makeHouse(74, false); h2.style.left = "246px"; h2.style.bottom = "6px";
      var h3 = makeHouse(66, true); h3.style.right = "9%"; h3.style.bottom = "34px";
      d.appendChild(h1); d.appendChild(h2); d.appendChild(h3);
      d.style.color = "#9fd8c0";
      d.style.opacity = ".08";
    }
  }

  var flakes = [];
  var W = 0, H = 0, DPR = 1, LW = 0, LH = 22;

  function hash(n) {
    var x = Math.sin(n * 127.1) * 43758.5453;
    return x - Math.floor(x);
  }

  function resize() {
    if (!dom) return;
    var ctx = dom.ctx;
    DPR = Math.min(window.devicePixelRatio || 1, 2);
    W = window.innerWidth;
    H = window.innerHeight;
    dom.cv.width = Math.floor(W * DPR);
    dom.cv.height = Math.floor(H * DPR);
    dom.cv.style.width = W + "px";
    dom.cv.style.height = H + "px";
    ctx.setTransform(DPR, 0, 0, DPR, 0, 0);

    var hd = document.querySelector("header");
    var top = hd ? Math.max(0, hd.getBoundingClientRect().bottom - 11) : 52;
    LW = W;
    dom.lights.width = Math.floor(LW * DPR);
    dom.lights.height = Math.floor(LH * DPR);
    dom.lights.style.top = top + "px";
    dom.lctx.setTransform(DPR, 0, 0, DPR, 0, 0);

    var n = Math.max(24, Math.min(70, Math.round(W / 22)));
    flakes = [];
    for (var i = 0; i < n; i++) {
      flakes.push({
        x: Math.random() * W,
        y: Math.random() * H,
        r: 0.9 + Math.random() * 2.6,
        vy: 8 + Math.random() * 20,
        vx: -6 + Math.random() * 12,
        a: 0.14 + Math.random() * 0.28,
        c: palette[Math.floor(Math.random() * palette.length)]
      });
    }
  }

  function drawLights(t) {
    var lctx = dom.lctx;
    lctx.clearRect(0, 0, LW, LH);
    if (!bulbs.length) return;

    var step = 36;
    var count = Math.max(8, Math.floor(LW / step));
    var startX = (LW - (count - 1) * step) / 2;
    var y = 11, sag = 5;

    lctx.strokeStyle = "rgba(220,235,255,.30)";
    lctx.lineWidth = 1.1;
    lctx.beginPath();
    for (var i = 0; i < count; i++) {
      var bx = startX + i * step;
      var by = y + Math.sin((i / count) * Math.PI) * -sag + sag;
      if (i === 0) lctx.moveTo(bx, by);
      else {
        var px = startX + (i - 1) * step;
        var py = y + Math.sin(((i - 1) / count) * Math.PI) * -sag + sag;
        lctx.quadraticCurveTo((px + bx) / 2, (py + by) / 2 + 3, bx, by);
      }
    }
    lctx.stroke();

    for (var j = 0; j < count; j++) {
      var col = BULB_COLORS[j % BULB_COLORS.length];
      var phase = hash(j + 1) * 6.28;
      var tw = 0.5 + 0.5 * Math.sin(t / 650 + phase);
      var cy = y + Math.sin((j / count) * Math.PI) * -sag + sag;
      var r = 2.4 + 0.6 * tw;
      lctx.globalAlpha = 0.7 + 0.3 * tw;
      lctx.shadowBlur = 16;
      lctx.shadowColor = col;
      lctx.fillStyle = col;
      lctx.beginPath();
      lctx.arc(startX + j * step, cy + 2, r, 0, 6.2832);
      lctx.fill();
      lctx.shadowBlur = 4;
      lctx.fillStyle = "#ffffff";
      lctx.globalAlpha = 0.55 + 0.35 * tw;
      lctx.beginPath();
      lctx.arc(startX + j * step - r * 0.3, cy + 2 - r * 0.35, r * 0.32, 0, 6.2832);
      lctx.fill();
    }

    if (star) {
      var sx = LW / 2, sy = 9;
      lctx.globalAlpha = 0.95;
      lctx.shadowBlur = 18;
      lctx.shadowColor = "#ffe08a";
      lctx.fillStyle = "#ffe08a";
      lctx.beginPath();
      for (var k = 0; k < 8; k++) {
        var ang = k * Math.PI / 4 - Math.PI / 2;
        var rr = (k % 2 === 0) ? 6 : 2.4;
        var xx = sx + Math.cos(ang) * rr;
        var yy = sy + Math.sin(ang) * rr;
        if (k === 0) lctx.moveTo(xx, yy);
        else lctx.lineTo(xx, yy);
      }
      lctx.closePath();
      lctx.fill();
    }
    lctx.globalAlpha = 1;
    lctx.shadowBlur = 0;
  }

  function tick(t) {
    if (!running) return;
    if (!last) last = t;
    var dt = Math.min((t - last) / 1000, 0.05);
    last = t;
    var ctx = dom.ctx;
    ctx.clearRect(0, 0, W, H);
    for (var i = 0; i < flakes.length; i++) {
      var f = flakes[i];
      f.y += f.vy * dt;
      f.x += f.vx * dt;
      if (f.y > H + 4) { f.y = -4; f.x = Math.random() * W; }
      if (f.x < -4) f.x = W + 4;
      else if (f.x > W + 4) f.x = -4;
      ctx.globalAlpha = f.a;
      ctx.fillStyle = f.c;
      ctx.beginPath();
      ctx.arc(f.x, f.y, f.r, 0, 6.2832);
      ctx.fill();
    }
    ctx.globalAlpha = 1;
    drawLights(t);
    raf = requestAnimationFrame(tick);
  }

  function apply() {
    var lang = currentLang();
    var p = profileFor(lang);
    var on = isActive(lang);
    var light = document.documentElement.getAttribute("data-theme") === "light";

    if (!dom) buildDom();
    dom.cv.style.display = on ? "block" : "none";
    dom.lights.style.display = (on && p.lights) ? "block" : "none";
    dom.warm.style.opacity = on ? "1" : "0";
    dom.decor.style.display = on ? "block" : "none";
    if (!on) {
      running = false;
      if (raf) { cancelAnimationFrame(raf); raf = 0; }
      return;
    }

    palette = light
      ? ["#8fb8dd", "#8fb8dd", "#7aa7cf", "#9a8fb5"]
      : p.palette;
    bulbs = p.bulbs;
    star = p.star;
    BULB_COLORS = p.bulbs;
    dom.warm.style.background =
      "radial-gradient(45% 35% at 85% -5%," + p.warm + ",transparent 70%)," +
      "radial-gradient(40% 30% at 5% -8%,rgba(120,220,160,.05),transparent 70%)";

    buildDecor(light, p);

    resize();
    if (!running) {
      running = true;
      last = 0;
      raf = requestAnimationFrame(tick);
    }
  }

  window.addEventListener("resize", function () {
    if (!running) return;
    resize();
    var p = profileFor(currentLang());
    buildDecor(document.documentElement.getAttribute("data-theme") === "light", p);
  });
  document.addEventListener("dbfm:lang", apply);
  apply();
})();



