# Editing code

**English** · [Norsk](Endre-kode.md)

The functions are under **NC functions**. Everything can be undone with <kbd>Ctrl</kbd>+<kbd>Z</kbd>.

## Renumbering

**NC functions → Renumber**

1. Choose all lines, only lines that have N, or only tool changes.
2. Enter start and step, and press **Renumber**.

`GOTO`, `M98 H`, `M99 P` and P/Q in G70–G73 are corrected automatically. You must check calculated jumps, such as `GOTO#1`, yourself.

**Remove N** removes all N numbers. It does nothing when the program refers to N numbers in GOTO, M98 H, M99 P or G70–G73.

## Changing many values

**NC functions → Change values**

1. Choose the address, for example Z or F.
2. Choose **Add**, **Multiply by** or **Set to**, and enter the value.
3. Choose the whole program or the selected lines.

Example: to lower the feed by 20 %, choose F, **Multiply by** and `0.8`. Lines with variables, G28, G53, G65, G10 and similar are not touched.

## Move, mirror and rotate

**NC functions → Move, mirror and rotate**, or right-click in the editor.

![Move, mirror and rotate code](bilder/en/xform.png)

Select the lines first if only part of the program is to be changed. The list shows each line before and after, and which lines are skipped. Nothing changes until you press **Change**.

| Choice | What it does |
|---|---|
| Move | Adds a value to X, Y and Z. X is added as it is written, that is in diameter when the program uses diameter. |
| Mirror | Mirrors about a value on X, Y or Z. G2/G3 and G41/G42 are swapped when the mirroring lies in the working plane. |
| Rotate | Rotates about a centre. A positive angle goes the same way as G3. |
| Scale | The same factor on all axes, or one per axis. Feed and spindle speed are not changed. |
| Change address / Remove address | Swaps a letter, or removes it. Comments and macro expressions are not touched. |
| R → I/J/K and I/J/K → R | Rewrites the centre of arcs. Full circles cannot be written with R and are left as they are. |
| Absolute → incremental and back | G90 to G91. On lathes with U, V and W, X/Y/Z are swapped with those. |

Always check the result in the plot before you run it.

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
| Comment | Puts the line in parentheses, or removes them |

<kbd>Ctrl</kbd>+<kbd>D</kbd> duplicates the line.
