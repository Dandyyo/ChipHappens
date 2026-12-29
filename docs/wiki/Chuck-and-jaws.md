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
| Z of the jaw front | An empty field calculates it from the end of the stock. Measure the distance on the machine for a reliable check. |
| Clamping diameter | An empty field uses the diameter the stock has between the jaws |
| Number of jaws, angle to the first jaw | The angle is counted from X+ when C is at 0 |

5. Correct the dimensions of chuck and jaws to match your own.

At the bottom of the window you see whether anything collides. Collisions are also shown in [Checks](Checks-and-simulation-report.md) and on the playback bar, and playback can stop there.

> [!IMPORTANT]
> The dimensions are typical catalogue values, not measured on your machine. The milling head and the turret are not included in the check. If the holder dimensions are estimated, you get a note instead of an error.
