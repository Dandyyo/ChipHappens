# Axis limits

**English** · [Norsk](Endegrenser.md)

**Plot → Axis limits**

Gives an error when an axis goes further than you have allowed.

![Limits for each axis](bilder/en/grenser.png)

1. Choose the machine. The limits are stored for each machine.
2. Turn on **Check axis limits**.
3. Choose **Work coordinates** (as in the program) or **Machine coordinates** (from the reference point).
4. Tick the axes to be checked, and enter minimum and maximum. An empty field has no limit.
5. Press **Save**.

X is in diameter. C is counted around, so C370 is the same as C10.

**Fill in for Integrex i-450H S** sets B to −30–210 and Y to ±150. X and Z depend on the work offset and the tool length, and you must set them yourself.

Moves outside the limits are shown in [Checks](Checks-and-simulation-report.md) and turn red in the plot. With work coordinates, G28, G30 and G53 are not checked. If you choose machine coordinates, the reference point must be right under [Settings](Settings.md).
