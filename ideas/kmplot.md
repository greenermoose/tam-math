# KmPlot

Source notes, from the clone listed in `ideas/sources` (commit c254ef7,
2026-11-24).

## What it is

KDE's function plotter, in C++ with Qt, under GPL-2.0-or-later. It
graphs on a 2D canvas only. Its function types (`kmplot/function.h`,
`Equation::Type`) are Cartesian, parametric (x and y), polar, implicit
and differential, plus constants. It has a crosshair trace and tools for
roots, extrema and areas.

## Ideas worth taking

- **One list of function types, chosen by syntax.** `f(x)=…` is
  Cartesian, `fx(t)` with `fy(t)` is parametric, `r(θ)` is polar,
  `f(x,y)=0` is implicit. Verdict: adopt (P05). tam-math chooses the
  type from what you type: `y = …`, `(x(t), y(t))`, `r = …`, or an
  equation in x and y.
- **Zoom around the pointer.** `zoomIn(e->position(), …)` keeps the point
  under the cursor fixed (`kmplot/view.cpp` line 3048). Verdict: adopt
  (P05, P06).
- **Wheel zoom only with Ctrl held.** Verdict: reject. On a graph canvas
  the plain wheel is the natural zoom, as in Desmos and GeoGebra. The
  plain wheel only scrolls in the formula list.
- **A crosshair that snaps to the selected curve, with the coordinates
  shown** (`updateCrosshairPosition`). Parametric and polar curves
  search t for the nearest point. Verdict: adopt the readout for
  `y = f(x)` (P05); consider snapping for parametric curves later.
- **Function tools: roots, minima, maxima, area under the curve.**
  Verdict: adopt the marks for roots and extrema in view (P05); area is
  under consider.
- **Sliders for parameters** (`ksliderwindow.cpp`). Verdict: consider.
  Desmos makes this the centre of its design.
- **Differential equations.** Verdict: reject for now. Out of scope.

## Things to avoid

- **A separate dialog for each function.** KmPlot edits functions in a
  side panel with many fields. tam-math keeps one text line per formula.

## Where to look

- `kmplot/view.cpp`: drawing, zoom, crosshair and trace.
- `kmplot/function.h`: function and equation types.
- `kmplot/parser.cpp`: the expression parser.
