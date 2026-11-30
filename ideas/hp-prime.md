# HP Prime

Starter notes, from HP's guides and community reports. It is
proprietary, with no source.

## What it is

HP's touchscreen graphing calculator, with a CAS (Giac) and apps for
Function, Advanced Graphing, Geometry, Statistics and more. A Graph3D
app from third parties adds surfaces.

## Ideas worth taking

- **Advanced Graphing plots any relation in x and y**, including
  inequalities and implicit equations such as `TAN(X) = SEC(Y)`. It
  uses interval arithmetic to find where the relation is true, instead
  of sampling points. Verdict: consider. tam-math 0.1 uses marching
  squares, with sign-change checks, for implicit curves (P05). Interval
  subdivision is the robust next step if thin features go missing.
- **Inequalities in two variables are shaded regions**
  (`|X|+|Y|<3` gives a diamond). Verdict: adopt (P05): shade by sampling
  cells, after the 1D inequalities.
- **Surface, contour and 2D-contour views of f(x,y)** (Graph3D).
  Verdict: consider contour lines on the 3D surface later.
- **Touch gestures.** Verdict: reject. tam-math targets mouse and
  keyboard.

## Sources

- [HP Prime Quick Start Guide (2015)](https://hp.com/united-states/calculator/HP_Prime_Quick_Start_Guide_EN_2015.pdf)
- [HP Community: Advanced Graphing evaluation](https://h30434.www3.hp.com/t5/Notebooks-Archive-Read-Only/HP-Prime-Advanced-Graphing-with-complex-equations-doesn-t/m-p/4419458)
- [HP Museum forum: implicit plots](https://www.hpmuseum.org/forum/printthread.php?tid=16856)
- [Graph3D manual (community)](https://www.scribd.com/document/382336144/graph3d-pdf)
