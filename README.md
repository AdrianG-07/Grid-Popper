# Grid-Popper

A RISC-V (RV32IM) assembly program for MustyV-Playground, built for the CPE 2300 course
project. It draws a 32x32 grid, and each Enter press fills one square with a black tile,
right to left, top to bottom.

## Status

| Objective | Type | Status |
|---|---|---|
| Draw a centered 32x32 grid | Core | C reference done, assembly in progress |
| Fill one tile per Enter press | Core | C reference done, assembly in progress |
| Enter on a full grid clears it at once | Core | C reference done, assembly in progress |
| Backspace removes the last tile | Add-on | C reference done, assembly in progress |

## Controls

| Key | Action |
|---|---|
| Enter | Fill the next tile; on a full grid, clear it |
| Backspace | Remove the last tile |

Holding a key counts as one press.

## Build and run

1. Open MustyV-Playground and load `src/grid_popper.s`.
2. Open the resolution dialog, choose the **320 x 240** preset, and apply it. The
   resolution is not stored in the `.s` file.
3. Press Run, then click the screen so it receives keys.

## Files

- `src/grid_popper.s`: the assembly program (in progress)
- `reference/grid.c`: C reference version the assembly follows
- `reference/objectives`: objective requirements

## Flowchart:

```
start -> draw_grid + PRESENT, count = 0
              |
              v
   +----> read key buffer
   |          |
   |      key == 0? --- yes --> (back to read key buffer)
   |          | no
   |      Enter? ------ yes --> count == 1024? -- yes --> draw_grid + PRESENT, count = 0
   |          | no                   | no
   |          |                  fill_tile(count, black) + PRESENT, count++
   |          |
   |      Backspace? -- yes --> count > 0? -- yes --> count--, fill_tile(count, white) + PRESENT
   |          | no                   | no: nothing
   |          v
   |      wait for release, empty key buffer   (every branch above ends here)
   |          |
   +----------+
```