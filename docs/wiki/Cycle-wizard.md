# Cycle wizard

**English** · [Norsk](Syklusveiviser.md)

**Home → Cycle wizard** or <kbd>F9</kbd>

The wizard fills in a cycle from a form, and can also change a cycle that is already in the program.

![The wizard editing a G271](bilder/en/syklus.png)

## Inserting a new cycle

1. Put the cursor where the cycle should go, and press <kbd>F9</kbd>.
2. Choose the cycle at the top.
3. Fill in the fields. The red ones are required. Counts, and times in milliseconds, must be whole numbers.
4. Check the code at the bottom, and press **Insert**.

## Changing a cycle

Put the cursor on the line with the cycle, and press <kbd>F9</kbd>. The values are read in, and the button is now called **Update**. Only the fields you change are rewritten. N numbers, M codes and comments are left as they are. Fields that are not on the line are empty.

## Which cycles are there?

| Group | Cycles |
|---|---|
| Turning | G270–G276, G290, G292, G294 |
| Drilling, lathe cycles | G283, G284, G284.2, G285, G287, G288 |
| Drilling, milling cycles | G73, G74, G76, G81–G85, G84.2, G87, G89 |
| Hole patterns | G34.1, G35, G36, G37.1 |
| Special functions | G01.1, G07.1, G08.5, G12, G12.1, G34, G43.4, G51.2, G68, G68.2, G130, G140, G148 |

Hole patterns, G130 and G148 are written correctly, but are not part of the [simulation](Limitations.md).

> [!NOTE]
> The cycles follow the format of Mazak Integrex (SmoothAi). Check the format in the manual when you write for another machine. On NTX, Fanuc lathes and QuickTurn, G73–G89 mean something else, so the wizard does not change them there. Use the [NC assistant](NC-assistant.md).
