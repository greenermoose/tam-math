# P05: Graphing in 1D and 2D (PH05)

- **Status:** implemented in 0.1.0 (2026-11-30); waits for Fred to try it
- **Goal:** type formulas and see them, with the kind of graph chosen
  from the formula, as Desmos and KmPlot do.

## Versions

- **0.1.0**
  - Formula list (12 rows) with colour dots that show or hide, the
    formula drawn as written, and its value or error.
  - Definitions (`a = 2`, `f(x) = x^2`) used by the other rows.
  - 1D: number line with a lane per formula: points, solutions of
    equations, shaded intervals with labelled ends.
  - 2D: `y = f(x)`, `x = g(y)`, polar, parametric, points, implicit
    curves (marching squares), shaded regions; roots, extrema and
    crossings marked, with a readout on hover.
  - Drag to pan, wheel to zoom around the pointer; Fit, Reset, + and −.
  - Ctrl+S saves the graph as a PNG.

## Acceptance

- `tests/test_ui.c` test_classify and test_graph pass, and the 1D and 2D
  renders are not blank.
- Fred tries it on tam-pane.

## Dependencies

tam-atom 0.4.13 (canvas wheel and buttons).

## Risks

- Implicit curves miss features thinner than a cell. Interval
  subdivision (HP Prime) is the robust fix if that matters.

## Open points

- Sliders for free parameters (P08).
