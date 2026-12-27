// Skrivebordsskall for NC Editor (Windows og Linux)
const { app, BrowserWindow, ipcMain, dialog, shell, Menu } = require('electron');
const fs = require('fs'), path = require('path');
app.setName('NC Editor');
if (!app.requestSingleInstanceLock()) app.quit();
let win, ready = false, dirty = false, force = false, pending = [];
const listFile = () => path.join(app.getPath('userData'), 'filer.json');
const known = new Map(); // sti -> mtime. Bare filer brukeren selv har åpnet eller lagret kan skrives.
const remember = p => { try { known.set(p, fs.statSync(p).mtimeMs); } catch { known.set(p, 0); } try { fs.writeFileSync(listFile(), JSON.stringify([...known].slice(-200))); } catch {} };
const MAX = 200 * 1024 * 1024;
function read(p) {
  p = path.resolve(p); if (fs.statSync(p).size > MAX) throw new Error('Filen er for stor');
  const b = fs.readFileSync(p); let text, enc = 'utf8';
  try { text = new TextDecoder('utf-8', { fatal: true }).decode(b); } catch { text = b.toString('latin1'); enc = 'latin1'; }
  if (text.slice(0, 4000).includes('\0')) throw new Error('Ikke en tekstfil');
  remember(p); return { path: p, name: path.basename(p), text, enc };
}
function readAll(ps) { const r = [], e = []; for (const p of ps) { try { r.push(read(p)); } catch (x) { e.push(path.basename(p) + ': ' + x.message); } } if (e.length) dialog.showMessageBox(win, { type: 'warning', title: 'NC Editor', message: 'Kunne ikke åpne', detail: e.join('\n') }); return r; }
const filters = [{ name: 'Alle filer', extensions: ['*'] }, { name: 'NC-programmer', extensions: ['nc', 'cnc', 'tap', 'txt', 'min', 'eia', 'mpf', 'spf', 'gcode', 'ngc', 'ptp', 'pim', 'prg'] }];
const args = a => a.slice(app.isPackaged ? 1 : 2).filter(x => !x.startsWith('-')).filter(x => { try { return fs.statSync(x).isFile(); } catch { return false; } });
const send = ps => { if (!ps.length) return; if (ready) win.webContents.send('open', readAll(ps)); else pending.push(...ps); };
function create() {
  Menu.setApplicationMenu(null);
  win = new BrowserWindow({ width: 1440, height: 900, minWidth: 700, minHeight: 500, show: false, backgroundColor: '#3f5b4b', title: 'NC Editor', icon: path.join(__dirname, 'icon.png'), webPreferences: { preload: path.join(__dirname, 'preload.js'), contextIsolation: true, sandbox: true, nodeIntegration: false, spellcheck: false } });
  win.once('ready-to-show', () => { win.maximize(); win.show(); });
  win.webContents.setWindowOpenHandler(({ url }) => { if (/^https:/.test(url)) shell.openExternal(url); return { action: 'deny' }; });
  win.webContents.on('will-navigate', e => e.preventDefault());
  win.on('close', e => {
    if (force || !dirty) return; e.preventDefault();
    const r = dialog.showMessageBoxSync(win, { type: 'question', title: 'NC Editor', message: 'Du har endringer som ikke er lagret.', buttons: ['Lagre alle', 'Lukk uten å lagre', 'Avbryt'], defaultId: 0, cancelId: 2, noLink: true });
    if (r === 0) win.webContents.send('saveAll'); else if (r === 1) { force = true; win.close(); }
  });
  win.loadFile(path.join(__dirname, 'app', 'index.html'));
}
app.on('second-instance', (_, a) => { if (!win) return; if (win.isMinimized()) win.restore(); win.focus(); send(args(a)); });
app.commandLine.appendSwitch('disable-component-update');
app.whenReady().then(() => {
  require('electron').session.defaultSession.setSpellCheckerEnabled(false);
  try { for (const [p, t] of JSON.parse(fs.readFileSync(listFile(), 'utf8'))) known.set(p, t); } catch {}
  ipcMain.handle('open', async () => { const r = await dialog.showOpenDialog(win, { title: 'Åpne NC-programmer', properties: ['openFile', 'multiSelections'], filters }); return r.canceled ? [] : readAll(r.filePaths); });
  ipcMain.handle('read', (_, ps) => readAll(ps.filter(p => typeof p === 'string' && p)));
  ipcMain.handle('save', async (_, o) => {
    try {
      let p = o.path && known.has(path.resolve(o.path)) ? path.resolve(o.path) : null;
      if (p && !o.force) { let t = null; try { t = fs.statSync(p).mtimeMs; } catch {} if (t != null && known.get(p) && Math.abs(t - known.get(p)) > 1) return { conflict: true }; }
      if (!p) { const r = await dialog.showSaveDialog(win, { title: 'Lagre NC-program', defaultPath: o.path || o.name, filters }); if (r.canceled) return null; p = r.filePath; }
      fs.writeFileSync(p, Buffer.from(o.text, o.enc === 'latin1' ? 'latin1' : 'utf8')); remember(p); return { path: p, name: path.basename(p) };
    } catch (e) { return { error: e.message }; }
  });
  ipcMain.on('dirty', (_, d) => { dirty = !!d; });
  ipcMain.on('ready', () => { ready = true; const p = pending; pending = []; send(p); });
  ipcMain.on('closeNow', (_, ok) => { if (ok) { force = true; win.close(); } });
  pending.push(...args(process.argv)); create();
});
app.on('window-all-closed', () => app.quit());
