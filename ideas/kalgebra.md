# KAlgebra

Source notes, from the clone listed in `ideas/sources` (commit 8808ea5,
2026-11-30). The plotting itself lives in KDE's Analitza library, which
is not cloned.

## What it is

KDE's algebra console with 2D and 3D graphs, in C++ with Qt, under
GPL-2.0. It has a console, a 2D graph, a 3D graph and a dictionary tab.
The 3D view is `Analitza::PlotsView3DES`, which `src/kalgebra.cpp` (line
329) sets to "simple rotation".

## Ideas worth taking

- **Graphs share the console's language.** An expression typed in the
  console can be sent to the 2D or 3D graph from its context menu
  (`Add3DOption`). Verdict: adopt in this form (P05): an expression
  copied from scientific mode pastes straight into graph mode.
- **Separate tabs for 2D and 3D graphs.** Verdict: adopt as view tabs
  1D, 2D and 3D in graph mode (P05, P06). The default is picked from the
  formula, and a tab overrides it.
- **Simple rotation** (yaw and pitch only, with no roll) as an option.
  Verdict: adopt (P06). Turntable rotation keeps z pointing up, so
  people do not get lost. A free trackball rolls the axes over.
- **Built-in examples per dimension**
  (`PlotsFactory::examples(Analitza::Dim3D)`). Verdict: adopt (P05):
  sample formulas in the playpen and an empty-state hint.
- **MathML as the internal form.** Verdict: reject. A plain AST is enough.

## Things to avoid

- **3D through OpenGL.** It needs a GL stack and a GPU context. tam-math
  draws 3D in software, as projected polygons on the canvas, which works
  everywhere tam-atom does.

## Where to look

- `src/kalgebra.cpp`: tab setup and 2D/3D wiring.
- Analitza (not cloned): `analitzagui/plotsview3d_es.cpp` for rotation.
