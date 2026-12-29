# Transfer to machine

**English** · [Norsk](Overføring-til-maskin.md)

The program is copied to a network folder or a USB drive. ChipHappens does not send over a serial cable (RS-232).

## Setting up the machines

**Transfer → Machine folders**

![Machine folders](bilder/en/mapper.png)

1. Press **+ Add machine**, give it a name, and choose the folder, for example `\\MAZAK1\PROGRAM`.
2. Choose what the file is to be called: the same name, or the O number. **Extension** can be `.EIA`. An empty field keeps the one the file has.
3. Choose line endings and character set. **As the file** changes nothing.
4. Press **Save**.

## Sending

1. Press **Transfer → Send to machine**.
2. Check folder and file name. The window tells you about errors in the program, unsaved changes, and whether the file already exists.
3. Press **Send**. If the file already exists, the button is called **Replace and send**.

The text in the editor is what is sent, even if it is not saved. **Send to folder/USB** lets you choose a folder there and then.

## Getting programs

The **Machines** tab in the side panel shows the files in the folders, with the newest first. Click a file to open it. **Open from machine** does the same with an ordinary file dialog.
