const { ipcRenderer } = require('electron');
const { Terminal } = require('@xterm/xterm');
const { FitAddon } = require('@xterm/addon-fit');
const os = require('os'), fs = require('fs'), path = require('path');
const $ = id => document.getElementById(id);

/* ---------- BOOT SCREEN ---------- */
const bootLines = [
  'eDEX-LITE boot ' + new Date().toString(),
  'Kernel ' + os.type() + ' ' + os.release(),
  'Host ' + os.hostname() + '  user ' + os.userInfo().username,
  'CPU ' + os.cpus()[0].model + ' x' + os.cpus().length,
  'Memory ' + (os.totalmem() / 1073741824).toFixed(1) + ' GB',
  'Loading display driver ......... OK',
  'Mounting filesystem view ....... OK',
  'Starting pseudo-terminal ....... OK',
  'Starting system monitors ....... OK',
  'Starting network monitor ....... OK',
  'Starting virtual keyboard ...... OK',
  'Welcome, ' + os.userInfo().username
];
(function boot() {
  let i = 0;
  const t = setInterval(() => {
    $('bootlog').insertAdjacentHTML('beforeend', bootLines[i] + '<br>');
    if (++i >= bootLines.length) {
      clearInterval(t);
      setTimeout(() => { $('boot').style.opacity = 0; setTimeout(() => $('boot').remove(), 700); }, 600);
    }
  }, 110);
})();

/* ---------- TERMINALS (up to 5 tabs) ---------- */
const terms = []; let active = -1, nextId = 1, nextLabel = 1;
const theme = { background: '#081017', foreground: '#aacfd1', cursor: '#00e5ff', selectionBackground: 'rgba(0,229,255,.3)' };

function addTerm() {
  if (terms.length >= 5) return;
  const id = nextId++;
  const el = document.createElement('div'); el.className = 'tp';
  $('termwrap').appendChild(el);
  terms.forEach(t => t.el.style.display = 'none');
  const term = new Terminal({ fontFamily: 'Fira Code, DejaVu Sans Mono, monospace', fontSize: 14, cursorBlink: true, theme });
  const fit = new FitAddon(); term.loadAddon(fit); term.open(el);
  try { fit.fit(); } catch (_) {}
  const t = { id, el, term, fit, label: terms.length === 0 && nextLabel === 1 ? 'MAIN SHELL' : 'SHELL ' + (nextLabel) };
  nextLabel++;
  terms.push(t);
  term.onData(d => ipcRenderer.send('term-in', id, d));
  term.onResize(({ cols, rows }) => ipcRenderer.send('term-resize', id, cols, rows));
  ipcRenderer.send('term-new', id, term.cols, term.rows);
  switchTo(terms.length - 1);
}
function switchTo(i) {
  active = i;
  terms.forEach((t, j) => t.el.style.display = j === i ? 'block' : 'none');
  setTimeout(() => { try { terms[i].fit.fit(); } catch (_) {} terms[i].term.focus(); }, 30);
  renderTabs();
}
function renderTabs() {
  const box = $('tabs'); box.innerHTML = '';
  terms.forEach((t, i) => {
    const d = document.createElement('div');
    d.className = 'tab' + (i === active ? ' on' : ''); d.textContent = t.label;
    d.onclick = () => switchTo(i); box.appendChild(d);
  });
  if (terms.length < 5) {
    const p = document.createElement('div'); p.className = 'tab'; p.textContent = '+';
    p.onclick = addTerm; box.appendChild(p);
  }
}
ipcRenderer.on('term-out', (e, id, d) => { const t = terms.find(x => x.id === id); if (t) t.term.write(d); });
ipcRenderer.on('term-exit', (e, id) => {
  const i = terms.findIndex(x => x.id === id); if (i < 0) return;
  terms[i].term.dispose(); terms[i].el.remove(); terms.splice(i, 1);
  if (!terms.length) return window.close();
  switchTo(Math.min(i, terms.length - 1));
});
new ResizeObserver(() => { if (active >= 0) try { terms[active].fit.fit(); } catch (_) {} }).observe($('termwrap'));
addTerm();

/* ---------- CLOCK + SYSTEM ---------- */
function tick() {
  const n = new Date();
  $('clock').textContent = n.toLocaleTimeString([], { hour12: false });
  $('date').textContent = n.toDateString().toUpperCase();
}
tick(); setInterval(tick, 1000);
$('host').textContent = os.hostname();
$('user').textContent = os.userInfo().username;
$('osv').textContent = os.type() + ' ' + os.release();
$('cpum').textContent = os.cpus()[0].model.replace(/\s+/g, ' ').slice(0, 34) + ' x' + os.cpus().length;

