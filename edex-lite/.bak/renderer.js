const { ipcRenderer } = require('electron');
const { Terminal } = require('@xterm/xterm');
const { FitAddon } = require('@xterm/addon-fit');
const os = require('os'), fs = require('fs'), path = require('path');
const $ = id => document.getElementById(id);

// Terminal
const term = new Terminal({
  fontFamily: 'monospace', fontSize: 14, cursorBlink: true,
  theme: { background: '#0a1118', foreground: '#aacfd1', cursor: '#00e5ff' }
});
const fit = new FitAddon();
term.loadAddon(fit);
term.open($('term'));
const doFit = () => { try { fit.fit(); } catch (_) {} };
doFit();
term.onData(d => ipcRenderer.send('term-in', d));
term.onResize(({ cols, rows }) => ipcRenderer.send('term-resize', cols, rows));
ipcRenderer.on('term-out', (e, d) => term.write(d));
window.addEventListener('resize', doFit);
setTimeout(() => { doFit(); ipcRenderer.send('term-resize', term.cols, term.rows); term.focus(); }, 300);

// Clock
function tick() {
  const n = new Date();
  $('clock').textContent = n.toLocaleTimeString([], { hour12: false });
  $('date').textContent = n.toDateString();
}
tick(); setInterval(tick, 1000);

// System info
$('host').textContent = os.hostname();
$('user').textContent = os.userInfo().username;
let prev = os.cpus().map(c => c.times);
function stats() {
  const cur = os.cpus().map(c => c.times);
  let idle = 0, total = 0;
  cur.forEach((t, i) => {
    const p = prev[i];
    const dIdle = t.idle - p.idle;
    const dTotal = (t.user - p.user) + (t.nice - p.nice) + (t.sys - p.sys) + (t.irq - p.irq) + dIdle;
    idle += dIdle; total += dTotal;
  });
  prev = cur;
  const cpu = total ? Math.round(100 * (1 - idle / total)) : 0;
  $('cpuv').textContent = cpu + '%'; $('cpub').style.width = cpu + '%';
  const used = os.totalmem() - os.freemem();
  const pct = Math.round(100 * used / os.totalmem());
  $('ramv').textContent = (used / 1073741824).toFixed(1) + ' / ' + (os.totalmem() / 1073741824).toFixed(1) + ' GB';
  $('ramb').style.width = pct + '%';
  const s = os.uptime();
  $('up').textContent = Math.floor(s / 3600) + 'h ' + Math.floor((s % 3600) / 60) + 'm';
  $('load').textContent = os.loadavg().map(x => x.toFixed(2)).join(' ');
}
stats(); setInterval(stats, 1500);

// File grid
let cwd = os.homedir();
function listDir(dir) {
  try {
    const ents = fs.readdirSync(dir, { withFileTypes: true })
      .sort((a, b) => (b.isDirectory() - a.isDirectory()) || a.name.localeCompare(b.name))
      .slice(0, 300);
    cwd = dir;
    $('cwd').textContent = dir;
    const box = $('files'); box.innerHTML = '';
    const add = (label, cls, fn) => {
      const d = document.createElement('div');
      d.className = 'f ' + cls; d.textContent = label;
      if (fn) d.onclick = fn;
      box.appendChild(d);
    };
    if (dir !== '/') add('..', 'd', () => listDir(path.dirname(dir)));
    ents.forEach(e => e.isDirectory()
      ? add(e.name + '/', 'd', () => listDir(path.join(dir, e.name)))
      : add(e.name, ''));
  } catch (err) { $('cwd').textContent = dir + ' (' + err.code + ')'; }
}
listDir(cwd);
