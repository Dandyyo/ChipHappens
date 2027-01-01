# Finding your way in the program

**English** · [Norsk](Finne-fram-i-programmet.md)

## Navigator

The **Navigator** tab in the side panel lists what is in the program.

1. Choose what to show with the buttons: tools, programs, calls, work offsets, stops, wait codes, N numbers, loops and jumps, or comments. You can choose more than one.
2. Type in **Filter the list** to narrow it down.
3. Click a row to go to the line.

Tools also show time, S, F and lowest Z. At the bottom you see the extent of the feed moves. Calls and jumps after ELSE are also in the list.

## Go to

<kbd>Ctrl</kbd>+<kbd>G</kbd> opens **Go to**. Type a line number, `N100`, `T3`, `O9100` or text. Choose with the arrow keys, and press <kbd>Enter</kbd>.

## Jumps

| Key | Goes to |
|---|---|
| <kbd>Alt</kbd>+<kbd>↓</kbd> / <kbd>Alt</kbd>+<kbd>↑</kbd> | Next / previous tool change |
| <kbd>F12</kbd> or <kbd>Ctrl</kbd>+click | GOTO target, subprogram, the contour of a turning cycle, or where the variable is set |
| <kbd>Alt</kbd>+<kbd>←</kbd> | Back to where you were, also in another file |

<kbd>F12</kbd> also works on subprograms with a name (`M98 <NAME>`), on N numbers in M98 H, M97 and M99 P, and on P and Q in G70–G73 and G270–G273. A subprogram in another file is only found when that file is open. Each tab remembers where you were in the program.

## Bookmarks

<kbd>Ctrl</kbd>+<kbd>B</kbd> sets or removes a bookmark on the line. <kbd>F8</kbd> goes to the next one, and <kbd>Shift</kbd>+<kbd>F8</kbd> to the previous one.

## Find and replace

1. Press <kbd>Ctrl</kbd>+<kbd>F</kbd>. If you have selected something on the line, it is used as the search text.
2. <kbd>F3</kbd> goes to the next match, and <kbd>Shift</kbd>+<kbd>F3</kbd> to the previous one.
3. **Replace** changes one match, **Replace all** changes them all.

**Match case** tells upper and lower case apart. **Regex** turns on regular expressions. They are not used on lines with more than 500 characters, and the search field tells you when that happens.

## Search in all open programs

![Search in all programs](bilder/en/sok.png)

<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>F</kbd> searches all the programs that are open. Click a match to go there. With **Expression** you can search for `T\d+ M6`, for example.

## Folding

Every operation and every subprogram can be folded into one line. Click the triangle in the margin, or use **NC functions → Fold all** and **Unfold all**.
