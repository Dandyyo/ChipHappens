# Tool load

**English** · [Norsk](Belastning.md)

**Tools and time → Load**

Shows how hard the tool works through the program, and where there are peaks. The feed in the program is not changed.

![Removal rate with one peak](bilder/en/belastning.png)

1. Enter the [stock](Stock-and-solid-simulation.md), and have **Solid stock** on.
2. Choose what you want to see: chip thickness, chip cross section, removal rate, stepover or depth of cut.
3. Choose one tool, or **All tools**.
4. Set the limit for what counts as a peak. 160 % means 1.6 times the normal level for the tool.

The black line is the normal level. Peaks are red in the graph and are listed below it, with the largest first. Click the graph or the list to go to the line. Hold the pointer over the graph for all the numbers.

**Warn in Checks** adds the peaks as warnings in [Checks](Checks-and-simulation-report.md).

If the number of teeth is not given, an estimate is used. You can then still compare along the program, but the numbers in mm are only right once the number is set under [Tools](Tools-in-the-simulation.md).
