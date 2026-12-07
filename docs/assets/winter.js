/* Light December theme: snow behind the content, a small light string under
 * the header and a faint warm glow. Runs only in December and respects
 * prefers-reduced-motion.
 */
(function () {
  "use strict";
  if (new Date().getMonth() !== 11) return;
  if (window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches) return;

  var light = document.documentElement.getAttribute("data-theme") === "light";
  var style = document.createElement("style");
  style.textContent =
    "header{border-bottom-color:" + (light ? "rgba(210,160,110,.45)" : "rgba(255,190,120,.30)") + "!important}" +
    "main,footer{position:relative;z-index:1}" +
    "#winter-snow{position:fixed;inset:0;z-index:0;pointer-events:none}" +
    "#winter-lights{position:fixed;left:0;right:0;height:22px;z-index:21;pointer-events:none}" +
    ".winter-warm{position:fixed;inset:0;z-index:0;pointer-events:none;" +
    "background:radial-gradient(45% 35% at 85% -5%,rgba(255,170,90," + (light ? ".05" : ".07") + "),transparent 70%)," +
    "radial-gradient(40% 30% at 5% -8%,rgba(120,220,160,.05),transparent 70%)}";
  document.head.appendChild(style);

  var warm = document.createElement("div");
  warm.className = "winter-warm";
  document.body.appendChild(warm);

  var cv = document.createElement("canvas");
  cv.id = "winter-snow";
  document.body.appendChild(cv);
  var ctx = cv.getContext("2d");

  var lights = document.createElement("canvas");
  lights.id = "winter-lights";
  document.body.appendChild(lights);
  var lctx = lights.getContext("2d");

  var flakes = [];
  var W = 0, H = 0, DPR = 1, LW = 0, LH = 22, LTOP = 52;
  var PALETTE = light
    ? ["#8fb8dd", "#8fb8dd", "#7aa7cf", "#b58f8f", "#8fb89a"]
    : ["#dcecff", "#dcecff", "#dcecff", "#ffd9a0", "#ffb3b3", "#b8ffcc"];
  var BULBS = ["#ffb347", "#ff6b6b", "#7bd88f", "#ffe08a", "#8fc7ff"];

  function hash(n) {
    var x = Math.sin(n * 127.1) * 43758.5453;
    return x - Math.floor(x);
  }

  function resize() {
    DPR = Math.min(window.devicePixelRatio || 1, 2);
    W = window.innerWidth;
    H = window.innerHeight;
    cv.width = Math.floor(W * DPR);
    cv.height = Math.floor(H * DPR);
    cv.style.width = W + "px";
    cv.style.height = H + "px";
    ctx.setTransform(DPR, 0, 0, DPR, 0, 0);

    var hd = document.querySelector("header");
    LTOP = hd ? Math.max(0, hd.getBoundingClientRect().bottom - 11) : 52;
    LW = W;
    lights.width = Math.floor(LW * DPR);
    lights.height = Math.floor(LH * DPR);
    lights.style.top = LTOP + "px";
    lctx.setTransform(DPR, 0, 0, DPR, 0, 0);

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
        c: PALETTE[Math.floor(Math.random() * PALETTE.length)]
      });
    }
  }

  function drawLights(t) {
    lctx.clearRect(0, 0, LW, LH);
    var step = 36;
    var count = Math.max(8, Math.floor(LW / step));
    var startX = (LW - (count - 1) * step) / 2;
    var y = 11;
    var sag = 5;

    // Wire with a slight sag between the bulbs.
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
        var mx = (px + bx) / 2;
        var my = (py + by) / 2 + 3;
        lctx.quadraticCurveTo(mx, my, bx, by);
      }
    }
    lctx.stroke();

    for (var j = 0; j < count; j++) {
      var col = BULBS[j % BULBS.length];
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
    lctx.globalAlpha = 1;
    lctx.shadowBlur = 0;
  }

  var last = 0;
  function tick(t) {
    if (!last) last = t;
    var dt = Math.min((t - last) / 1000, 0.05);
    last = t;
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
    requestAnimationFrame(tick);
  }

  window.addEventListener("resize", resize);
  resize();
  requestAnimationFrame(tick);
})();

