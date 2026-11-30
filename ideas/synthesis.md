# Calculator survey: synthesis

Survey date: 2026-11-30. Start here. Each project has its own file in
this folder with the evidence and a verdict on each idea.

## What was surveyed

| Project | Kind | License | Numbers | Notes from |
| --- | --- | --- | --- | --- |
| [Qalculate!](qalculate.md) | desktop, CLI | GPL-2.0 | MPFR/GMP, exact | source |
| [GNOME Calculator](gnome-calculator.md) | desktop | GPL-3.0 | MPFR | source |
| [galculator](galculator.md) | desktop (dormant since 2015) | GPL-2.0 | `__float128` or double | source |
| [KCalc](kcalc.md) | desktop | GPL-2.0+ | GMP/MPFR (knumber) | source |
| [SpeedCrunch](speedcrunch.md) | desktop, keyboard-first | GPL | own decimal, ~78 digits | source |
| [KmPlot](kmplot.md) | 2D plotter | GPL-2.0+ | double | source |
| [KAlgebra](kalgebra.md) | console, 2D/3D graphs | GPL-2.0 | double | source |
| [NumWorks Epsilon](numworks.md) | handheld firmware | non-free (NC) | own | source |
| [Desmos](desmos.md) | web, 2D/3D | proprietary | — | docs |
| [GeoGebra](geogebra.md) | web/Java, 2D/3D | non-commercial | — | docs |
| [TI-84 Plus CE](ti-84-plus-ce.md) | handheld | proprietary | — | known design |
| [HP Prime](hp-prime.md) | handheld | proprietary | — | docs, forums |

No code is taken from any of them. Every idea below is re-implemented
from the description, so `UPSTREAM.md` lists nothing and `COPYRIGHT`
needs no third-party notices.

## Simple mode: as little as possible

Every desktop calculator has a basic keypad mode. KCalc's own
description, "only the basic calculator buttons are shown", is the
target, and tam-math goes further:

- One large display line and a 4×5 grid: digits, `.`, `+ − × ÷`, `=`,
  `C`, `⌫`, `%` and `±`. No menu, history panel, memory or settings
  (KCalc, GNOME Basic).
- The keyboard and keypad do everything the buttons do. Keypad digits
  work whether Num Lock is on or off (GNOME Calculator). `*` and `/` are
  shown as `×` and `÷` (GNOME).
- Escape clears, Backspace deletes, and Enter, keypad Enter or `=` gives
  the answer (all of them). `Ctrl+C` copies the answer.
- The display holds the whole expression, so `2 + 3 × 4` gives 14, with
  normal operator precedence. Immediate-execution keypads give 20, which
  confuses people.

## Scientific mode: complete, but easy

- **Paper tape.** An expression line under a scrolling list of earlier
  results. Click a row, or press Up from the line, to recall it
  (galculator paper mode, SpeedCrunch, GNOME history).
- **Live preview** of the result while typing (SpeedCrunch).
- **Buttons grouped and labelled, one function per button**, with no INV
  or 2nd key. Each inverse sits beside its function (SpeedCrunch's
  pairing; this avoids galculator's INV and HYP).
- **A full function set:** trig and inverse trig with hyperbolic forms
  and a visible DEG/RAD/GRAD toggle; logs and powers; factorial, nCr and
  nPr; gcd, lcm and mod; floor, ceil, round and abs; random numbers;
  statistics as functions (`mean`, `stdev`); constants; memory and
  `ans`; variables and one-line user functions (`f(x) = …`).
- **Bases:** `0x`, `0b` and `0o` input; `hex()`, `bin()` and `oct()` for
  one result only (SpeedCrunch); bitwise operators.
- **A command-line twin**, `tam-math -e EXPR` (`qalc`, `gcalccmd`).
- **Every function reachable by name** through `Ctrl+E` (the Tamlinux
  execute palette), not through dialogs.

## Graph mode: formulas in, pictures out

- **Layout:** the formula list on the left, the canvas on the right.
  Each row has its own colour, a show/hide toggle and the formula
  pretty-printed under the text (Desmos, TI Y=, KAlgebra).
- **The graph type comes from the syntax** (Desmos, KmPlot):
  - 1D (number line): `x^2 < 4` shades an interval; `x^3 = 2x` marks
    its solutions; a number or list marks points.
  - 2D: `y = f(x)`, plain `f(x)`, `x = g(y)`, `r = f(θ)`,
    `(x(t), y(t))`, implicit `F(x,y) = G(x,y)` (marching squares), and
    shaded inequalities in x and y (HP Prime).
  - 3D: `z = f(x,y)`, plain `f(x,y)`, and `(x(t), y(t), z(t))` curves.
- **2D interaction:** drag to pan, wheel to zoom around the pointer
  (KmPlot's anchor without its Ctrl requirement, as Desmos does it). A
  readout of the pointer and the curve under it. Marks for roots,
  extrema and intersections (Desmos, TI CALC, NumWorks). Equal scales by
  default (NumWorks). Fit, Square and Standard views (TI ZOOM).
- **3D interaction:** left-drag rotates in turntable style with z kept
  up (KAlgebra's simple rotation); right-drag, middle-drag or Shift plus
  left-drag pans (GeoGebra); the wheel zooms (Desmos, GeoGebra). Arrows
  rotate, Shift+Arrows pan, `Ctrl+=` and `Ctrl+-` zoom, and `Ctrl+0`
  resets.
- **Software 3D:** a shaded, depth-sorted mesh with a box and axes, drawn
  with tam-atom polygons. No OpenGL (avoids KAlgebra's GL stack), and no
  gnuplot (avoids Qalculate's external plotter).

## Rejected across the board

- Ctrl shortcuts that insert symbols (GNOME `Ctrl+E` ×10, `Ctrl+F`
  factorize). Tamlinux gives each Ctrl key one meaning.
- Navigation keys reused as calculator keys (KCalc Page Up = backspace).
- Single-letter function keys (galculator `s`, `o`, `t`). Letters belong
  to expressions.
- External plotters, network fetches and big math libraries. tam-math
  depends on libtam and tam-atom only.

## Later (consider)

Desmos-style sliders for free parameters, units and conversions
(qalculate), exact fractions and our own bignum engine (qalculate,
SpeedCrunch), a table of values (TI), RPN entry (galculator), a bit-field
view (SpeedCrunch, KCalc), tangent and integral tools (NumWorks, TI),
and interval-arithmetic implicit plotting (HP Prime).