const hist = new Array(60).fill(0);
let prev = os.cpus().map(c => c.times);
function drawGraph() {
  const c = $('cpug'), g = c.getContext('2d'), w = c.width, h = c.height;
  g.clearRect(0, 0, w, h);
  g.strokeStyle = 'rgba(0,229,255,.12)'; g.lineWidth = 1;
  for (let y = 0; y <= h; y += h / 4) { g.beginPath(); g.moveTo(0, y); g.lineTo(w, y); g.stroke(); }
  g.beginPath();
  hist.forEach((v, i) => { const x = i * (w / (hist.length - 1)), y = h - (v / 100) * (h - 2) - 1; i ? g.lineTo(x, y) : g.moveTo(x, y); });
  g.strokeStyle = '#00e5ff'; g.lineWidth = 2; g.stroke();
  g.lineTo(w, h); g.lineTo(0, h); g.closePath(); g.fillStyle = 'rgba(0,229,255,.15)'; g.fill();
}
function stats() {
  const cur = os.cpus().map(c => c.times);
  let idle = 0, total = 0;
  cur.forEach((t, i) => {
    const p = prev[i], dI = t.idle - p.idle;
    total += (t.user - p.user) + (t.nice - p.nice) + (t.sys - p.sys) + (t.irq - p.irq) + dI; idle += dI;
  });
  prev = cur;
  const cpu = total ? Math.round(100 * (1 - idle / total)) : 0;
  hist.push(cpu); hist.shift(); drawGraph();
  $('cpuv').textContent = cpu + '%';
  const used = os.totalmem() - os.freemem();
  $('ramv').textContent = (used / 1073741824).toFixed(1) + '/' + (os.totalmem() / 1073741824).toFixed(1) + 'G';
  $('ramb').style.width = Math.round(100 * used / os.totalmem()) + '%';
  const s = os.uptime();
  $('up').textContent = Math.floor(s / 3600) + 'h ' + Math.floor((s % 3600) / 60) + 'm';
  $('load').textContent = os.loadavg().map(x => x.toFixed(2)).join(' ');
}
stats(); setInterval(stats, 1500);

/* ---------- NETWORK ---------- */
const ifs = Object.values(os.networkInterfaces()).flat().find(i => i && i.family === 'IPv4' && !i.internal);
$('ip').textContent = ifs ? ifs.address : 'offline';
const fmt = b => b > 1048576 ? (b / 1048576).toFixed(1) + ' MB/s' : (b / 1024).toFixed(1) + ' KB/s';
function readNet() {
  try {
    let rx = 0, tx = 0;
    fs.readFileSync('/proc/net/dev', 'utf8').split('\n').slice(2).forEach(l => {
      const m = l.trim().split(/[:\s]+/); if (!m[0] || m[0] === 'lo') return; rx += +m[1]; tx += +m[9];
    });
    return { rx, tx, t: Date.now() };
  } catch (_) { return null; }
}
let pn = readNet();
setInterval(() => {
  const n = readNet(); if (!n || !pn) return;
  const dt = (n.t - pn.t) / 1000;
  $('rx').textContent = fmt((n.rx - pn.rx) / dt); $('tx').textContent = fmt((n.tx - pn.tx) / dt); pn = n;
}, 1500);

/* ---------- PROCESSES ---------- */
async function procs() {
  const out = await ipcRenderer.invoke('procs');
  let h = '<div class="pr h"><span>PID</span><span>CPU</span><span>MEM</span><span>NAME</span></div>';
  out.trim().split('\n').forEach(l => {
    const p = l.trim().split(/\s+/); if (p.length < 4) return;
    h += `<div class="pr"><span>${p[0]}</span><span>${p[1]}</span><span>${p[2]}</span><span>${p.slice(3).join(' ')}</span></div>`;
  });
  $('pl').innerHTML = h;
}
procs(); setInterval(procs, 2500);

