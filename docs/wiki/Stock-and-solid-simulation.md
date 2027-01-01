# Stock and solid simulation

**English** · [Norsk](Emne-og-solid-simulering.md)

With **Solid stock** on, material is removed as the tools run: turning, milling, drilling and threading on the same workpiece, also after the part has moved to the second spindle.

## Entering the stock

**Plot → Stock**

![The stock in the plot](bilder/en/emne.png)

1. Choose **Cylinder** or **Block**.
2. Press **Suggest from the program** for a starting point. The suggestion is a cylinder.
3. Correct the dimensions to match the real stock. **Z of the front face** is where the stock begins, and it extends backwards in minus.
4. For tubes, enter **Inner diameter**.
5. Press **Save**.

### Second spindle

If the program uses two spindles, you get some more fields:

| Field | Meaning |
|---|---|
| Second spindle works on the same workpiece | The operations on spindle 2 continue on the workpiece from spindle 1 |
| Distance between work offsets | How far Z0 on the second spindle lies behind Z0 on the main spindle. If Z0 is the back face of the finished part, this is the length of the part. |
| Angle at transfer (C) | How much the part is turned when it is in the second spindle. Usually 0. |
| Mirror Y on the second spindle | Turn on if Y goes the opposite way there |

The distance is important. If it is wrong, everything on the back side is shifted. If you have a CAD model, the program can [find the distance](Comparing-with-a-CAD-model.md).

## Running the simulation

1. Turn on **Plot → Solid stock**. It is on by default.
2. Wait until the stock is calculated. The progress is shown above the plot.
3. Play with <kbd>F5</kbd>, or drag the playback bar.

If you only change comments, S, F or M codes and the tool still goes the same way, the stock is kept and not calculated again.

![The stock coloured by tool](bilder/en/etterverktoy.png)

| Choice | What it does |
|---|---|
| Section | Cuts the stock through the axis in XY, ZX and YZ, so you see internal shapes. 3D is shown whole. |
| Stock: by tool | Gives every surface the colour of the tool that made it |
| Stock: deviation from model | See [Comparing with a CAD model](Comparing-with-a-CAD-model.md) |
| Fine resolution | Twice as fine resolution. Uses more memory and time. |

The parted-off piece is shown together with the rest of the bar at the end of the program. If the second spindle goes on machining it, it moves along, and the bar behind the part is removed so it is not in the way. If the main spindle has more to do afterwards, the bar stays.

## Which line made the surface?

Click a surface on the stock. The cursor goes to the line, and the status bar shows the tool. If it does not find the line, try the middle of the surface.

## Saving the stock

**Save the stock as STL …** is in **Plot → Model …**. You get the stock as it is on the line shown. The files can be large.
