# Qalculate! (libqalculate, qalculate-gtk)

Source notes, from the clones listed in `ideas/sources`: libqalculate
ecf37d7 (2026-11-30) and qalculate-gtk 80e0181 (2026-11-16). Fred's
XF86Calculator key opens qalculate-gtk today, so this is the program
tam-math replaces.

## What it is

The most powerful free desktop calculator. libqalculate is C++ under
GPL-2.0, built on GMP and MPFR with libxml2, libcurl and ICU, plus an
optional gnuplot. It is used through qalculate-gtk, qalculate-qt or the
`qalc` command line. It offers symbolic algebra, equation solving, units
and currencies with online exchange rates, uncertainty and interval
arithmetic, matrices, data sets and plotting.

## Ideas worth taking

- **A scriptable command-line twin (`qalc "expr"`).** The same engine
  answers from a shell. Verdict: adopt as `tam-math -e EXPR` (P02). It
  makes the engine testable without a window.
- **Keypad operators that wrap the selection.** Pressing `/` or `+` with
  text selected wraps the selection in parentheses first
  (`wrap_expression_selection` in `src/expressionedit.cc`). Verdict:
  consider. It is handy, but surprising if you don't know about it.
- **Keypad keys handled as their meaning.** `KP_Divide`, `KP_Add` and
  `KP_Enter` share cases with `/`, `+` and Return (`src/expressionedit.cc`
  around line 1025). Verdict: adopt (P03, P04).
- **Units and conversion (`5 ft to m`).** Verdict: consider for a later
  phase (P08). It is the feature people miss most when leaving qalculate,
  but it doubles the engine's size.
- **Exact results and fractions** (`1/3` stays `1/3`, `√8 = 2√2`).
  Verdict: consider with the bignum phase (P07). A `long double` engine
  can still show a best fraction for short decimals.
- **History with the result shown in several forms.** Verdict: consider.
  Show a fraction or hex form beside the decimal when it is short.
- **Its own key-shortcut editor.** Verdict: reject. Tamlinux binds keys
  once in the standard, and rebinding goes through the shared binding
  file.

## Things to avoid

- **Plotting by piping to gnuplot** (`Calculator-plot.cc` runs
  `popen("gnuplot -")`). It adds an external program and a separate
  window, and you cannot interact with the plot. tam-math draws its own
  graphs in the same window.
- **Online currency updates and big dependencies.** Network fetches and
  GMP, MPFR, libxml2 and ICU go against the libtam plus tam-atom limit.
- **The number of dialogs.** More than 30 `*dialog.cc` files for
  functions, units, variables, data sets, matrices, bases, precision and
  more. It is powerful but hard to learn. Scientific mode must stay easy.

## Where to look

- `qalculate-gtk/src/expressionedit.cc`: key handling and keypad cases.
- `qalculate-gtk/src/keypad.cc`: button layout.
- `libqalculate/libqalculate/Calculator-parse.cc`: the parser.
- `libqalculate/libqalculate/BuiltinFunctions-*.cc`: function families.
