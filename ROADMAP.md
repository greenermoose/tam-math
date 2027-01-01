# tam-math roadmap

tam-math is the Tamlinux calculator: simple, scientific and graphing
modes in one C17 program on libtam and tam-atom, running as a window on
the desktop or as text in the terminal.

- **Current version:** 0.2.0 (`dev`)
- **Progress:** PH01 to PH06 are implemented in 0.1.0. 0.1.1 rebuilt against
  tam-atom 0.4.15; 0.1.2 polishes the keys guide and the 3D axis labels (W2).
  0.1.4 and 0.1.5 add a header with a close button, open in simple mode and
  close with Escape (W6). 0.1.7 uses the standard header (W7). 0.1.8 uses
  the shared Guide (W8). 0.1.9 builds strictly from the given library
  prefixes (W9). 0.2.0 adds the shared `libtam-tui` terminal mode for
  Simple and Scientific calculation and `tam_ui_choose` selection (PH09,
  W10). PH07 and PH08 are planned.
- **Versioning:** 0.1.0 delivers the first six phases together. From
  here, each feature bumps the minor number and each fix the patch
  number; the phase a milestone belongs to is in its row below.

## Phase summary

| Phase | Versions | Goal | Plan | Status |
|---|---|---|---|---|
| PH01 | 0.1.0 | Repository and calculator survey | [P01-repository-and-survey.md](plans/P01-repository-and-survey.md) | Implemented |
| PH02 | 0.1.0 | The engine: parser, long double evaluation, functions, `-e` | [P02-engine.md](plans/P02-engine.md) | Implemented |
| PH03 | 0.1.0 | Simple mode | [P03-simple-mode.md](plans/P03-simple-mode.md) | Implemented |
| PH04 | 0.1.0 | Scientific mode, palette, keys guide | [P04-scientific-mode.md](plans/P04-scientific-mode.md) | Implemented |
| PH05 | 0.1.0 | Graphing in 1D and 2D | [P05-graphing-1d-2d.md](plans/P05-graphing-1d-2d.md) | Implemented |
| PH06 | 0.1.0 | Graphing in 3D with mouse turn, pan and zoom | [P06-graphing-3d.md](plans/P06-graphing-3d.md) | Implemented |
| PH09 | 0.2.0 | Terminal mode on `libtam-tui` and unified `--tui`/`--gui` launch | [P09-terminal-mode.md](plans/P09-terminal-mode.md) | Implemented (dev) |
| PH07 | 0.3.x | Our own arbitrary-precision engine | [P07-bignum-engine.md](plans/P07-bignum-engine.md) | Planned |
| PH08 | 0.4.x | Sliders, units and other survey ideas | [P08-later-ideas.md](plans/P08-later-ideas.md) | Planned |

## Decided

- 2026-11-30, Fred: build `tam-math` with simple, scientific and graphing
  modes; no dependencies other than libtam and tam-atom; runs under
  tam-pane; follows the keybinding standard; keypad numbers work. 3D
  must turn, pan and zoom with a mouse and scroll wheel.
- 2026-11-30, Fred: numbers are `long double` first; our own bignum
  engine is a later phase.
- 2026-11-30, Fred: the first session delivers all three modes, plus the
  tam-atom input additions they need (tam-atom 0.4.13 and 0.4.14).
- 2026-12-24, Fred: the window has a header with the version and a
  close X in the top right, and starts in simple mode (0.1.4).
- 2026-12-24, Fred: the header's name is right-aligned, with a v before
  the version, and Escape closes the window (0.1.5).
- 2026-12-30, Fred: `tam-math` runs as text (`libtam-tui`)
  in `tam-balm` and as a window (`tam-atom`) on the desktop from one
  command; terminal `--graph` falls back to Scientific mode with a
  status-line notice.

## Phases and milestones

### Phase PH01: Repository and survey (0.1.0) — [P01-repository-and-survey.md](plans/P01-repository-and-survey.md)

| Version | Milestone | Status |
|---|---|---|
| 0.1.0 | tam-idol 1.5.1 repository; survey of 12 calculators in `ideas/` | Implemented |

### Phase PH02: Engine (0.1.0) — [P02-engine.md](plans/P02-engine.md)

| Version | Milestone | Status |
|---|---|---|
| 0.1.0 | Parser, evaluation, functions, variables, user functions, formatting, `-e` | Implemented |

### Phase PH03: Simple mode (0.1.0) — [P03-simple-mode.md](plans/P03-simple-mode.md)

| Version | Milestone | Status |
|---|---|---|
| 0.1.0 | One line, one answer, twenty keys; keypad with Num Lock on or off | Implemented |

### Phase PH04: Scientific mode (0.1.0) — [P04-scientific-mode.md](plans/P04-scientific-mode.md)

| Version | Milestone | Status |
|---|---|---|
| 0.1.0 | Paper tape, live preview, labelled function keys, memory, bases, palette, guide | Implemented |

### Phase PH05: Graphing in 1D and 2D (0.1.0) — [P05-graphing-1d-2d.md](plans/P05-graphing-1d-2d.md)

| Version | Milestone | Status |
|---|---|---|
| 0.1.0 | Formula list, number line, curves, implicit curves, regions, points of interest, pan and zoom | Implemented |

### Phase PH06: Graphing in 3D (0.1.0) — [P06-graphing-3d.md](plans/P06-graphing-3d.md)

| Version | Milestone | Status |
|---|---|---|
| 0.1.0 | Shaded surfaces, 3D curves and points; mouse turn, pan and wheel zoom | Implemented |

### Phase PH09: Terminal mode (0.2.0) — [P09-terminal-mode.md](plans/P09-terminal-mode.md)

| Version | Milestone | Status |
|---|---|---|
| 0.2.0 | Simple and Scientific modes on `libtam-tui`, shared core, `--tui`/`--gui`, user key reload | Implemented (dev) |

### Phase PH07: Bignum engine (0.3.x) — [P07-bignum-engine.md](plans/P07-bignum-engine.md)

| Version | Milestone | Status |
|---|---|---|
| 0.3.0 | Decimal arbitrary precision for scientific mode | Planned |
| 0.3.1 | Exact fractions where short | Planned |

### Phase PH08: Later ideas (0.4.x) — [P08-later-ideas.md](plans/P08-later-ideas.md)

| Version | Milestone | Status |
|---|---|---|
| 0.4.0 | Sliders for free parameters in graph mode | Planned |
| 0.4.1 | Units and conversions | Planned |

## How a milestone is done

The acceptance checks in its phase plan pass, Fred tries the build, and
`VERSION`, the phase plan and this roadmap are updated in the same change.
