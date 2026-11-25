const { app, BrowserWindow, ipcMain } = require('electron');
const pty = require('node-pty');
const os = require('os');

app.disableHardwareAcceleration();
app.commandLine.appendSwitch('no-sandbox');
app.commandLine.appendSwitch('ozone-platform', 'x11');

let win, shell;

function create() {
  win = new BrowserWindow({
    width: 1280, height: 800, backgroundColor: '#05080c', autoHideMenuBar: true,
    webPreferences: { nodeIntegration: true, contextIsolation: false }
  });
  win.loadFile('index.html');
  win.webContents.on('did-finish-load', () => {
    shell = pty.spawn(process.env.SHELL || 'bash', [], {
      name: 'xterm-256color', cols: 100, rows: 30, cwd: os.homedir(), env: process.env
    });
    shell.onData(d => { if (!win.isDestroyed()) win.webContents.send('term-out', d); });
    shell.onExit(() => app.quit());
  });
}

ipcMain.on('term-in', (e, d) => shell && shell.write(d));
ipcMain.on('term-resize', (e, c, r) => { try { shell && shell.resize(c, r); } catch (_) {} });
app.whenReady().then(create);
app.on('window-all-closed', () => { if (shell) shell.kill(); app.quit(); });
