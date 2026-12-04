# Grid-Popper tests

Run everything from the repo root:

```
tests/run_tests.sh
```

Needs `clang` (or `cc`) and Node 18 or newer. No npm install.

## What is tested

| Suite | File | What it checks |
|---|---|---|
| C unit tests | `c/test_grid_reference.c` | `reference/grid.c` on the host, with a fake framebuffer, key buffer and monitor size. Covers layout, tile order, Enter/Backspace/clear, key repeats, and a 3000-step random sequence checked against a count model. |
| Assembly tests | `asm/grid_popper.test.js` | `src/grid_popper.s` run on the MustyV RV32IM core. Checks startup layout at six monitor sizes, tile order through all 64 tiles, clear, Backspace, held keys, unknown keys, and a 300-step random sequence. After each step the whole grid is compared pixel by pixel with the spec. |
| Screenshots | written by the assembly tests | PNGs of the emulated screen in `screenshots/`. |

The assembly tests load the core from `.claude-docs/MustyV-Playground.html`
(its first `<script>` block), so they use the same emulator the Playground runs.
They fail if that file moves.

## Screenshots

| File | Scene |
|---|---|
| `01-startup-128x96.png` | empty grid on the smallest monitor |
| `02-startup-320x240.png` | empty grid on the 320x240 preset |
| `03-ten-tiles-320x240.png` | 10 Enter presses |
| `04-full-grid-320x240.png` | all 64 tiles |
| `05-cleared-320x240.png` | Enter on the full grid clears it |
| `06-backspace-320x240.png` | 3 Enter presses, then Backspace |

Screenshots are regenerated on every run of the assembly tests.
