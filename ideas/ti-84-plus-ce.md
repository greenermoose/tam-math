# TI-84 Plus CE

Starter notes, from the calculator's well-known design. It is
proprietary, with no source.

## What it is

The most common school graphing calculator. Its keys are Y=, WINDOW,
ZOOM, TRACE, GRAPH, TABLE and CALC. It has function, parametric, polar
and sequence modes.

## Ideas worth taking

- **The Y= list.** Y1 to Y0 can each be turned on or off, each with its
  own line style. Verdict: adopt as the formula list (P05), the same idea
  as Desmos.
- **ZOOM presets.** ZStandard (−10..10), ZTrig (multiples of π on the x
  axis), ZoomFit and ZSquare (equal scales). Verdict: adopt Standard,
  Fit and Square as named commands (P05); consider Trig.
- **TRACE.** Arrow keys move along a curve and show x and y. Verdict:
  adopt (P05). Left and Right trace when the canvas has keyboard focus,
  so the graph works without a mouse.
- **The TABLE of values.** Verdict: consider. It is a cheap view on the
  same evaluator.
- **CALC: zero, minimum, maximum, intersect, dy/dx and ∫f(x)dx.**
  Verdict: adopt zero, minimum, maximum and intersect as marks (P05);
  consider dy/dx and the integral.
- **Modes set in a MODE screen** (radian/degree, function/parametric).
  Verdict: reject. tam-math shows the angle unit on a visible toggle and
  picks the graph type from the formula.

## Things to avoid

- **A 96×64-era screen design** (CE: 320×240): few digits and heavy
  menus. A desktop window can show the whole history.
