# Plot and playback

**English** · [Norsk](Plott-og-avspilling.md)

The plot follows the program while you type. Click a toolpath to go to the line, or move the cursor to see the line in the plot.

## Looking around

| Action | What it does |
|---|---|
| Drag | Moves the view. In 3D it rotates. |
| <kbd>Shift</kbd>+drag, or drag with the right button | Moves the view in 3D |
| Mouse wheel | Zoom |
| Double-click | Fits the view |

Choose **XY**, **ZX**, **YZ**, **3D** or **All** above the plot.

![Four views at once](../bilder/en/fire-visninger.png)

## Choosing what is shown

- **Show all / The tool at the cursor / Spindle 1 / Spindle 2** chooses which part of the toolpath you see.
- **Colour** shows the toolpath by motion, tool, programmed feed, actual speed or removal rate.
- The lightning bolt turns rapids on and off.
- **Simulate selected code** shows only the toolpath for the lines you have selected.
- The wrench makes the holder transparent, solid or hidden.
- **Compensated path** shows where the centre of the cutting radius goes with G41/G42. It is yellow, and is in the legend.

## Playing

| Key | What it does |
|---|---|
| <kbd>F5</kbd> | Play / pause |
| <kbd>F10</kbd> / <kbd>Shift</kbd>+<kbd>F10</kbd> | One block forward / back |

Drag the bar below the plot to jump in the program, and **Speed** to change the playback speed. The button with the crosshair plays to the cursor.

Red and yellow marks on the playback bar are errors and warnings. Hold the pointer over a mark to see what it is about, and right-click to go there.

## Stopping in the right place

**Breakpoint:** click in the margin at the line. Playback always stops there.

**Stop conditions:** open **Plot → Stop conditions**, and choose whether playback stops at

- violation of the [axis limits](Axis-limits.md)
- tool change
- M0 and M1
- rapid through the stock, and collisions with the chuck
- rapid below a Z value you set yourself

## Other

- **Tools and time → Start program** chooses which program in the file the simulation starts with. The choice is remembered, and follows the O number when the lines above it change.
- **Plot → Save image** saves the plot as PNG. The plot must be visible.