/* ---------- FILE BROWSER (follows the active terminal) ---------- */
function listDir(dir) {
  try {
    const ents = fs.readdirSync(dir, { withFileTypes: true })
      .sort((a, b) => (b.isDirectory() - a.isDirectory()) || a.name.localeCompare(b.name)).slice(0, 400);
    $('cwd').textContent = dir;
    const box = $('files'); box.innerHTML = '';
    const add = (label, cls, fn) => {
      const d = document.createElement('div'); d.className = 'f ' + cls; d.textContent = label;
      if (fn) d.onclick = fn; box.appendChild(d);
    };
    if (dir !== '/') add('\u25B2 ..', 'd', () => listDir(path.dirname(dir)));
    ents.forEach(e => e.isDirectory()
      ? add('\u25A3 ' + e.name, 'd', () => listDir(path.join(dir, e.name)))
      : add('\u25A2 ' + e.name, ''));
  } catch (err) { $('cwd').textContent = dir + ' (' + err.code + ')'; }
}
listDir(os.homedir());
let lastCwd = null, lastId = null;
setInterval(async () => {
  if (active < 0) return;
  const t = terms[active], c = await ipcRenderer.invoke('term-cwd', t.id);
  if (c && (c !== lastCwd || t.id !== lastId)) { lastCwd = c; lastId = t.id; listDir(c); }
}, 1000);

/* ---------- ON-SCREEN KEYBOARD ---------- */
const ch = (a, b) => ({ l: a, n: a, s: b, k: a });
const L = a => ({ l: a, n: a, s: a.toUpperCase(), k: a });
const sp = (l, n, k, w, m) => ({ l, n, k, w: w || 1, m });
const rows = [
  [sp('Esc', '\x1b', 'escape'), ch('1', '!'), ch('2', '@'), ch('3', '#'), ch('4', '$'), ch('5', '%'), ch('6', '^'), ch('7', '&'), ch('8', '*'), ch('9', '('), ch('0', ')'), ch('-', '_'), ch('=', '+'), sp('Back', '\x7f', 'backspace', 2)],
  [sp('Tab', '\t', 'tab', 1.5), ...'qwertyuiop'.split('').map(L), ch('[', '{'), ch(']', '}'), ch('\\', '|')],
  [sp('Caps', '', 'capslock', 1.8, 'caps'), ...'asdfghjkl'.split('').map(L), ch(';', ':'), ch("'", '"'), sp('Enter', '\r', 'enter', 2.2)],
  [sp('Shift', '', 'shift', 2.4, 'shift'), ...'zxcvbnm'.split('').map(L), ch(',', '<'), ch('.', '>'), ch('/', '?'), sp('\u2191', '\x1b[A', 'arrowup')],
  [sp('Ctrl', '', 'control', 1.6, 'ctrl'), sp('Space', ' ', ' ', 7), sp('\u2190', '\x1b[D', 'arrowleft'), sp('\u2193', '\x1b[B', 'arrowdown'), sp('\u2192', '\x1b[C', 'arrowright')]
];
const mods = { shift: false, caps: false, ctrl: false };
const keyEls = {};
function refreshMods() {
  Object.entries(keyEls).forEach(([k, el]) => {
    const m = { shift: 'shift', capslock: 'caps', control: 'ctrl' }[k];
    if (m) el.classList.toggle('mod', mods[m]);
  });
}
function press(key) {
  if (key.m) { mods[key.m] = !mods[key.m]; refreshMods(); return; }
  if (active < 0) return;
  const letter = /^[a-z]$/.test(key.n);
  const up = letter ? (mods.shift !== mods.caps) : mods.shift;
  let out = (up && key.s) ? key.s : key.n;
  if (mods.ctrl && letter) out = String.fromCharCode(key.n.charCodeAt(0) - 96);
  mods.shift = false; mods.ctrl = false; refreshMods();
  ipcRenderer.send('term-in', terms[active].id, out);
  terms[active].term.focus();
}
rows.forEach(r => {
  const rd = document.createElement('div'); rd.className = 'kr';
  r.forEach(key => {
    const d = document.createElement('div'); d.className = 'key'; d.textContent = key.l; d.style.flex = key.w || 1;
    d.addEventListener('mousedown', e => { e.preventDefault(); press(key); });
    keyEls[key.k] = d; rd.appendChild(d);
  });
  $('kb').appendChild(rd);
});
const kname = e => e.key.toLowerCase();
document.addEventListener('keydown', e => { const el = keyEls[kname(e)]; if (el) el.classList.add('on'); });
document.addEventListener('keyup', e => { const el = keyEls[kname(e)]; if (el) el.classList.remove('on'); });
