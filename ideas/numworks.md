# NumWorks (Epsilon firmware)

Source notes, from the clone listed in `ideas/sources` (commit ea4d93b,
2026-10-12), plus web sources on its license.

## What it is

The firmware of the NumWorks graphing calculator, in C++. The math
engine is "Poincare", and there are apps for Calculation, Grapher,
Equations, Statistics, Regression, Sequences, Python and more. Its
license has changed over time. From 2018 the code was CC BY-NC-SA 4.0.
Recent reports say the repository now carries "All rights reserved".
Either way it is not GPL-compatible, so tam-math takes ideas only, never
code.

## Ideas worth taking

- **A graph window that starts "normalized".** One unit is the same
  length on both axes ("1cm = 2 units",
  `apps/shared/interactive_curve_view_range.h`), with an automatic range
  that fits the interesting part of the curve. Verdict: adopt (P05):
  equal scales by default, and a "fit" action.
- **A Calculate menu on the graph.** Intersection, minimum, maximum,
  root, tangent and integral (`calculation_parameter_controller.h`).
  Verdict: adopt roots, extrema and intersections as marks (P05);
  tangent and integral are under consider.
- **The home screen is a set of apps, each doing one job.** Verdict:
  adopt in spirit: three modes, each one simple.
- **Exam mode.** Verdict: reject. It does not apply on a desktop.
- **Python app.** Verdict: reject. Out of scope.

## Things to avoid

- **A cursor you move with keys as the only way to explore.** It suits a
  handheld, but a desktop has a mouse. tam-math supports both.

## Where to look

- `epsilon/apps/graph/`: the grapher app.
- `epsilon/apps/shared/interactive_curve_view_range.h`: range and
  normalization.

## Sources

- [numworks/epsilon on GitHub](https://github.com/numworks/epsilon)
- [linuxfr.org: la liberté des calculatrices graphiques](https://linuxfr.org/news/la-liberte-des-calculatrices-graphiques)
