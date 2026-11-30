# Rendering

All drawing is software, on a tam-atom canvas (`atom_canvas_add`), in
device pixels. Nothing redraws unless an edit, a drag, a wheel step or
a hover over a curve changes what is shown; there are no timers.

## Choosing the view

`formula_set` classifies each row from its text (`ui/formula.c`). The
view is the highest dimension among the visible rows (1D, 2D or 3D;
2D when there is nothing), unless a view button chooses one.

## 1D (`plot1d.c`)

An axis with ticks, then one lane per 1D row: points; solutions of
`L = R` (sign changes refined by bisection, touching roots by
minimising |L − R|); intervals where an inequality holds, with their
ends found by bisection and labelled.

## 2D (`plot2d.c`, `view2d.c`)

- One scale for both axes, so circles stay round. The grid steps are
  1, 2 or 5 × 10^n, about 90 logical pixels apart, with minor lines
  when they fit.
- Regions are shaded in 4-pixel cells; inequalities in x alone as
  columns.
- `y = f(x)` is sampled once per pixel column. A jump of more than half
  the height is a break when the midpoint value does not lie between
  the ends (a pole), so asymptotes are not joined.
- Roots and extrema are found between samples (bisection, golden
  section), and crossings of pairs of curves by bisection on their
  difference. They are marked; hovering shows their coordinates.
- `x = g(y)` is sampled per row; polar and parametric curves over one
  turn of the angle unit (θ and t run 0 to 2π, 360 or 400).
- Implicit curves use marching squares on 6-pixel cells; an edge whose
  interpolated point is not near zero is a pole and is skipped.

## 3D (`plot3d.c`)

- A turntable camera: yaw about z, then pitch (limited to ±89°), so z
  stays up. A mild perspective (eye at 7 box radii) helps depth.
- Surfaces are a 48 × 48 mesh over the box. Meshes are cached by
  formula and domain, so turning only re-projects; `plot3d_forget`
  drops the cache when any formula changes.
- z is scaled to the box from the surfaces' 2nd to 98th percentiles,
  so a pole does not flatten everything; the real ranges are written
  under the graph.
- Quads are sorted back to front (painter's algorithm), filled with a
  height ramp (one surface) or the row's colour (several), shaded by a
  fixed light, and edged with a darker line.
- Mouse: left-drag turns, right/middle/Shift-drag pans, the wheel zooms
  (1.15 per notch). These come from tam-atom 0.4.13's canvas input.

## Formulas as written (`mathdisplay.c`)

A two-pass layout over the tree: measure boxes (width, ascent,
descent), then draw at a baseline. Powers are raised at three quarters
size; division is a stacked fraction; `sqrt` and `cbrt` draw a bar;
brackets appear only where precedence needs them.
