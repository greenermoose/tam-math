# KCalc

Source notes, from the clone listed in `ideas/sources` (commit 03c170d,
2026-11-25).

## What it is

KDE's calculator, in C++ with Qt and KDE Frameworks, under
GPL-2.0-or-later. Its own `knumber/` library wraps GMP and MPFR. It has
Simple, Science, Statistic and Numeral System modes (`kcalc.kcfg`), a
history panel (`Ctrl+H`), constant buttons, and a bit-set view for
binary.

## Ideas worth taking

- **The mode names say what they are for.** "A very simple mode where
  only the basic calculator buttons are shown" (`kcalc.kcfg`). Verdict:
  adopt (P03). Simple, Scientific and Graph are tam-math's names.
- **Every button has a key, and holding Ctrl shows them.** Pressing Ctrl
  calls `switchShowAccels(true)` and draws each button's key on it.
  Verdict: adopt in our form (P03, P04). `Ctrl+G` (guidance) shows each
  button's key as an overlay. Holding a modifier as a gesture is easy to
  trigger by accident.
- **Several keys for the same button.** `*` and `x` multiply; Return,
  Enter and `=` all give the result; `,` or `.` is the point, depending
  on locale (`kcalc.cpp` around lines 296-400). Verdict: adopt (P03),
  except `x`, which tam-math needs as a variable.
- **Constant buttons that the user can set** (C1..C6, with a science
  constants menu from `scienceconstants.xml`). Verdict: consider. Memory
  and variables cover most of the need.
- **Bit-set view** for the numeral-system mode. Verdict: consider, with
  SpeedCrunch's bit field.
- **Statistics mode** (data entry, mean, standard deviation). Verdict:
  adopt as functions (`mean(…)`, `stdev(…)`), not as a mode (P04).

## Things to avoid

- **Navigation keys used as calculator keys.** Page Up is backspace, Home
  is clear and Page Down is all-clear (`kcalc.cpp` lines 301-312). These
  take keys that Tamlinux uses for navigation.
- **Shift+A..F as hex digits.** It works around Qt bug 283521 and is
  hard to explain. In tam-math, hex digits are typed in the expression
  line with a `0x` prefix.

## Where to look

- `kcalc.cpp`: `setupNumberKeys`, keypress handling around line 830.
- `kcalc.kcfg`: modes and their descriptions.
- `knumber/`: the number class, as a model for a later bignum.
