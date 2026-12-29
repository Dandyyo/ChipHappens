# Time report

**English** · [Norsk](Tidsrapport.md)

**Tools and time → Time report**

![Time report](bilder/en/tid.png)

The report shows how long the program takes, divided into feed, rapid, tool change and other, and the time for each tool. Click a heading to sort, and a row to go to the tool. **Save as CSV …** gives you a file you can open in a spreadsheet. The file uses a semicolon between the columns in both languages.

## Calibrating against the machine

1. Run the program on the machine, and note the time.
2. Enter it, for example `1:18:00`, or `78` for minutes.
3. Press **Calibrate**.

The correction is used for all programs for that machine.

## How accurate is the time?

The time model is tuned to one real program on Integrex: calculated 1:18:02, on the machine 1 h 18 min. For the other machines the time is an estimate until you have calibrated.

You can also set rapid, acceleration, tool change time and more yourself under **View → Settings → Time calculation**.
