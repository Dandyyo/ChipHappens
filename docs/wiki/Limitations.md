# Limitations

**English** · [Norsk](Begrensninger.md)

The simulation does not replace a prove-out on the machine. This is worth knowing:

- **Tool dimensions that are not in the program are estimated.** See [Tools in the simulation](Tools-in-the-simulation.md).
- **The milling head and the turret** are not included in the collision check.
- **Chuck and jaws** have typical catalogue dimensions until you correct them.
- **Thread milling** is shown without the thread form.
- **The time** is calibrated for Integrex only.
- **Inches (G20):** the toolpath is right, but stock, tools, limits and time are calculated in mm. The program warns you in Checks.
- **Cutting data** in the calculator are typical values.
- **Spindle direction** for rotating tools is not checked in milling mode on NTX.
- **STEP:** files with only finished triangles cannot be opened, and some face types are not read. The model window shows the number.
- **STL files** of the stock can be large, often around 100 MB.

Found a bug? Report it on [GitHub](https://github.com/Dandyyo/ChipHappens/issues). The repository is open to everyone, so do not attach your customer's programs or models.
