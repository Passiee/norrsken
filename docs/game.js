/* NORRSKEN for the web. The game itself is src/game.c compiled to WebAssembly; this file is the "machine" around it. */
'use strict';
const $ = id => document.getElementById(id);
const HZ = 50.053, W = 352, H = 232;            /* the ST's exact PAL frame rate */
let ex, running = false, frame, ctx2d;

/* ---- the game waits for the screen in the middle of its C code; asyncify lets it pause there */
const mem = () => new Uint8Array(ex.memory.buffer);
const str = p => { const m = mem(); let s = ''; while (m[p]) s += String.fromCharCode(m[p++]); return s; };
const env = {
  wait_vbl() { if (ex.asyncify_get_state() === 2) ex.asyncify_stop_rewind(); else ex.asyncify_start_unwind(ex.async_data()); },
  file_load(name, buf, len) {
    try {
      const v = JSON.parse(localStorage.getItem(str(name)));
      if (!Array.isArray(v) || v.length !== len) return -1;
      mem().set(v, buf); return len;
    } catch { return -1; }
  },
  file_save(name, buf, len) {
    try { localStorage.setItem(str(name), JSON.stringify([...mem().slice(buf, buf + len)])); } catch { /* private mode */ }
    return len;
  }
};
function settle() {                             /* true = waiting for the next tick, false = the program has ended */
  if (ex.asyncify_get_state() === 1) { ex.asyncify_stop_unwind(); return true; }
  return false;
}
function tick() {
  const n = audio.samples();
  ex.vbl(n, n ? 250000 / HZ / n : 0);
  if (n) audio.push(new Float32Array(ex.memory.buffer, ex.sound(), n));
  ex.asyncify_start_rewind(ex.async_data()); ex.start();
  if (!settle()) stop();
}

/* ---- sound */
const audio = {
  ac: null, node: null, frac: 0, muted: false,
  async init() {
    if (this.ac) { this.ac.resume(); return; }
    const AC = window.AudioContext || window.webkitAudioContext;
    if (!AC) return;
    this.ac = new AC({ latencyHint: 'interactive' }); this.ac.resume();
    try {
      await this.ac.audioWorklet.addModule('audio.js');
      const node = new AudioWorkletNode(this.ac, 'ym', { numberOfInputs: 0, outputChannelCount: [1] });
      this.gain = this.ac.createGain(); this.gain.gain.value = this.muted ? 0 : 1;
      node.connect(this.gain).connect(this.ac.destination); this.node = node;
    } catch (e) { console.warn('no sound:', e); }
  },
  samples() {
    if (!this.node || this.ac.state !== 'running') return 0;
    this.frac += this.ac.sampleRate / HZ; const n = Math.min(4096, Math.floor(this.frac)); this.frac -= Math.floor(this.frac); return n;
  },
  push(b) { const c = b.slice(); this.node.port.postMessage(c, [c.buffer]); },
  mute(m) { this.muted = m; if (this.gain) this.gain.gain.value = m ? 0 : 1; $('mute').textContent = m ? 'Sound on' : 'Sound off'; }
};

/* ---- main loop: always 50 steps per second, whatever the monitor does */
let last = 0, debt = 0;
function loop(t) {
  if (!running) return;
  requestAnimationFrame(loop);
  debt += Math.min(t - last, 100) * HZ / 1000; last = t;
  let n = 0;
  while (debt >= 1 && running) { debt -= 1; tick(); n++; }
  if (n) { frame.data.set(new Uint8ClampedArray(ex.memory.buffer, ex.framebuffer(), W * H * 4)); ctx2d.putImageData(frame, 0, 0); }
}
function start() {
  if (running || !ex) return;
  audio.init(); $('cover').hidden = true; $('cover').blur();
  running = true; debt = 0; last = performance.now();
  ex.start(); settle(); requestAnimationFrame(loop);
}
function stop() {                               /* Esc on the title screen: "back to the desktop" */
  running = false; release(); $('go').textContent = 'PLAY AGAIN'; $('cover').hidden = false;
}

/* ---- keyboard, sent to the game as real ST scan codes */
const SCAN = { ArrowUp: 0x48, ArrowDown: 0x50, ArrowLeft: 0x4b, ArrowRight: 0x4d, Space: 0x39, KeyP: 0x19, Escape: 0x01 };
const down = new Set();
const send = b => { if (running) ex.ikbd(b); };
addEventListener('keydown', e => {
  const c = SCAN[e.code];
  if (!c || e.ctrlKey || e.metaKey || e.altKey) return;
  if (!running) { if (e.code === 'Space' && !e.repeat) { e.preventDefault(); start(); } return; }
  if (e.code === 'Space' && e.target.closest && e.target.closest('#bar')) return;
  e.preventDefault();
  if (!e.repeat) { down.add(c); send(c); }
});
addEventListener('keyup', e => { const c = SCAN[e.code]; if (c && down.delete(c)) { e.preventDefault(); send(c | 0x80); } });
function press(c) { send(c); setTimeout(() => send(c | 0x80), 80); }

