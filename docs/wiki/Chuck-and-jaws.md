# Chuck and jaws

**English** · [Norsk](Kjoks-og-bakker.md)

**Plot → Chuck and jaws**

Shows chuck and jaws around the stock, and checks that tool and holder clear them.

![10" chuck with soft jaws](bilder/en/kjoks.png)

1. Enter the [stock](Stock-and-solid-simulation.md) first, and have **Solid stock** on.
2. Click **Chuck and jaws**. The window opens, and the chuck is shown. Click again to turn it off.
3. Choose the spindle at the top, then chuck (8", 10", 12", 15" or custom dimensions) and jaws.
4. Fill in the clamping:

| Field | Meaning |
|---|---|
| Stock depth in the jaws | The depth of the step in the jaws |
| Z of the jaw front | An empty field calculates it from the end of the stock, and keeps the jaws clear of external turning. Measure the distance on the machine for a reliable check. |
| Clamping diameter | An empty field uses the diameter the stock has between the jaws |

5. Decide where the jaws are:

| Field | Meaning |
|---|---|
| Closer to centre, Further out | Moves all the jaws 1 mm per click |
| From centre to jaws | Radius from the centre to the inner end of the jaws. An empty field puts them slightly inside the clamping diameter. |
| Number of jaws, angle to the first jaw | The angle is counted from X+ when C is at 0 |
| Position each jaw separately | Separate distance and angle for each jaw. Empty fields follow the fields above. |

The step that holds the stock follows the clamping diameter. The window tells you when the jaws go into the stock, or when there is a gap between jaw and stock.

6. Correct the dimensions of chuck and jaws to match your own. **Radius on the top** rounds the outer edges on the end of the jaws facing the tool. The edge against the stock is sharp.

## Pie jaws

Choose **Pie jaws** under **Jaws**. The segments go all the way around the stock, and you set outer diameter, height, number and the gap between them. The outer diameter stays the same when you move the inner end, since the segments are bored out to fit the stock.

![Pie jaws with a radius on the top](bilder/en/segmentbakker.png)

## Collisions

At the bottom of the window you see whether anything collides. Collisions are also shown in [Checks](Checks-and-simulation-report.md) and on the playback bar, and playback can stop there.

> [!IMPORTANT]
> The dimensions are typical catalogue values, not measured on your machine. The milling head and the turret are not included in the check. If the holder dimensions are estimated, you get a note instead of an error.
