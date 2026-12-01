# Grid-Popper

A RISC-V assembly program that works in the MustyV-Playground simulator created by Dr. Yasin. Our project makes a 32x32 grid, and each press of enter key fills a square with a black tile, going from right to left and top to bottom.

## Controls

| Key | Action |
|---|---|
| Enter | Fill the next tile; on a full grid, clear it |
| Backspace | Remove the last tile |

Holding a key counts as one press.

## Build and run

1. Open MustyV-Playground and load `src/grid_popper.s`.
2. Open the resolution dialogue, then choose the **320 x 240** preset, and apply it. The
   resolution is not stored in the `.s` file.
3. Press Run, then click the screen so it receives keys.

