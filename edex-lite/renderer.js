const { ipcRenderer } = require('electron');
const { Terminal } = require('@xterm/xterm');
const { FitAddon } = require('@xterm/addon-fit');
const os = require('os'), fs = require('fs'), path = require('path');
const { exec, execFile } = require('child_process');
const $ = id => document.getElementById(id);
const rd = p => { try { return fs.readFileSync(p, 'utf8').trim(); } catch (_) { return ''; } };
const GiB = 1073741824;
const pad = n => String(n).padStart(2, '0');

/* ---------- BOOT ---------- */
const bootLines = [
  'eDEX-LITE boot ' + new Date().toString(),
  'Kernel ' + os.type() + ' ' + os.release(),
  'Host ' + os.hostname() + '  user ' + os.userInfo().username,
  'CPU ' + os.cpus()[0].model + ' x' + os.cpus().length,
  'Memory ' + (os.totalmem() / GiB).toFixed(1) + ' GB',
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

/* ---------- TERMINAL TABS (5 slots) ---------- */
const slots = [null, null, null, null, null]; let active = -1;
const theme = { background: '#000000', foreground: '#cfeee6', cursor: '#9ff0dc', selectionBackground: 'rgba(159,240,220,.3)' };

function openSlot(i) {
  if (slots[i]) return switchTo(i);
  slots.forEach(s => s && (s.el.style.display = 'none'));
  const el = document.createElement('div'); el.className = 'tp'; $('termwrap').appendChild(el);
  const term = new Terminal({ fontFamily: 'Fira Mono, DejaVu Sans Mono, monospace', fontSize: 14, cursorBlink: true, theme });
  const fit = new FitAddon(); term.loadAddon(fit); term.open(el);
  try { fit.fit(); } catch (_) {}
  slots[i] = { el, term, fit, label: i === 0 ? 'MAIN - bash' : 'SHELL ' + (i + 1) + ' - bash' };
  term.onData(d => ipcRenderer.send('term-in', i, d));
  term.onResize(({ cols, rows }) => ipcRenderer.send('term-resize', i, cols, rows));
  ipcRenderer.send('term-new', i, term.cols, term.rows);
  switchTo(i);
}
function switchTo(i) {
  active = i;
  slots.forEach((s, j) => s && (s.el.style.display = j === i ? 'block' : 'none'));
  setTimeout(() => { try { slots[i].fit.fit(); } catch (_) {} slots[i].term.focus(); }, 30);
  renderTabs();
}
function renderTabs() {
  const box = $('tabs'); box.innerHTML = '';
  slots.forEach((s, i) => {
    const d = document.createElement('div');
    d.className = 'tab' + (i === active ? ' on' : ''); d.textContent = s ? s.label : 'EMPTY';
    d.onclick = () => openSlot(i); box.appendChild(d);
  });
}
ipcRenderer.on('term-out', (e, id, d) => { const s = slots[id]; if (s) s.term.write(d); });
ipcRenderer.on('term-exit', (e, id) => {
  const s = slots[id]; if (!s) return;
  s.term.dispose(); s.el.remove(); slots[id] = null;
  const next = slots.findIndex(x => x);
  if (next < 0) return window.close();
  if (active === id) switchTo(next); else renderTabs();
});
new ResizeObserver(() => { const s = slots[active]; if (s) try { s.fit.fit(); } catch (_) {} }).observe($('termwrap'));
renderTabs(); openSlot(0);

/* ---------- LEFT COLUMN: STATIC INFO ---------- */
const dmi = f => rd('/sys/devices/virtual/dmi/id/' + f);
$('manu').textContent = dmi('sys_vendor') || 'n/a';
$('model').textContent = dmi('product_name') || 'n/a';
$('chassis').textContent = ({ 3: 'Desktop', 4: 'Low Profile Desktop', 6: 'Mini Tower', 7: 'Tower', 8: 'Portable', 9: 'Laptop', 10: 'Notebook', 14: 'Sub Notebook', 31: 'Convertible' })[+dmi('chassis_type')] || 'n/a';
$('ostype').textContent = os.type().toLowerCase();
$('cpumodel').textContent = os.cpus()[0].model.replace(/\(R\)|\(TM\)|CPU|\s+/g, ' ').trim().slice(0, 26);

function power() {
  try {
    const b = fs.readdirSync('/sys/class/power_supply').find(d => d.startsWith('BAT'));
    if (b) return rd('/sys/class/power_supply/' + b + '/capacity') + '%';
  } catch (_) {}
  return 'ON';
}

/* ---------- CLOCK ---------- */
function tick() {
  const n = new Date();
  $('clock').textContent = pad(n.getHours()) + ' : ' + pad(n.getMinutes()) + ' : ' + pad(n.getSeconds());
  $('yr').textContent = n.getFullYear();
  $('md').textContent = n.toLocaleString('en', { month: 'short' }).toUpperCase() + ' ' + pad(n.getDate());
  const s = Math.floor(os.uptime());
  $('up').textContent = Math.floor(s / 3600) + ':' + pad(Math.floor((s % 3600) / 60)) + ':' + pad(s % 60);
}
tick(); setInterval(tick, 1000);

/* ---------- CPU / MEMORY / STATS ---------- */
function spark(c, hist) {
  const g = c.getContext('2d'), w = c.width, h = c.height;
  g.clearRect(0, 0, w, h);
  g.beginPath();
  hist.forEach((v, i) => { const x = i * (w / (hist.length - 1)), y = h - (v / 100) * (h - 3) - 1; i ? g.lineTo(x, y) : g.moveTo(x, y); });
  g.strokeStyle = '#9ff0dc'; g.lineWidth = 1.5; g.stroke();
  g.lineTo(w, h); g.lineTo(0, h); g.closePath(); g.fillStyle = 'rgba(159,240,220,.15)'; g.fill();
}
const ncpu = os.cpus().length, half = Math.max(1, Math.ceil(ncpu / 2));
$('lblA').textContent = '# 1-' + half;
$('lblB').textContent = ncpu > half ? '# ' + (half + 1) + '-' + ncpu : '# -';
const hA = new Array(40).fill(0), hB = new Array(40).fill(0);
let prev = os.cpus().map(c => c.times), maxSeen = 0;
function usage(cur, from, to) {
  let idle = 0, tot = 0;
  for (let i = from; i < to; i++) {
    const t = cur[i], p = prev[i], dI = t.idle - p.idle;
    tot += (t.user - p.user) + (t.nice - p.nice) + (t.sys - p.sys) + (t.irq - p.irq) + dI; idle += dI;
  }
  return tot ? Math.round(100 * (1 - idle / tot)) : 0;
}
function temp() {
  let best = 0;
  try { fs.readdirSync('/sys/class/thermal').filter(d => d.startsWith('thermal_zone')).forEach(d => { const t = +rd('/sys/class/thermal/' + d + '/temp') / 1000; if (t > best) best = t; }); } catch (_) {}
  if (!best) try { fs.readdirSync('/sys/class/hwmon').forEach(d => { const t = +rd('/sys/class/hwmon/' + d + '/temp1_input') / 1000; if (t > best) best = t; }); } catch (_) {}
  return best ? Math.round(best) + '\u00B0C' : 'n/a';
}
function meminfo() {
  const m = {};
  rd('/proc/meminfo').split('\n').forEach(l => { const a = l.match(/^(\w+):\s+(\d+)/); if (a) m[a[1]] = +a[2] * 1024; });
  return m;
}
function memDots(ratio) {
  const c = $('memc'), g = c.getContext('2d'), cols = 50, rows = 6, total = cols * rows, on = Math.round(ratio * total);
  g.clearRect(0, 0, c.width, c.height);
  const sx = c.width / cols, sy = c.height / rows;
  for (let i = 0; i < total; i++) {
    const x = (i % cols) * sx + sx / 2, y = Math.floor(i / cols) * sy + sy / 2;
    g.fillStyle = i < on ? '#9ff0dc' : 'rgba(159,240,220,.18)';
    g.fillRect(x - 1.2, y - 1.2, 2.4, 2.4);
  }
}
function stats() {
  const cur = os.cpus().map(c => c.times);
  const a = usage(cur, 0, half), b = ncpu > half ? usage(cur, half, ncpu) : 0;
  prev = cur;
  hA.push(a); hA.shift(); hB.push(b); hB.shift();
  spark($('gA'), hA); spark($('gB'), hB);
  $('avgA').textContent = 'Avg. ' + a + '%'; $('avgB').textContent = 'Avg. ' + b + '%';
  $('temp').textContent = temp();
  const mhz = rd('/proc/cpuinfo').split('\n').filter(l => l.startsWith('cpu MHz')).map(l => +l.split(':')[1]);
  const avg = mhz.length ? mhz.reduce((x, y) => x + y, 0) / mhz.length : os.cpus()[0].speed;
  maxSeen = Math.max(maxSeen, avg);
  const fmax = +rd('/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq') / 1000 || maxSeen;
  $('spd').textContent = (avg / 1000).toFixed(2) + 'GHz'; $('max').textContent = (fmax / 1000).toFixed(2) + 'GHz';
  try { $('tasks').textContent = fs.readdirSync('/proc').filter(n => /^\d+$/.test(n)).length; } catch (_) {}
  const m = meminfo(), used = m.MemTotal - m.MemAvailable;
  $('memtxt').textContent = 'USING ' + (used / GiB).toFixed(1) + ' OF ' + (m.MemTotal / GiB).toFixed(1) + ' GiB';
  memDots(used / m.MemTotal);
  const su = (m.SwapTotal || 0) - (m.SwapFree || 0);
  $('swaptxt').textContent = (su / GiB).toFixed(1) + ' / ' + ((m.SwapTotal || 0) / GiB).toFixed(1) + ' GiB';
  $('swapb').style.width = m.SwapTotal ? Math.round(100 * su / m.SwapTotal) + '%' : '0%';
  $('pow').textContent = power();
}
stats(); setInterval(stats, 1500);

/* ---------- TOP PROCESSES ---------- */
function procs() {
  exec('ps -eo pid,comm,pcpu,pmem --sort=-pcpu --no-headers | head -6', (err, out) => {
    if (err) return;
    let h = '';
    out.trim().split('\n').forEach(l => {
      const p = l.trim().split(/\s+/); if (p.length < 4) return;
      h += `<div class="pr"><span>${p[0]}</span><span>${p.slice(1, -2).join(' ')}</span><span>${p[p.length - 2]}</span><span>${p[p.length - 1]}</span></div>`;
    });
    $('pl').innerHTML = h;
  });
}
procs(); setInterval(procs, 2500);

/* ---------- NETWORK ---------- */
const ifs = Object.values(os.networkInterfaces()).flat().find(i => i && i.family === 'IPv4' && !i.internal);
$('ip').textContent = ifs ? ifs.address : 'offline';
function ping() {
  exec('ping -c1 -W1 1.1.1.1', (err, out) => {
    const m = (out || '').match(/time=([\d.]+)/);
    $('ping').textContent = m ? m[1] + ' ms' : 'n/a';
    $('netstate').textContent = (m && ifs) ? 'ONLINE' : 'OFFLINE';
  });
}
ping(); setInterval(ping, 5000);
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
let pn = readNet(); const hRx = new Array(50).fill(0), hTx = new Array(50).fill(0);
setInterval(() => {
  const n = readNet(); if (!n || !pn) return;
  const dt = (n.t - pn.t) / 1000, dr = (n.rx - pn.rx) / dt, du = (n.tx - pn.tx) / dt;
  hRx.push(dr); hRx.shift(); hTx.push(du); hTx.shift(); pn = n;
  $('rx').textContent = fmt(dr); $('tx').textContent = fmt(du);
  $('nettot').textContent = 'TOTAL ' + (n.rx / GiB).toFixed(2) + ' / ' + (n.tx / GiB).toFixed(2) + ' GiB';
  const c = $('netc'), g = c.getContext('2d'), w = c.width, h = c.height, mx = Math.max(1024, ...hRx, ...hTx);
  g.clearRect(0, 0, w, h);
  [[hRx, '#9ff0dc'], [hTx, '#ffffff']].forEach(([hs, col]) => {
    g.beginPath(); hs.forEach((v, i) => { const x = i * (w / (hs.length - 1)), y = h - (v / mx) * (h - 4) - 2; i ? g.lineTo(x, y) : g.moveTo(x, y); });
    g.strokeStyle = col; g.lineWidth = 1.3; g.stroke();
  });
}, 1500);

/* ---------- WORLD VIEW (2D wireframe globe, no WebGL) ---------- */
let rot = 0;
function globe() {
  const c = $('globe'), g = c.getContext('2d'), w = c.width, h = c.height, R = Math.min(w, h) / 2 - 8, cx = w / 2, cy = h / 2;
  g.clearRect(0, 0, w, h);
  const P = (lat, lon) => { const la = lat * Math.PI / 180, lo = lon * Math.PI / 180 + rot; return { x: Math.cos(la) * Math.sin(lo), y: Math.sin(la), z: Math.cos(la) * Math.cos(lo) }; };
  g.strokeStyle = 'rgba(159,240,220,.25)'; g.lineWidth = 1; g.beginPath(); g.arc(cx, cy, R, 0, 6.2832); g.stroke();
  g.strokeStyle = 'rgba(159,240,220,.6)';
  const line = pts => {
    g.beginPath(); let pen = false;
    pts.forEach(p => { if (p.z > 0) { const x = cx + R * p.x, y = cy - R * p.y; pen ? g.lineTo(x, y) : g.moveTo(x, y); pen = true; } else pen = false; });
    g.stroke();
  };
  for (let lon = 0; lon < 360; lon += 30) { const pts = []; for (let lat = -90; lat <= 90; lat += 6) pts.push(P(lat, lon)); line(pts); }
  for (let lat = -60; lat <= 60; lat += 30) { const pts = []; for (let lon = 0; lon <= 360; lon += 6) pts.push(P(lat, lon)); line(pts); }
  g.fillStyle = '#fff';
  for (let lat = -60; lat <= 60; lat += 30) for (let lon = 0; lon < 360; lon += 30) {
    const p = P(lat, lon); if (p.z > 0) g.fillRect(cx + R * p.x - 1, cy - R * p.y - 1, 2, 2);
  }
  rot += 0.012;
}
setInterval(globe, 60);

/* ---------- FILESYSTEM ---------- */
const FOLDER = '<svg viewBox="0 0 24 20"><path d="M1 2h8l2 2.5h12V18H1z"/></svg>';
const FILE = '<svg viewBox="0 0 20 24" stroke-width="1.4"><path d="M3 1h9l5 5v17H3zM12 1v5h5"/></svg>';
const DISK = '<svg viewBox="0 0 24 20"><rect x="2" y="3" width="20" height="14" rx="2"/></svg>';
function tile(icon, label, cls, fn) {
  const d = document.createElement('div'); d.className = 'tile ' + cls;
  d.innerHTML = icon + '<span></span>'; d.lastChild.textContent = label; d.title = label;
  if (fn) d.onclick = fn; $('files').appendChild(d);
}
function mountInfo(dir) {
  execFile('df', ['-P', dir], (e, out) => {
    if (e) return;
    const l = out.trim().split('\n').pop().split(/\s+/);
    $('mount').textContent = 'Mount ' + l.slice(5).join(' ') + ' used ' + l[4];
    $('mountbar').style.width = l[4];
  });
}
function listDir(dir) {
  try {
    const ents = fs.readdirSync(dir, { withFileTypes: true })
      .sort((a, b) => (b.isDirectory() - a.isDirectory()) || a.name.localeCompare(b.name)).slice(0, 300);
    $('cwd').textContent = dir; $('files').innerHTML = '';
    tile(DISK, 'Show disks', '', showDisks);
    if (dir !== '/') tile(FOLDER, 'Go up', '', () => listDir(path.dirname(dir)));
    ents.forEach(e => e.isDirectory()
      ? tile(FOLDER, e.name, '', () => listDir(path.join(dir, e.name)))
      : tile(FILE, e.name, 'f'));
    mountInfo(dir);
  } catch (err) { $('cwd').textContent = dir + ' (' + err.code + ')'; }
}
function showDisks() {
  execFile('df', ['-hP', '-x', 'tmpfs', '-x', 'devtmpfs', '-x', 'squashfs', '-x', 'overlay'], (e, out) => {
    if (e) return;
    $('cwd').textContent = 'disks'; $('files').innerHTML = '';
    out.trim().split('\n').slice(1).forEach(line => {
      const p = line.trim().split(/\s+/), mnt = p.slice(5).join(' ');
      tile(DISK, mnt + ' ' + p[4], '', () => listDir(mnt));
    });
  });
}
listDir(os.homedir());
let lastCwd = null, lastId = null;
setInterval(async () => {
  if (active < 0) return;
  const c = await ipcRenderer.invoke('term-cwd', active);
  if (c && (c !== lastCwd || active !== lastId)) { lastCwd = c; lastId = active; listDir(c); }
}, 1000);

/* ---------- ON-SCREEN KEYBOARD ---------- */
const ch = (a, b) => ({ l: a, n: a, s: b, k: a });
const L = a => ({ l: a.toUpperCase(), n: a, s: a.toUpperCase(), k: a });
const sp = (l, n, k, w, m) => ({ l, n, k, w: w || 1, m });
const krows = [
  [sp('ESC', '\x1b', 'escape'), ch('1', '!'), ch('2', '@'), ch('3', '#'), ch('4', '$'), ch('5', '%'), ch('6', '^'), ch('7', '&'), ch('8', '*'), ch('9', '('), ch('0', ')'), ch('-', '_'), ch('=', '+'), sp('BACK', '\x7f', 'backspace', 2)],
  [sp('TAB', '\t', 'tab', 1.5), ...'qwertyuiop'.split('').map(L), ch('[', '{'), ch(']', '}'), ch('\\', '|')],
  [sp('CAPS', '', 'capslock', 1.8, 'caps'), ...'asdfghjkl'.split('').map(L), ch(';', ':'), ch("'", '"'), sp('ENTER', '\r', 'enter', 2.2)],
  [sp('SHIFT', '', 'shift', 2.4, 'shift'), ...'zxcvbnm'.split('').map(L), ch(',', '<'), ch('.', '>'), ch('/', '?'), sp('\u2191', '\x1b[A', 'arrowup')],
  [sp('CTRL', '', 'control', 1.6, 'ctrl'), sp('SPACE', ' ', ' ', 7), sp('\u2190', '\x1b[D', 'arrowleft'), sp('\u2193', '\x1b[B', 'arrowdown'), sp('\u2192', '\x1b[C', 'arrowright')]
];
const mods = { shift: false, caps: false, ctrl: false }, keyEls = {};
function refreshMods() {
  Object.entries(keyEls).forEach(([k, el]) => { const m = { shift: 'shift', capslock: 'caps', control: 'ctrl' }[k]; if (m) el.classList.toggle('mod', mods[m]); });
}
function press(key) {
  if (key.m) { mods[key.m] = !mods[key.m]; refreshMods(); return; }
  if (active < 0 || !slots[active]) return;
  const letter = /^[a-z]$/.test(key.n);
  const up = letter ? (mods.shift !== mods.caps) : mods.shift;
  let out = (up && key.s) ? key.s : key.n;
  if (mods.ctrl && letter) out = String.fromCharCode(key.n.charCodeAt(0) - 96);
  mods.shift = false; mods.ctrl = false; refreshMods();
  ipcRenderer.send('term-in', active, out);
  slots[active].term.focus();
}
krows.forEach(r => {
  const rd2 = document.createElement('div'); rd2.className = 'kr';
  r.forEach(key => {
    const d = document.createElement('div'); d.className = 'key'; d.textContent = key.l; d.style.flex = key.w || 1;
    d.addEventListener('mousedown', e => { e.preventDefault(); press(key); });
    keyEls[key.k] = d; rd2.appendChild(d);
  });
  $('kb').appendChild(rd2);
});
document.addEventListener('keydown', e => { const el = keyEls[e.key.toLowerCase()]; if (el) el.classList.add('on'); });
document.addEventListener('keyup', e => { const el = keyEls[e.key.toLowerCase()]; if (el) el.classList.remove('on'); });
