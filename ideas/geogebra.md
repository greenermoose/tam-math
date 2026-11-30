# GeoGebra (Graphing and 3D Calculator)

Starter notes, from the GeoGebra manual and teaching guides. GeoGebra's
source is public under its own non-commercial license, which is not
GPL-compatible, and it was not cloned.

## What it is

A Java and web suite for geometry, algebra, graphing, CAS and 3D. Each
app has an algebra view (a list of objects) and one or more graphics
views.

## Ideas worth taking

- **3D mouse model.** Right-drag (or dragging with the rotate tool, or
  dragging empty space) rotates. The wheel zooms. Shift plus drag pans.
  Verdict: adopt (P06). Left-drag rotates (the common case); right-drag,
  middle-drag or Shift plus left-drag pans; the wheel zooms.
- **A "standard view" button that resets rotation.** Verdict: adopt as
  `view-reset` (`Ctrl+0`) (P06).
- **Axes, a box and a floor grid in 3D**, which help people see depth.
  Verdict: adopt the axes and bounding box (P06); a floor grid is under
  consider.
- **Algebra view and graph linked both ways** (drag a point and its
  formula changes). Verdict: reject for now. It is a geometry feature.
- **Toolbars of construction tools.** Verdict: reject. Out of scope.

## Things to avoid

- **The toolbar-driven interaction model.** Too many modes for a
  calculator.

## Sources

- [GeoGebra manual: 3D Graphics View](https://geogebra.github.io/docs/manual/en/3D_Graphics_View)
- [GeoGebra wiki: 3D](https://wiki.geogebra.org/en/3D)
- [Oregon State: GeoGebra notes](https://books.physics.oregonstate.edu/MNEG/geogebra.html)
