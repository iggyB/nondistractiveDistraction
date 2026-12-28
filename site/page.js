// The screen at the top of the page, and the desk that controls it.

import { Screen, loadNdd } from "./screen.js";

const ROWS = ["CPU", "Memory", "Disk", "Download", "Upload"];
const IDLE_SECONDS = 90;
const $ = (s) => document.querySelector(s);

const themes = JSON.parse($("#theme-data").textContent);
const stage = $("#stage"), canvas = $("#screen"), spill = $("#spill");
const sliders = ROWS.map((r) => $(`#load-${r}`));
const calm = matchMedia("(prefers-reduced-motion: reduce)");

const state = {
  theme: Math.max(0, themes.findIndex((t) => t.name === location.hash.slice(1))),
  unicode: true, status: true, help: false,
  vary: true,                 // the sliders move by themselves
  paused: calm.matches,
  away: false,                // nobody has touched the page for a while
};
if (!location.hash) state.theme = themes.findIndex((t) => t.name === "city");

let ndd, screen, last = 0, due = 0, clock = 0, touched = performance.now(), visible = true;

/* ---- The desk ------------------------------------------------------------- */

const size = (v) => {
  let rate = v > 0.005 ? 1e3 * 10 ** (6 * v) : 200 * v, u = 0;
  for (; rate >= 999.5 && u < 3; u++) rate /= 1000;
  return `${rate.toFixed(u > 0 && rate < 9.95 ? 1 : 0)} ${["B/s", "KB/s", "MB/s", "GB/s"][u]}`;
};

function setLoad(i, v) {
  const text = i < 2 ? `${Math.round(v * 100)}%` : size(v);
  sliders[i].value = v;
  sliders[i].style.setProperty("--v", v);
  sliders[i].setAttribute("aria-valuetext", text);
  $(`#value-${ROWS[i]}`).textContent = text;
  ndd?._web_load(i, v);
}

// The same kind of made-up load as `ndd --demo`.
function varyLoad(t) {
  const wave = (period, phase) => 0.5 - 0.5 * Math.cos(2 * Math.PI * (t / period + phase));
  [0.95 * wave(40, 0.12), 0.1 + 0.85 * wave(50, 0.2), wave(34, 0.6), wave(30, 0.2), 0.95 * wave(23, 0.3)]
    .forEach((v, i) => setLoad(i, v));
}

function show() {
  const theme = themes[state.theme];
  document.querySelectorAll("[data-theme]").forEach((b) =>
    b.setAttribute("aria-pressed", b.dataset.theme === theme.name));
  ROWS.forEach((r) => { $(`#means-${r}`).textContent = theme[r]; });
  $("#explain").setAttribute("aria-pressed", state.help);
  $("#vary").setAttribute("aria-pressed", state.vary);
  $("#pause").textContent = state.paused ? "Play" : "Pause";
  document.querySelectorAll("[name=version]").forEach((r) => { r.checked = (r.value === "unicode") === state.unicode; });
  canvas.setAttribute("aria-label", `The ${theme.name} theme, running. ${theme.desc}.`);
  if (!ndd) return;
  ndd._web_theme(state.theme, state.unicode ? 1 : 0);
  ndd._web_show(state.status ? 1 : 0, state.help ? 1 : 0);
  if (state.paused) settle();
}

// While paused, a change is shown at once, after a few seconds in the scene.
function settle() {
  for (let i = 0; i < 80; i++) ndd._web_frame(0.1, hour());
  draw(0);
}

function play(name) {
  state.theme = themes.findIndex((t) => t.name === name);
  history.replaceState(null, "", `#${name}`);
  show();
}

/* ---- The screen ----------------------------------------------------------- */

const hour = () => {
  const d = new Date();
  return d.getHours() + d.getMinutes() / 60 + d.getSeconds() / 3600;
};

