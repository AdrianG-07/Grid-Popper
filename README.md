# Grid-Popper

A RISC-V (RV32IM) assembly program for MustyV-Playground, built for the CPE 2300 course
project. It draws an 8x8 grid, and each Enter press fills one square with a black tile,
right to left, top to bottom. After all 64 squares are filled, the next Enter clears the
grid.

## Status

| Objective | Type | Status |
|---|---|---|
| Draw a centered 8x8 grid | Core | C reference and assembly done |
| Fill one tile per Enter press | Core | C reference and assembly done |
| Enter on a full grid clears it at once | Core | C reference and assembly done |
| Backspace removes the last tile | Add-on | C reference and assembly done |

## Controls

| Key | Action |
|---|---|
| Enter | Fill the next tile; on a full grid (64 tiles), clear it |
| Backspace | Remove the last tile |

Holding a key counts as one press.

## Build and run

1. Open MustyV-Playground and load `src/grid_popper.s`.
2. No resolution setting is needed. The program reads the monitor size at startup and
   sizes the grid to fit. Any size works; smaller monitors just get smaller tiles.
3. Press Run, then click the screen so it receives keys.

## Files

- `src/grid_popper.s`: the assembly program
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
   |      Enter? ------ yes --> count == 64? -- yes --> draw_grid + PRESENT, count = 0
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
