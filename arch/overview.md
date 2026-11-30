# Overview

tam-math is one program in two layers.

- **The engine** (`src/engine/`, interface `include/tmath.h`) turns text
  into a tree, evaluates trees in `long double`, and formats numbers. It
  has no toolkit code. [engine.md](engine.md) has the details.
- **The window** (`src/ui/`, internal headers `ui.h` and `plot.h`) is
  built on tam-atom widgets: a row of mode tabs, one page per mode, a
  keys guide and a command palette laid over the pages, and a status
  line.

## Modules

| File | Job |
|---|---|
| `src/main.c` | Arguments, `-e`, `--screenshot`, the window and main loop |
| `ui/app.c` | Tabs, angle unit, memory, pages, guide, the key filter `app_key`, `app_run` |
| `ui/keys.c` | The action table: names, keys, summaries; keypad text by key code |
| `ui/simple.c` | Simple mode |
| `ui/scientific.c` | Scientific mode: tape, line, preview, function keys |
| `ui/history.c` | The tape, kept in `$XDG_STATE_HOME/tam-math/history` |
| `ui/palette.c` | Ctrl+E (actions, functions, constants) and Ctrl+F (history) |
| `ui/graph.c` | Graph mode: formula rows, view buttons, canvas input, PNG export |
| `ui/formula.c` | Classify a formula from its text; evaluate with x, y, t, θ bound |
| `ui/view2d.c` | The plane's transform, zoom about a point, tick steps |
| `ui/plot.c` | Text, alpha and long-polyline helpers |
| `ui/plot1d.c`, `plot2d.c`, `plot3d.c` | Renderers ([rendering.md](rendering.md)) |
| `ui/mathdisplay.c` | Formulas drawn as written |

## How a key travels

tam-atom calls `app_key` (installed with `atom_win_key_filter_set`)
before any widget sees a key:

1. Meta is never used; Ctrl+C copies the result unless the focused line
   has a selection, in which case the line copies it.
2. `keys_lookup` maps window-wide chords (Ctrl+Q, Ctrl+G, Ctrl+E,
   Alt+1..3, keypad Enter, Escape, zoom keys) to actions for `app_run`.
3. Keypad keys are matched by evdev code in `keys_keypad_text`, so they
   type digits and operators whatever the Num Lock state.
4. `*` and `/` typed into a calculator line become `×` and `÷`.
5. Anything else goes to the focused widget: the line (`atom_entry`
   gives editing, selection, undo, paste) or the graph canvas.

## State

`struct app` holds the calculation context (`struct tm_ctx`: angle
unit, `ans`, memory, variables, functions), the tape, and each mode.
Graph mode keeps its own context, rebuilt on every edit from the
scientific variables plus its own definitions, so a graph never changes
the scientific session.
