# Limitations

**English** · [Norsk](Begrensninger.md)

The simulation does not replace a prove-out on the machine. This is worth knowing:

- **Tool dimensions that are not in the program are estimated.** See [Tools in the simulation](Tools-in-the-simulation.md).
- **The milling head and the turret** are not included in the collision check.
- **Chuck and jaws** have typical catalogue dimensions until you correct them.
- **Thread milling** is shown without the thread form.
- **The time** is calibrated for Integrex only.
- **A line with only an angle** (`A` or `,A` without X and Z, where the next line gives the intersection) is not calculated. The program warns you.
- **Mazak:** rotation of the work offset with G92.5, mirroring of the B axis (M93) and figure rotation together with G68 are not simulated. The program warns you.
- **Inches (G20):** the toolpath is right, but stock, tools, limits and time are calculated in mm. The program warns you in Checks.
- **Cutting data** in the calculator are typical values.
- **Spindle direction** for rotating tools is not checked in milling mode on NTX.
- **STEP:** files with only finished triangles cannot be opened, and some face types are not read. The model window shows the number.
- **STL files** of the stock can be large, often around 100 MB.

Found a bug? Report it on [GitHub](https://github.com/Dandyyo/ChipHappens/issues). The repository is open to everyone, so do not attach your customer's programs or models.
