# Editing code

**English** · [Norsk](Endre-kode.md)

The functions are under **NC functions**. Everything can be undone with <kbd>Ctrl</kbd>+<kbd>Z</kbd>.

## Renumbering

**NC functions → Renumber**

1. Choose all lines, only lines that have N, or only tool changes.
2. Enter start and step, and press **Renumber**.

`GOTO`, `M98 H`, `M99 P` and P/Q in G70–G73 and G270–G273 are corrected automatically. You must check calculated jumps, such as `GOTO#1`, yourself. The lines between G10 L50 and G11 are not touched, because N is the number of a parameter there.

N can have five digits at most. If the numbers get larger, the renumbering stops, and you must choose a smaller step.

**Remove N** removes all N numbers. It does nothing when the program refers to N numbers in GOTO, M98 H, M99 P, G70–G73 or G270–G273.

## Changing many values

**NC functions → Change values**

1. Choose the address, for example Z or F.
2. Choose **Add**, **Multiply by** or **Set to**, and enter the value.
3. Choose the whole program or the selected lines.

Example: to lower the feed by 20 %, choose F, **Multiply by** and `0.8`. Values with variables are left as they are, and so are dimensions on lines with G28, G53, G65, G10 and similar. F and S in a macro call (G65) are changed. The spindle speed limit, work offsets, program numbers and counts are also left as they are. F in threading and tapping is the pitch, and does not change. If the tapping runs in mm/min, the program warns you when a new S or F gives the wrong pitch.

## Move, mirror and rotate

**NC functions → Move, mirror and rotate**, or right-click in the editor.

![Move, mirror and rotate code](bilder/en/xform.png)

Select the lines first if only part of the program is to be changed. The list shows each line before and after, and which lines are skipped. Nothing changes until you press **Change**.

| Choice | What it does |
|---|---|
| Move | Adds a value to X, Y and Z. X is added as it is written, that is in diameter when the program uses diameter. G53 is not moved, and you are told about the intermediate point in G28 and G30. |
| Mirror | Mirrors about a value on X, Y or Z. G2/G3 and G41/G42 are swapped when the mirroring lies in the working plane. Include everything from G41/G42 to G40. |
| Rotate | Rotates about a centre. A positive angle goes the same way as G3. |
| Scale | The same factor on all axes, or one per axis. The factor must be greater than 0, so use **Mirror** to mirror. Feed, spindle speed and the peck depth Q in drilling cycles are not changed. |
| Change address / Remove address | Swaps a letter, or removes it. Comments and macro expressions are not touched. Lines that already have the new address are skipped and listed. |
| R → I/J/K and I/J/K → R | Rewrites the centre of arcs. Full circles, and arcs so close to 180° that R would move the centre, are left as they are. |
| Absolute → incremental and back | G90 to G91. On lathes with U, V and W, X/Y/Z are swapped with those. The conversion is refused when the selection splits a loop, jumps out, calls a subprogram or contains G53. |

Always check the result in the plot before you run it.

### What you must change yourself

Some things cannot be recalculated. The line is then left as it is, and the list says why. This applies to, among other things,

- hole patterns, circle milling, engraving (G140) and G130
- the angle in G68 and G68.2 when you mirror or rotate
- I, J and K as a direction: with G41, G38 and chamfers
- the tool direction in G43.4 and G43.5
- X and C in G12.1 and G7.1. The depth can be moved.
- arcs and lines with an angle (`A`) when the axes have different factors

## Chamfer and radius at corners

The simulation calculates `,C` (chamfer) and `,R` (radius) between two straight G1 lines:

```
G1 X30. ,R6.
Y30. ,C4.
X-30.
```

If anything other than a straight feed line follows, the corner is shown sharp, and you are told about it.

## Tidying the text

| Button | What it does |
|---|---|
| Insert spaces / Remove spaces | Spaces between the words in the code |
| Upper case | Changes the code to capital letters |
| Remove comments / Remove empty lines | Removes what the machine does not need |
| Block skip (<kbd>Ctrl</kbd>+<kbd>/</kbd>) | Adds or removes `/` in front of the line |
| Comment | Puts the lines in parentheses. If all the selected lines are already commented out, the parentheses are removed. |

The lines stay selected afterwards, so the same button undoes it. Comments inside the line get `<` and `>` instead of parentheses, and `<` and `>` that were there before become `&<` and `&>`. Everything comes back when the comment is removed.

<kbd>Tab</kbd> and <kbd>Shift</kbd>+<kbd>Tab</kbd> indent and unindent the selected lines. <kbd>Ctrl</kbd>+<kbd>D</kbd> duplicates the line.
