# GNOME Calculator

Source notes, from the clone listed in `ideas/sources` (commit 28f47cc,
2026-11-30).

## What it is

GNOME's default calculator, written in Vala with GTK 4 and libadwaita,
under GPL-3.0. Arithmetic is MPFR (`lib/number.vala`,
`lib/mpfr-glue.vala`). It has Basic, Advanced, Financial, Programming and
Keyboard modes, plus a unit and currency converter. `gcalccmd` is its
command-line form.

## Ideas worth taking

- **The keypad types digits whatever the Num Lock state.**
  `src/math-display.vala` maps `KP_Insert`..`KP_Page_Up` to 0-9 and
  `KP_Delete` to the decimal point ("Treat keypad keys as numbers even
  when numlock is off"). Verdict: adopt (P03, P04). tam-math matches
  keypad keys by evdev code, so it gets the same result without a keysym
  table.
- **`KP_Decimal` inserts the locale's decimal point.** Verdict: adopt in
  the simple form (P03). The point is always `.` until tam-math has
  locales.
- **Escape clears; `Ctrl+Delete` clears too.** Verdict: adopt Escape as
  `cancel-mode`. It closes an overlay first, then clears the entry,
  matching the Tamlinux standard (P03).
- **Typed `*` and `/` show as `×` and `÷`.** Verdict: adopt for display
  (P03). The entry keeps what was typed, and the pretty display shows the
  symbols.
- **`=` solves unless the line is a definition** (`x = 3` assigns).
  Verdict: adopt (P02, P04).
- **Up and Down walk the history from the entry.** Verdict: adopt (P04).
- **Basic mode is a short keypad with nothing else.** Verdict: adopt,
  with even less (P03). Simple mode has no menu, no history panel and no
  extra modes.
- **Financial mode** (compound interest, depreciation). Verdict: reject
  for now. It is outside Fred's three modes.
- **Ctrl shortcuts that insert symbols** (`Ctrl+E` inserts ×10, `Ctrl+F`
  factorizes, `Ctrl+I` inserts ⁻¹). Verdict: reject. In Tamlinux `Ctrl+E`
  is Execute and `Ctrl+F` is Find, and each Ctrl key has one meaning.

## Things to avoid

- **Mode switching hidden in a menu.** The mode picker sits in the
  hamburger menu. tam-math shows the three modes as tabs that are always
  visible, and also switches with `Alt+1`, `Alt+2` and `Alt+3`.
- **Results that only appear on Enter, with no preview.** Verdict: prefer
  SpeedCrunch's live preview.

## Where to look

- `src/math-display.vala`: key handling, keypad mapping, Escape.
- `src/buttons-basic.vala` and `src/buttons-advanced.vala`: keypad
  layouts.
- `lib/equation-parser.vala`: precedence and implicit multiplication.
