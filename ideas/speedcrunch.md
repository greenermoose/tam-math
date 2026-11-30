# SpeedCrunch

Source notes, from the clone listed in `ideas/sources` (commit ba70116,
2026-11-26) and its manual in `doc/src/`.

## What it is

A keyboard-first, high-precision scientific calculator in C++ with Qt 6.
GPL (COPYING is version 2; some source headers say version 3 or later).
It has its own decimal arithmetic (`src/math/hmath.cpp`, about 78
significant digits, 256-bit integers) and quantities with units
(`src/math/quantity.cpp`). The display is a scrolling session that mixes
expressions and results, with an optional on-screen keypad and dockable
panels: Formula Book, Constants, Variables, Functions, Units, Bit Field
and History.

## Ideas worth taking

- **The expression line is the calculator.** You type the whole
  expression and press Enter. The result goes into a scrolling history
  that you can click to recall it. Verdict: adopt (P04, scientific mode).
  It is the fastest way to work, and the history doubles as a paper tape.
- **Live result preview.** The result of the expression you are typing is
  shown before you press Enter. Selecting part of an expression previews
  just that part. Verdict: adopt the preview of the whole expression
  (P04); consider the preview of a selection later. It catches typos
  before they become history.
- **Autocompletion and signature tips.** Typing `sq` offers `sqrt`, and an
  open parenthesis shows `root(n; x)`. Verdict: consider. A small
  function-list popup is cheap, but a completion engine is not needed for
  0.1.
- **Keypad presets.** Basic, Scientific (wide) and Scientific (narrow)
  buttons sit under the display. The keypad is optional, and related keys
  sit side by side (√ beside x², ln beside log10, each trig function
  beside its inverse). Verdict: adopt the pairing rule (P04). Reject the
  custom-keypad editor, which is too much machinery for simple mode.
- **Result-format functions.** `hex(x)`, `bin(x)`, `sci(x)` and `eng(x)`
  change only how this one result is shown, not the value. Verdict: adopt
  (P02). It keeps base and notation out of hidden global state.
- **Base prefixes.** `0x`, `0b`, `0o` and `#FF` on input. Verdict: adopt
  (P02).
- **`?` starts a comment** (`1+2 ? tip`). Verdict: consider. It is useful
  in a saved history.
- **Constants with categories, and search.** Verdict: adopt a small table
  of the common physical constants (P04). Reject the full CODATA browser
  for now.
- **The bit field panel.** 64 bits you can click, which shift with the
  scroll wheel. Verdict: consider for the programmer view later.

## Things to avoid

- **Too many dock panels.** Seven panels, floating windows and session
  tabs are powerful but crowd a small window. tam-math keeps one history
  list and one function palette (`Ctrl+E`).
- **`;` as the argument separator.** It avoids the decimal comma clash,
  but most people type `,`. tam-math accepts both.
- **Silent conversion from integer to float** past 256 bits loses
  precision with no warning. tam-math marks results that lost precision.

## Where to look

- `doc/src/userguide/syntax.rst`: number notation, bases, sexagesimal
  input.
- `doc/src/userguide/interface.rst`: panels, keypad presets, live
  preview, shortcuts.
- `doc/src/reference/basic.rst`: the full function list.
- `src/core/evaluator.cpp`: the parser and evaluator.
