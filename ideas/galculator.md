# galculator

Source notes, from the clone listed in `ideas/sources` (commit ccf6f06,
2015-09-28; the project has had no commits since then).

## What it is

A GTK 2/3 scientific calculator in C under GPL-2.0. Its number type is
`__float128` through libquadmath where GCC supports it, and `double`
otherwise (`src/g_real.h`). It has algebraic and RPN entry, a formula
entry mode (`src/flex_parser.l`), a "paper mode", user functions, and
decimal, hex, octal and binary bases.

## Ideas worth taking

- **Paper mode.** An entry line, a list above it that shows each
  expression with its result, and a double-click that copies a row back
  into the entry. Verdict: adopt (P04). This is the core of tam-math's
  scientific mode: the history is the paper.
- **A wide float type with no bignum library.** `__float128` gives about
  34 digits. Verdict: consider. tam-math starts with `long double`
  (decided 2026-11-30). Swapping in `__float128` behind one typedef would
  need libquadmath, which breaks the dependency limit, so it waits for
  our own engine (P07).
- **Single-letter function keys when no entry is focused** (`s` sin, `o`
  cos, `t` tan, `q` square, `r` sqrt, `l` log, `n` ln). Verdict: reject.
  Letters must type letters into an expression line, and variable names
  need them.
- **User functions defined by name, variable and expression.** Verdict:
  adopt in typed form (P02): `f(x) = 1 - x`.
- **RPN entry.** Verdict: consider. A minority wants it badly. Leave room
  for an RPN entry style later, not in 0.1.
- **Shortcut list shipped as a plain file** (`doc/shortcuts`). Verdict:
  adopt in spirit. tam-math documents its keys in `keys/keybindings.md`
  and shows them with `Ctrl+G`.

## Things to avoid

- **`Delete` and `Escape` doing C and AC on separate keys** that people
  must learn. tam-math has one clear action (Escape) and one line kill
  (`Ctrl+K`).
- **An INV button that changes what other buttons do.** Shifted legends
  hide functions. tam-math gives every function its own visible button.
- **Being abandoned.** Ten years without commits. A small codebase in a
  plain language is good; keep tam-math small enough to stay maintained.

## Where to look

- `README`: formula entry and paper mode.
- `doc/shortcuts`: the full key list.
- `src/g_real.h`: the choice of float type.
