# Macro debugger

**English** · [Norsk](Makro-feilsøker.md)

**Home → Macro debugger** or <kbd>F11</kbd>

Goes through the program block by block, in and out of subprograms, and shows the values along the way.

![The macro debugger](../bilder/en/feilsoker.png)

## Going through the program

| Key | What it does |
|---|---|
| <kbd>F11</kbd> | Step in: next block, also into subprograms |
| <kbd>F10</kbd> | Step over: next block at the same level |
| <kbd>Shift</kbd>+<kbd>F11</kbd> | Step out: back to the calling program |
| <kbd>Shift</kbd>+<kbd>F10</kbd> | One block back |
| <kbd>F5</kbd> | Continue until something stops it |

You can also run to the line at the cursor, or right-click a line and choose **Debug from here**. **Call stack** shows which programs have called each other.

## Watching values

Enter a variable or an expression under **Watch**, for example `#100` or `#1*2+#2`, and press **Add**. You see the value now and before the last block. <kbd>F5</kbd> stops when one of them changes. System variables for position, modal codes and work offsets can also be used, for example `#5003`.

## Stopping on a condition

Turn on **Stop when**, and enter the condition, for example `#1 GT 10 AND #100 EQ 0`. <kbd>F5</kbd> also stops at breakpoints in the margin.

**Evaluate** gives the answer to an expression with the values where you are.

## The Macro tab

![The variables in the program](bilder/en/makro.png)

The **Macro** tab in the side panel shows all the variables, where they are set and read, and the value on the line shown. Click a line number to go there.

If a variable is set by the machine or another program, enter the value under **Start value**, or add it at the bottom. Output from `DPRNT` is also shown here.