let fitted = "";
function fit() {
  stage.style.height = "";              // as in style.css, then made a whole number of rows
  const w = stage.clientWidth, h = stage.clientHeight, dpr = Math.min(2, devicePixelRatio || 1);
  const cell = Math.min(14, Math.max(7, w / 150));
  const cellW = Math.max(6, Math.round(cell * dpr));
  const cols = Math.max(20, Math.ceil(w * dpr / cellW)), rows = Math.max(10, Math.floor(h * dpr / (2 * cellW)));
  if (!state.away) stage.style.height = `${rows * 2 * cellW / dpr}px`;
  if (fitted === `${cols} ${rows} ${cellW}`) return;
  fitted = `${cols} ${rows} ${cellW}`;
  screen.resize(cols, rows, cellW, 2 * cellW);
  canvas.style.width = `${canvas.width / dpr}px`;
  canvas.style.height = `${canvas.height / dpr}px`;
  if (state.paused) settle();
}

// The light of the screen on the desk below it.
const light = spill.getContext("2d");
function draw(dt) {
  screen.frame(dt, hour());
  light.drawImage(canvas, 0, canvas.height * 0.4, canvas.width, canvas.height * 0.6, 0, 0, spill.width, spill.height);
}

function tick(time) {
  requestAnimationFrame(tick);
  const away = !state.paused && !calm.matches && time - touched > IDLE_SECONDS * 1000;
  if (away && !state.away) leave();
  if (state.paused || !(visible || state.away) || time < due) {
    if (state.paused || !visible) last = time;
    return;
  }
  const dt = Math.min(0.25, (time - last) / 1000);
  last = time;
  due = time + 1000 / ndd._web_fps() - 8;
  clock += dt;
  if (state.vary) varyLoad(clock);
  draw(dt);
}

/* ---- Left alone, the page does what ndd does ------------------------------- */

function leave() {
  state.away = true;
  document.documentElement.classList.add("away");
  let next = Math.floor(Math.random() * (themes.length - 1));
  if (next >= state.theme) next++;
  ndd._web_theme(next, 1);
  ndd._web_show(1, 0);
  fit();
}

function back() {
  touched = performance.now();
  if (!state.away) return;
  state.away = false;
  document.documentElement.classList.remove("away");
  show();
  fit();
}

/* ---- Start ---------------------------------------------------------------- */

document.addEventListener("click", (e) => {
  const button = e.target.closest("[data-theme]");
  if (!button) return;
  play(button.dataset.theme);
  if (button.hasAttribute("data-up")) stage.scrollIntoView({ behavior: calm.matches ? "auto" : "smooth" });
});
sliders.forEach((s, i) => s.addEventListener("input", () => {
  state.vary = false;
  setLoad(i, s.valueAsNumber);
  show();
}));
$("#explain").onclick = () => { state.help = !state.help; show(); };
$("#vary").onclick = () => { state.vary = !state.vary; show(); };
$("#pause").onclick = () => { state.paused = !state.paused; show(); };
document.querySelectorAll("[name=version]").forEach((r) => {
  r.onchange = () => { state.unicode = r.value === "unicode"; show(); };
});
canvas.addEventListener("keydown", (e) => {
  if (e.ctrlKey || e.metaKey || e.altKey) return;
  if (e.key === "n") play(themes[(state.theme + 1) % themes.length].name);
  else if (e.key === "i") { state.status = !state.status; show(); }
  else if (e.key === "?") { state.help = !state.help; show(); }
});
document.querySelectorAll("[data-copy]").forEach((b) => {
  b.hidden = !navigator.clipboard;
  b.onclick = async () => {
    await navigator.clipboard.writeText(b.closest(".code").querySelector("code").textContent.trim());
    b.textContent = "Copied";
    setTimeout(() => { b.textContent = "Copy"; }, 1500);
  };
});

try {
  ndd = await loadNdd();
  screen = new Screen(canvas, ndd);
  ndd._web_open(crypto.getRandomValues(new Uint32Array(1))[0], Math.min(32, Math.max(4, navigator.hardwareConcurrency || 8)));
  varyLoad(clock);
  show();
  fit();
  if (!state.paused) settle();
  document.documentElement.classList.add("live");
  new ResizeObserver(fit).observe(stage);
  new IntersectionObserver(([e]) => { visible = e.isIntersecting; }).observe(stage);
  for (const type of ["pointermove", "pointerdown", "keydown", "wheel", "touchstart", "scroll"])
    addEventListener(type, back, { passive: true, capture: true });
  last = performance.now();
  requestAnimationFrame(tick);
} catch (e) {
  console.error(e);                       // the picture in the page stays
}
