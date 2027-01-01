# Tools in the simulation

**English** · [Norsk](Verktøy-i-simuleringen.md)

**Plot → Tools …** or **Tools and time → Tools in simulation**

Tool dimensions are read from the comments at the tool change. Here you see what the program has found, and can correct it.

![The tool window](bilder/en/verktoy.png)

## Reading the list

| Column | Meaning |
|---|---|
| Source | **comment**: read from the program. **program**: worked out from the moves. **chosen**: you have set it yourself. **guessed** or **unknown**: should be corrected. |
| cm³ | How much the tool removes |
| Air | How much of the feed time the tool runs without cutting |

Double-click a row to go to the tool change.

## Correcting a tool

1. Select the tool in the list.
2. Change the dimensions on the right, or press **Replace from the catalog …** and search, for example `dnmg 08` or `bull 16`. The catalog has 339 tools.
3. The stock is recalculated right away.

Dimensions you set yourself take precedence over the comment, and are remembered for the same tool name and comment.

- **Use the comment** goes back to what is in the program.
- **Apply to same** uses the dimensions for all tools with the same comment.
- **Save to my tools …** adds the tool to the catalog.
- **Reset all** removes your choices for all the tools in the program.

## Holder and stick-out

Dimensions that are not given are estimated. A collision with estimated dimensions only gives a note. If a turning tool has no feed moves in the program, only the tip is checked in rapid. Enter **Holder diameter** (or **Shank width**) and **Stick-out** when you want a proper check. For rotating tools the window shows how far the tool must stick out for the holder to clear.

## Grooving tools

Check **Width** and **Programmed point**, that is, which corner the zero point is set to. The program tries to find them from the rest of the machining. If you have a CAD model, you can also use **Find grooving tool dimensions from the model**.

## Turning holder

Choose the holder under **Holder** to set the insert shape, corner and angle in one go. You can also enter the values yourself in **Lead angle κ**, **κ applies to** and **Corner**.

| Holder | Angle | Used for | Corner |
|---|---|---|---|
| PCLNR, PWLNR | 95° | Longitudinal turning and facing | 80° |
| DCRNR | 75° | External longitudinal turning | 100° |
| DCKNR | 75° | Facing | 100° |
| A..-PCKNR (boring bar) | 75° | Internal longitudinal turning | 100° |
| DSRNR, DSKNR | 75° | Longitudinal turning and facing | 90° |
| PDJNR, SVJBR | 93° | Profiling | 55°, 35° |
| SVVBN | 72.5° | Neutral | 35° |
| SVPBR, SVPCR | 117.5° | Profiling downwards | 35° |
| DCMNN | 50° | Neutral | 80° |
| PTFNR, STFCR | 91° | Facing with a square shank, longitudinal turning with a boring bar | 60° |
| A..-SDQCR (boring bar) | 107.5° | Internal | 55° |

- A CNMG insert has two 80° corners and two 100° corners. The 75° holders cut with the **100° corner**.
- **κ applies to** says whether the angle is measured from the feed along Z (**Longitudinal turning**) or along X (**Facing**).
- If the holder is tilted with the B axis, **Insert angle to holder** is set instead of κ, so the angle follows the holder.
- A 75° holder does not produce a 90° shoulder. The program warns when the insert does not clear the contour.

## Programmed point on turning tools

**Programmed point** says where on the insert the tool is measured. It is there for turning tools, external, internal and facing.

| Choice | Meaning |
|---|---|
| Tip | Where the tangents to the nose radius along X and Z meet. |
| Intersection point | Where the lines touching the whole insert in X and Z meet. This is what you get when the insert is touched off in X and Z. |

With a lead angle above 90° the two points are the same. Below 90° the next corner of the insert is outermost in the feed direction. With CNMG 120408 the intersection point is 2.917 mm from the tip: in Z on DCRNR and the PCKNR boring bar, and in X (radius) on DCKNR. The drawing shows the lines, and the text below the field shows the distance. **Inscribed circle** must be filled in, otherwise the point is an estimate.

Choose the one used when the tool was measured, otherwise the dimensions in the simulation are off by that distance.

## Insert angle to holder

With the holder at B45, the insert is often turned in the holder so that it still stands square to the part. Enter the angle between the base holder (the tool axis) and the insert in **Insert angle to holder**. The field is there for grooving, threading and turning tools.

| Angle | Meaning |
|---|---|
| 0 | The insert points straight ahead in the holder |
| 45 | The insert is turned 45°, and stands square to the part with B45 |
| 90 | The insert is across the holder |

- For **turning tools** the angle is that of the centre line of the insert: 0 for a neutral holder, 45 for PCLNR, 35 for DCRNR and 55 for DCKNR. It replaces the lead angle κ, which applies when the holder is not tilted.
- **The insert is turned** picks the side. **Automatic** takes the side that fits the toolpath. Choose yourself if the insert ends up on the wrong side.
- The line below shows the angle of the holder and the insert, measured from Z. The angle follows the holder, so the same tool stays correct when B changes.
- **Empty field:** the angle is found from the toolpath. That is an estimate, so check it against the tool in the machine.

## G41/G42

**The path with G41/G42** says whether the program describes the contour, or whether the path is the cutter centre and G41/G42 is only used for wear. **Automatic** decides from the lead-ins.

With a move in the G40 block, the tool goes straight from the compensated point to the programmed point. With G40 alone, the simulation shows the move in the next block. The manual for older Mazak controls (Matrix) says that the machine then moves in to the programmed point at once, so check it on your machine.

## Comments the program understands

English and Norwegian words both work, in either language.

| Comment | Read as |
|---|---|
| `CNMG 120408` | Turning tool, 80°, nose radius 0.8 |
| `PCLNR 2525M12` | Holder with 95° angle and 25 mm shank |
| `DCRNR 2525M12` | 75° holder for longitudinal turning, 100° corner |
| `DCKNR 2525M12` | 75° holder for facing, 100° corner |
| `A25R-SCLCR 09` | Boring bar Ø25 |
| `MGMN 300` | Grooving tool, width 3 |
| `GROOVE B=4 R=0.4` | Grooving tool, width 4, radius 0.4 |
| `PART OFF 3MM` | Grooving tool, width 3 |
| `SRDCN 2525M10` | Round insert Ø10 |
| `16ER 1.5 ISO` | Threading tool, 60° |
| `D16 R1`, `D16R1` or `END MILL 16MM R1` | End mill Ø16 with corner radius 1. `CR=1` is also read. |
| `SLITTING SAW D63X4` | Slitting saw Ø63, width 4 |
| `THREAD MILL M8` | Estimated as Ø6.4, and should be corrected |
| `DRILL D8`, `DRILL D8 CARBIDE` | Drill Ø8 with 118° or 140° point |
| `DRILL DIA 8.5` | Drill Ø8.5. `DRILL 8.5` is also read, but marked as guessed. |
| `880-D2500L25-03` | Drill Ø25 with a flat bottom |
| `Z4` or `4F` | Number of teeth |
| `LH` or `LEFT` | Left-hand cutting |

- The word for the tool comes before words for what it is used for: `DRILL D10.2 THREAD M12` is a drill.
- Holder codes can be written without spaces, such as `PCLNR2525M12`.
- H and D numbers for offsets are not taken as dimensions when the diameter is there too.
- If a turning tool has only a diameter, such as `FINISH Ø35H7`, it applies to the part and not the tool.
- Probes, stops, bar pullers and live centres are not read as drills or mills. If they are fed into the stock while turning, some of the stock is still removed.
- If the program has a tool list at the top, the way CAM systems write it, it is read when each line starts with the T number.
