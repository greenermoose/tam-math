# P06: Graphing in 3D (PH06)

- **Status:** implemented in 0.1.0 (2026-11-30); waits for Fred to try it
- **Goal:** a two-dimensional picture of three dimensions that you can
  turn, pan and zoom with a mouse and scroll wheel.

## Versions

- **0.1.0**
  - Surfaces `z = f(x, y)` on a 48 × 48 mesh, shaded by a fixed light
    and coloured by height, sorted back to front.
  - 3D curves `(x(t), y(t), z(t))` and points.
  - A box with x, y and z axes; z scaled to the box from the surface's
    own range, with the real ranges written underneath.
  - Left-drag turns (turntable, z up); right-drag, middle-drag or
    Shift+left-drag pans; the wheel zooms. Arrows turn and Shift+arrows
    pan from the keyboard; Ctrl+0 resets.

## Acceptance

- `tests/test_ui.c` test_graph turns, pans and zooms through tam-atom's
  pointer and wheel events.
- Fred tries the mouse on tam-pane.

## Dependencies

tam-atom 0.4.13 (canvas wheel, right and middle buttons, cursors).

## Risks

- The painter's algorithm draws intersecting surfaces wrongly where
  they cross. A depth buffer would fix it at more CPU.

## Open points

- Whether z should keep equal scale with x and y (Desmos) instead of
  fitting the box (gnuplot). Fitting is the default now.
