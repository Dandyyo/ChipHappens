# Settings

**English** · [Norsk](Innstillinger.md)

**View → Settings**

![Settings](bilder/en/innst.png)

## General

| Setting | Meaning |
|---|---|
| Språk / Language | Norwegian or English. The whole program changes when you press **Save**. Your NC programs are not changed. |
| Machine when the program does not reveal it | Used when the machine cannot be found from the code |
| Numbers without a decimal point | Whether `X100` is 100 mm or 0.100 mm. Choose the same as on the machine. Affects the plot, not the code. |
| Skip blocks with / | Whether lines with block skip are left out of the simulation |
| G43.4 on Integrex: the coordinates follow the part | Turn on if parameter F85 bit 2 is 0 |
| Reference point X, Y and Z | Machine zero seen from the part zero. Used for G28, G30 and G53. |
| Tailstock on QuickTurn | The M codes for tailstock forward and back |
| Custom macro codes | Codes that call macros, for example `G100=9010, M6=9001` |

## Appearance

Theme, font size, size of the whole window, and line endings in new files.

## Time calculation

Rapid, acceleration, tool change and other times for each machine. See [Time report](Time-report.md).

## Where is it stored?

| System | Folder |
|---|---|
| Windows | `%APPDATA%\ChipHappens` |
| Linux | `~/.config/chiphappens` |

The folder also holds the session, job info and the history. Take a copy of it if you change computers.
