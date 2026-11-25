const { app, BrowserWindow, ipcMain } = require('electron');
const pty = require('node-pty');
const os = require('os');
const fs = require('fs');
const { exec } = require('child_process');

app.disableHardwareAcceleration();
app.commandLine.appendSwitch('no-sandbox');
app.commandLine.appendSwitch('ozone-platform', 'x11');

let win;
const shells = {};

function create() {
  win = new BrowserWindow({
    width: 1400, height: 860, backgroundColor: '#05080c', autoHideMenuBar: true,
    webPreferences: { nodeIntegration: true, contextIsolation: false }
  });
  win.loadFile('index.html');
}

ipcMain.on('term-new', (e, id, cols, rows) => {
  const sh = pty.spawn(process.env.SHELL || 'bash', [], {
    name: 'xterm-256color', cols: cols || 100, rows: rows || 30, cwd: os.homedir(), env: process.env
  });
  shells[id] = sh;
  sh.onData(d => { if (win && !win.isDestroyed()) win.webContents.send('term-out', id, d); });
  sh.onExit(() => {
    delete shells[id];
    if (win && !win.isDestroyed()) win.webContents.send('term-exit', id);
  });
});
ipcMain.on('term-in', (e, id, d) => shells[id] && shells[id].write(d));
ipcMain.on('term-resize', (e, id, c, r) => { try { shells[id] && shells[id].resize(c, r); } catch (_) {} });
ipcMain.handle('term-cwd', (e, id) => {
  try { return fs.readlinkSync('/proc/' + shells[id].pid + '/cwd'); } catch (_) { return null; }
});
ipcMain.handle('procs', () => new Promise(res =>
  exec('ps -eo pid,pcpu,pmem,comm --sort=-pcpu --no-headers | head -8', (err, out) => res(err ? '' : out))
));

app.whenReady().then(create);
app.on('window-all-closed', () => {
  Object.values(shells).forEach(s => { try { s.kill(); } catch (_) {} });
  app.quit();
});
