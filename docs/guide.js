"use strict";
const $ = (s) => document.querySelector(s),
  all = (s) => document.querySelectorAll(s);
const stages = ["cutaway", "particles", "mesh", "lighting", "lcd"];
const names = ["Cutaway", "Particles", "Mesh", "Lighting", "LCD"];
const details = [
  "",
  "14,476 particles · 20 ms intervals",
  "2,400 distances · 40 ms intervals",
  "Surface direction → 128 × 128 light map",
  "320 × 240 pixels · RGB565",
];
const state = { mode: 0, top: false, time: 300, rate: 0.25 };
const scene = $("#scene"),
  ctx = scene.getContext("2d"),
  clock = $("#clock"),
  play = $("#play"),
  audio = $("audio");
const clamp = (v, m) => Math.min(m, Math.max(0, v));
let lab,
  device,
  trace,
  probe,
  area,
  playing = false,
  request,
  start,
  elapsed;
const legend = $("#legend"),
  legendBase = legend.innerHTML;
const glyph = (active) => (active ? "M5 4h5v16H5zM14 4h5v16h-5z" : "M6 3L21 12 6 21Z");
function refresh() {
  all("[data-mode]").forEach((b) => {
    const on = Number(b.dataset.mode) === state.mode;
    b.setAttribute("aria-expanded", on);
    document.getElementById(b.getAttribute("aria-controls")).hidden = !on;
  });
  all("[data-angle]").forEach((b) =>
    b.setAttribute("aria-pressed", Number(b.dataset.angle) === Number(state.top)),
  );
  $("#stage-name").textContent = names[state.mode];
  legend.classList.toggle("single", state.mode !== 0);
  if (state.mode) legend.textContent = details[state.mode];
  else legend.innerHTML = legendBase;
  scene.style.cursor = state.mode === 3 ? "crosshair" : "default";
  scene.setAttribute(
    "aria-label",
    state.mode
      ? names[state.mode] + " · " + details[state.mode]
      : "One silhouette shown as particles, mesh and glossy pixels",
  );
  $("#rate").textContent = state.rate + "×";
  draw();
}
function save() {
  const q = new URLSearchParams({
    stage: stages[state.mode],
    view: state.top ? "top" : "angled",
    ms: state.time,
    speed: state.rate,
  });
  if (state.mode === 3 && probe) {
    q.set("x", Math.round(probe[0]));
    q.set("y", Math.round(probe[1]));
  }
  history.replaceState(null, "", "#" + q);
}
function restore() {
  const q = new URLSearchParams(location.hash.slice(1));
  state.mode = Math.max(0, stages.indexOf(q.get("stage")));
  state.top = q.get("view") === "top";
  let ms = Number(q.get("ms") ?? 300);
  state.time = Number.isFinite(ms) ? clamp(Math.round(ms), 1200) : 300;
  state.rate = [0.25, 0.5, 1].includes(Number(q.get("speed"))) ? Number(q.get("speed")) : 0.25;
  probe = null;
  if (state.mode === 3 && q.has("x") && q.has("y")) {
    const x = Number(q.get("x")),
      y = Number(q.get("y"));
    if (Number.isFinite(x) && Number.isFinite(y)) probe = [clamp(x, 319), clamp(y, 239)];
  }
  startAtZero = !q.has("ms");
  stop();
  refresh();
}
function draw() {
  clock.value = state.time;
  clock.style.setProperty("--progress", state.time / 12 + "%");
  $("#time").textContent = state.time + " ms";
  clock.setAttribute("aria-valuetext", state.time + " milliseconds");
  if (!lab) return;
  const w = scene.clientWidth,
    h = scene.clientHeight,
    dpr = Math.min(2.5, window.devicePixelRatio || 1);
  if (!w || !h) return;
  if (scene.width !== Math.round(w * dpr) || scene.height !== Math.round(h * dpr)) {
    scene.width = Math.round(w * dpr);
    scene.height = Math.round(h * dpr);
  }
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  if (state.mode === 1) lab.geometry(state.time, state.top);
  else lab.raster(state.time, state.top, state.mode);
  paint(w, h);
}
function paint(w, h) {
  const { mode, top, time } = state;
  const s =
    mode === 4 ? (h - 12) / 240 : Math.min(w / (mode === 3 ? 404 : 250), (h - 10) / (top ? 220 : 174));
  const x = (mode === 3 ? w * 0.31 : w * 0.5) - 160 * s,
    y = h / 2 - (mode === 4 ? 120 : top ? 118 : 115) * s;
  const cut = mode === 0,
    left = w / 2 - 31 * s,
    right = w / 2 + 31 * s;
  area = { x, y, s };
  ctx.clearRect(0, 0, w, h);
  function layer(l, r, drawLayer) {
    ctx.save();
    ctx.beginPath();
    ctx.rect(l, 0, r - l, h);
    ctx.clip();
    drawLayer();
    ctx.restore();
  }
  if (cut || mode === 1)
    layer(0, cut ? left : w, () => {
      ctx.translate(x, y);
      ctx.scale(s, s);
      lab.cloud(ctx, time, cut);
    });
  if (cut || mode === 2)
    layer(cut ? left : 0, cut ? right : w, () => ctx.drawImage(lab.mesh, x, y, 320 * s, 240 * s));
  if (cut || mode === 3)
    layer(cut ? right : 0, w, () => {
      ctx.shadowColor = "rgba(36,40,34,.23)";
      ctx.shadowBlur = 11;
      ctx.shadowOffsetY = 6;
      ctx.drawImage(lab.clean, x, y, 320 * s, 240 * s);
    });
  if (cut) {
    for (const boundary of [left, right]) {
      ctx.beginPath();
      ctx.moveTo(boundary, 8);
      ctx.lineTo(boundary, h - 8);
      ctx.lineWidth = 1;
      ctx.strokeStyle = "#8f9694";
      ctx.stroke();
    }
  }
  if (mode === 3) lighting(w, h);
  if (mode === 4) {
    ctx.save();
    ctx.imageSmoothingEnabled = false;
    ctx.fillStyle = "#30312f";
    ctx.fillRect(x - 4, y - 4, 320 * s + 8, 240 * s + 8);
    ctx.drawImage(lab.screen, x, y, 320 * s, 240 * s);
    ctx.restore();
  }
}
// Trace the nearest visible pixel to the actual lighting table index.
function lighting(w, h) {
  const { sample, pixels } = lab;
  const sz = w * 0.3,
    cx = w * 0.811,
    cy = h / 2;
  const [xr, yr] = probe || [138, state.top ? 93 : 108];
  let best = Infinity,
    j = 0;
  for (let i = 0; i < sample.length; i++) {
    if (sample[i] < 0) continue;
    const distance = (xr - (i % 320)) ** 2 + (yr - Math.floor(i / 320)) ** 2;
    const bias = probe ? 0 : 240 * (1 - (pixels[i] & 255) / 255);
    if (distance + bias < best) {
      best = distance + bias;
      j = i;
    }
  }
  const slot = sample[j],
    a = area.x + ((j % 320) + 0.5) * area.s,
    b = area.y + (Math.floor(j / 320) + 0.5) * area.s;
  const u = cx - sz / 2 + (((slot % 128) + 0.5) * sz) / 128,
    v = cy - sz / 2 + ((Math.floor(slot / 128) + 0.5) * sz) / 128;
  ctx.save();
  ctx.beginPath();
  ctx.arc(cx, cy, (sz * 63) / 128, 0, 6.284);
  ctx.clip();
  ctx.drawImage(lab.lut, cx - sz / 2, cy - sz / 2, sz, sz);
  ctx.restore();
  ctx.lineWidth = 1.5;
  ctx.strokeStyle = "#ff5b13";
  ctx.beginPath();
  ctx.moveTo(a, b);
  ctx.lineTo(u, v);
  ctx.stroke();
  for (let [x, y] of [
    [a, b],
    [u, v],
  ]) {
    ctx.beginPath();
    ctx.arc(x, y, 6, 0, Math.PI * 2);
    ctx.strokeStyle = "#fff";
    ctx.lineWidth = 4;
    ctx.stroke();
    ctx.strokeStyle = "#ff5b13";
    ctx.lineWidth = 2;
    ctx.stroke();
    ctx.fillStyle =
      "rgb(" +
      (pixels[j] & 255) +
      "," +
      ((pixels[j] >> 8) & 255) +
      "," +
      ((pixels[j] >> 16) & 255) +
      ")";
    ctx.fill();
  }
  legend.textContent =
    "Pixel " +
    (j % 320) +
    ", " +
    Math.floor(j / 320) +
    " → Map " +
    (slot % 128) +
    ", " +
    Math.floor(slot / 128);
}
scene.onpointermove = scene.onpointerdown = (e) => {
  if (!lab || state.mode !== 3 || !area) return;
  const r = scene.getBoundingClientRect();
  if (e.clientX - r.left > r.width * 0.64) return;
  probe = [(e.clientX - r.left - area.x) / area.s, (e.clientY - r.top - area.y) / area.s];
  paint(r.width, r.height);
};
function stop() {
  playing = false;
  cancelAnimationFrame(request);
  play.querySelector("path").setAttribute("d", glyph(false));
  play.setAttribute("aria-label", "Play pulse");
}
function tick(now) {
  state.time = clamp(Math.round(elapsed + Math.max(0, now - start) * state.rate), 1200);
  draw();
  if (state.time === 1200) {
    stop();
    save();
  } else request = requestAnimationFrame(tick);
}
let startAtZero = true;
play.onclick = () => {
  if (playing) {
    stop();
    save();
    return;
  }
  audio.pause();
  if (startAtZero || state.time === 1200) state.time = 0;
  startAtZero = false;
  start = performance.now();
  elapsed = state.time;
  playing = true;
  play.querySelector("path").setAttribute("d", glyph(true));
  play.setAttribute("aria-label", "Pause pulse");
  request = requestAnimationFrame(tick);
};
clock.oninput = () => {
  startAtZero = false;
  stop();
  state.time = Number(clock.value);
  draw();
};
clock.onchange = save;
$("#rate").onclick = () => {
  state.rate = state.rate === 1 ? 0.25 : state.rate * 2;
  elapsed = state.time;
  start = performance.now();
  refresh();
  save();
};
all("[data-angle]").forEach(
  (b) =>
    (b.onclick = () => {
      probe = null;
      state.top = !!Number(b.dataset.angle);
      refresh();
      save();
    }),
);
all("[data-mode]").forEach(
  (b) =>
    (b.onclick = () => {
      state.mode = Number(b.dataset.mode);
      probe = null;
      refresh();
      save();
      if (matchMedia("(max-width:780px)").matches && scene.getBoundingClientRect().top < 0)
        $(".lab").scrollIntoView({
          block: "start",
          behavior: matchMedia("(prefers-reduced-motion:reduce)").matches ? "instant" : "smooth",
        });
    }),
);
let notice;
$("#share").onclick = async () => {
  save();
  try {
    await navigator.clipboard.writeText(location.href);
    $("#share span").textContent = "Copied";
    clearTimeout(notice);
    notice = setTimeout(() => ($("#share span").textContent = "Copy link"), 2000);
  } catch {
    window.prompt("Copy this view", location.href);
  }
};
// This is a trace of the published firmware running the project's test loop.
// Reconstruct the display from measured blend, phase and angle at audio time.
let musicTask,
  lastFrame = -1;
