# Measuring

**English** · [Norsk](Måling.md)

**Plot → Measure**, or the ruler above the plot

![Distance between two corners](bilder/en/maaling.png)

| Measurement | What to do |
|---|---|
| Distance | Click two points. You get the distance and the difference in X, Y and Z. Between two parallel surfaces the perpendicular distance is also shown. |
| Diameter | Click a hole, a pin, a radius, a turned surface, or an arc in the toolpath. On a chamfer or taper around the spindle you get the diameter where you click. |
| Angle | Click two surfaces, or two lines in the toolpath |
| Depth | Click the surface to measure from, and then the bottom |

The pointer snaps to edges (triangle), corners (square) and the end of the toolpath (ring).

- **Snap to the toolpath too** lets you measure on the toolpath as well as the stock.
- **Copy** puts the result on the clipboard.
- <kbd>Esc</kbd> clears the measurement. Press it again to finish.

You measure on the stock as it is on the line shown. Without **Solid stock** you can only measure on the toolpath.

If it says “Short arc”, the diameter is calculated from a small part of the circumference and is less certain. A taper away from the spindle axis has no single diameter, so you get a message instead.

The measurement is cleared when you change program.
