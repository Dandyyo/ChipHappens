const { contextBridge, ipcRenderer, webUtils } = require('electron');
contextBridge.exposeInMainWorld('desk', {
  open: () => ipcRenderer.invoke('open'), save: o => ipcRenderer.invoke('save', o),
  dropped: fs => ipcRenderer.invoke('read', fs.map(f => webUtils.getPathForFile(f))),
  onOpen: f => ipcRenderer.on('open', (_, r) => f(r)), onSaveAll: f => ipcRenderer.on('saveAll', () => f()),
  dirty: d => ipcRenderer.send('dirty', d), ready: () => ipcRenderer.send('ready'), closeNow: ok => ipcRenderer.send('closeNow', ok)
});
