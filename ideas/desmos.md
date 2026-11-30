# Desmos (2D and 3D graphing calculators)

Starter notes, from Desmos's help pages and its known design. Desmos is
proprietary and closed, so there is no source to read.

## What it is

A web graphing calculator. A list of expressions sits on the left and
the graph on the right; each expression row has a colour circle that
shows or hides it. The 3D calculator (launched 2023) uses the same list
with a rotating box.

## Ideas worth taking

- **One expression list, one graph, no dialogs.** Each row is typed
  math, its colour and a visibility toggle. Verdict: adopt (P05). This
  is the layout of tam-math's graph mode.
- **Math shown as it is written.** Typed `x^2` shows as x², and `/`
  builds a stacked fraction. Verdict: adopt as a pretty display under
  each row (P05). The text you type stays plain, so copy and paste
  always work.
- **The graph type comes from the syntax.** `y = …`, `x = …`, `r = …`,
  `(x(t), y(t))`, inequalities (shaded) and implicit equations need no
  mode setting. Verdict: adopt (P05).
- **Points of interest.** Roots, extrema and intersections appear as
  grey dots you can click to read. Verdict: adopt (P05).
- **Pan with a drag, zoom with the wheel around the pointer**, with
  "zoom fit" and "default view" buttons. Verdict: adopt (P05).
- **3D: drag rotates; the wheel zooms when the pointer is outside the
  cube; Alt+Plus and Alt+Minus zoom from the keyboard.** Verdict: adopt
  drag to rotate and wheel to zoom. Pan is added on the right or middle
  button and on Shift plus drag, as GeoGebra does (P06). tam-math zooms
  with `Ctrl+=` and `Ctrl+-`, matching the Tamlinux zoom keys.
- **Sliders made automatically** for an undefined letter
  (`y = a x^2` offers a slider for `a`). Verdict: consider. It is the
  most loved Desmos feature, and the next step after 0.1.
- **The 3D settings menu can turn off zoom and rotation.** Verdict:
  reject. Reset view (`Ctrl+0`) is enough.

## Things to avoid

- **Needing the web and an account to save.** tam-math saves locally.

## Sources

- [Desmos 3D User Guide](https://help.desmos.com/hc/en-us/articles/25042283517069-Desmos-3D-User-Guide)
- [Getting Started: Desmos 3D](https://help.desmos.com/hc/en-us/articles/19796006153997-Getting-Started-Desmos-3D)
- [3D Calculator Keyboard Shortcuts](https://desmos.com/3dshortcuts)
- [3D Graph Settings](https://help.desmos.com/hc/en-us/articles/20301369699981-3D-Graph-Settings)
