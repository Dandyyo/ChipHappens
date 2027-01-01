# Comparing with a CAD model

**English** · [Norsk](Sammenligne-med-CAD-modell.md)

**Plot → Model …**

Opens a STEP or STL file and colours the stock by deviation.

![The tilted face is red because it is milled too deep](../bilder/en/avvik.png)

| Colour | Meaning |
|---|---|
| Green | Within tolerance |
| Blue | Material left |
| Red | Overcut |

## What to do

1. Enter the [stock](Stock-and-solid-simulation.md), and have **Solid stock** on.
2. Drag the model into the window, or open **Plot → Model …** and press **Choose model …**.
3. The position is found automatically when the stock has been calculated. If only a small part of the model matched, check the position yourself. You can change axis, angle and offset.
4. Set **Tolerance**. It is 0.1 mm by default.
5. **Result** shows the shares, and where there is an overcut. Click the line number to go to the line that cut too deep. Large deviations are shown as “over 5 mm”.

The colours apply to the stock on the line shown. During playback the stock may be shown without colours. They appear when playback stops. Go to the end of the program to see the finished part. For tight tolerances you should turn on **Fine resolution**.

STEP files carry their own unit. For STL you choose mm or inches.

## Dimensions the model can give you

- **Distance between the spindles:** if the length of the model does not match the distance you have set, the window suggests the right one. Press **Use**.
- **Grooving tools:** **Find grooving tool dimensions from the model** tries standard widths and finds which corner is programmed. Set the distance between the spindles first.

## When the model cannot be read

The window tells you when some faces could not be read. The deviation is not correct near them. STEP files that only contain finished triangles (“tessellated”) cannot be opened. In that case, export as ordinary STEP or as STL.