const meters = Array.from(all("#meters span"));
function musicFrame() {
  const index = Math.min(599, Math.floor(audio.currentTime / 0.016));
  if (index !== lastFrame) {
    lastFrame = index;
    const i = 7 * index;
    meters.forEach((el, k) => el.style.setProperty("--level", clamp(trace[i + k], 1) * 100 + "%"));
    device.raster(trace[i + 4] * 40, false, 4, trace[i + 5], trace[i + 6]);
    $("#lcd").getContext("2d").drawImage(device.screen, 0, 0);
  }
  if (!audio.paused && !audio.ended) musicTask = requestAnimationFrame(musicFrame);
}
function audioState() {
  const active = !audio.paused && !audio.ended;
  $("#listen span").textContent = active
    ? "Pause beat"
    : audio.currentTime && !audio.ended
      ? "Resume beat"
      : "Play test beat";
  $("#listen path").setAttribute("d", glyph(active));
  cancelAnimationFrame(musicTask);
  musicFrame();
}
audio.onplay = audio.onended = audio.onpause = audioState;
$("#listen").onclick = async () => {
  if (!audio.paused) {
    audio.pause();
    return;
  }
  stop();
  save();
  try {
    await audio.play();
  } catch {
    $("#audio-status").textContent = "Playback unavailable. Open groove.wav to hear the sample.";
  }
};
restore();
window.addEventListener("hashchange", restore);
new ResizeObserver(draw).observe(scene);
loadField()
  .then((bytes) => {
    lab = renderer(bytes);
    device = renderer(bytes);
    trace = new Float32Array(bytes, 2906300, 4200);
    draw();
    musicFrame();
    $("#loading").hidden = true;
    play.disabled = false;
    $("#listen").disabled = false;
  })
  .catch((error) => {
    console.error(error);
    $("#loading").textContent = "Could not load the simulation. Try refreshing in a recent browser.";
  });
