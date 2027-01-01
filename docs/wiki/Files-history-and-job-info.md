# Files, history and job info

**English** · [Norsk](Filer-historikk-og-jobbinfo.md)

## Opening and saving

- **Open:** <kbd>Ctrl</kbd>+<kbd>O</kbd>, or drag the files into the window. **Recently opened** is in the File menu and under Home.
- **Save:** <kbd>Ctrl</kbd>+<kbd>S</kbd>. **Save as:** <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>S</kbd>. **File → Save all** saves all changed files that are already on the disk. The status bar mentions new programs that do not have a file name yet.
- A dot in front of the name on the tab means that there are unsaved changes.
- Double-click a tab to rename the program. The next save then asks where to put the file.
- Click a tab with the middle button to close it.
- The next time you start, the same programs are opened. If a file is missing, its stock, model and marks are remembered until you open it again from the same place.
- A write-protected file cannot be saved. Use **Save as**.

If another program has changed the file while you had it open, ChipHappens asks whether you want to overwrite it or load it again. This can be undone with <kbd>Ctrl</kbd>+<kbd>Z</kbd>, and bookmarks and breakpoints follow the lines. If you open a file that is already open and has changed on the disk, it is loaded again.

### Two windows

You can start ChipHappens twice. The first window remembers the programs until next time. The second one does not, so it also asks you to save new programs when you close it. Settings and job info are shared between the windows.

### After a failure

If the programs from last time cannot be read, for example after a power cut, they are restored from a copy that is a few minutes old at most. The damaged file is kept in the settings folder as `session.odelagt.json`.

### Line endings

Choose CRLF or LF in the status bar. Most controls use CRLF. You choose what new files get under [Settings](Settings.md).

## History

Every save is kept, normally the last 60 for each file. If the file has been changed outside the editor, that version is also kept before you save over it. It is listed with the time of the save. If the version cannot be written, for example because the disk is full, the program tells you when you save.

1. Open **File → History …**. The file must have been saved at least once.
2. The column **Differs now** shows how many lines differ from what you have in the editor.
3. **Compare** opens the old version beside the new one. **Restore** puts it in the editor.

If you regret restoring, press <kbd>Ctrl</kbd>+<kbd>Z</kbd>. The file on the disk does not change until you save.

## Job info

Under **File → Job info …** you fill in customer, drawing number, revision, order, quantity, material, programmer and a note. This is included on the [setup sheet](Setup-sheet.md).

**Get from the program** reads the drawing number and revision from the comment on the O line. Job info is stored with the settings, not in the NC file.