/* ---- touch, sent as real ST joystick packets */
let stick = 0, fire = 0, sent = 0;
function joy() { const v = stick | fire; if (v !== sent) { sent = v; send(0xff); send(v); } }
function release() { for (const c of down) if (ex) ex.ikbd(c | 0x80); down.clear(); stick = fire = 0; if (ex && sent) { ex.ikbd(0xff); ex.ikbd(0); } sent = 0; moveKnob(0, 0); $('fire').classList.remove('on'); }
function moveKnob(x, y) { $('knob').style.transform = `translate(${x}px,${y}px)`; }
function steer(e) {
  const r = $('stick').getBoundingClientRect(); let x = e.clientX - r.left - r.width / 2, y = e.clientY - r.top - r.height / 2;
  const d = Math.hypot(x, y), max = r.width * .36; if (d > max) { x *= max / d; y *= max / d; }
  moveKnob(x, y); stick = 0;
  if (d > r.width * .11) {                      /* eight directions */
    const s = (Math.round(Math.atan2(y, x) / (Math.PI / 4)) + 8) % 8; stick = [8, 10, 2, 6, 4, 5, 1, 9][s];
  }
  joy();
}
function hold(el, on, move, off) {
  let id = null;
  el.addEventListener('pointerdown', e => { e.preventDefault(); id = e.pointerId; el.setPointerCapture(id); on(e); });
  el.addEventListener('pointermove', e => { if (e.pointerId === id) move(e); });
  for (const t of ['pointerup', 'pointercancel']) el.addEventListener(t, e => { if (e.pointerId === id) { id = null; off(e); } });
}
hold($('stick'), steer, steer, () => { stick = 0; moveKnob(0, 0); joy(); });
hold($('fire'), () => { fire = 128; $('fire').classList.add('on'); joy(); }, () => {}, () => { fire = 0; $('fire').classList.remove('on'); joy(); });
document.addEventListener('contextmenu', e => { if (document.body.classList.contains('touch')) e.preventDefault(); });

/* ---- buttons and layout */
function touchMode() { document.body.classList.add('touch'); layout(); }
addEventListener('pointerdown', e => { if (e.pointerType === 'touch' && !document.body.classList.contains('touch')) touchMode(); }, true);
$('cover').addEventListener('click', start);
$('pause').addEventListener('click', e => { press(0x19); e.currentTarget.blur(); });
$('esc').addEventListener('click', e => { press(0x01); e.currentTarget.blur(); });
$('mute').addEventListener('click', e => { audio.mute(!audio.muted); e.currentTarget.blur(); });
const root = document.documentElement;
if (!root.requestFullscreen) $('full').hidden = true;
$('full').addEventListener('click', e => { document.fullscreenElement ? document.exitFullscreen() : root.requestFullscreen().catch(() => {}); e.currentTarget.blur(); });
function layout() {                             /* whole number of screen pixels per ST pixel = always sharp */
  const touch = document.body.classList.contains('touch'), land = innerWidth > innerHeight, dpr = devicePixelRatio || 1;
  const h = innerHeight - (touch ? (land ? 0 : 290) : 70);
  const s = Math.max(1, Math.floor(Math.min(innerWidth * dpr / W, h * dpr / H)));
  $('c').style.width = W * s / dpr + 'px'; $('c').style.height = H * s / dpr + 'px';
}
addEventListener('resize', layout);
addEventListener('blur', release);
document.addEventListener('visibilitychange', () => { if (document.hidden) { release(); if (audio.ac) audio.ac.suspend(); } else { last = performance.now(); if (audio.ac && running) audio.ac.resume(); } });

if (matchMedia('(pointer:coarse)').matches) document.body.classList.add('touch');
layout();
ctx2d = $('c').getContext('2d'); frame = ctx2d.createImageData(W, H);
fetch('norrsken.wasm').then(r => { if (!r.ok) throw Error(r.status); return r.arrayBuffer(); }).then(b => WebAssembly.instantiate(b, { env })).then(r => {
  ex = r.instance.exports;
  $('go').textContent = document.body.classList.contains('touch') ? 'TAP TO START' : 'CLICK TO START';
  $('sub').textContent = 'with sound';
}).catch(e => { console.error(e); $('go').textContent = 'COULD NOT LOAD THE GAME'; $('sub').textContent = 'Check your connection and reload the page'; });
