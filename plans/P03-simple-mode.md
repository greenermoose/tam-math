# P03: Simple mode (PH03)

- **Status:** implemented in 0.1.0 (2026-11-30); waits for Fred to try it
- **Goal:** the simplest useful calculator: one line, one answer and
  twenty keys, with normal operator precedence.

## Versions

- **0.1.0**
  - A large line and a large answer; the answer previews as you type.
  - Keys C, ⌫, %, ÷, 7-9, ×, 4-6, −, 1-3, +, ±, 0, ., =.
  - After =, an operator continues from the answer; a digit starts
    afresh.
  - Keypad digits and operators type with Num Lock on or off (matched
    by key code, as GNOME Calculator does by keysym).

## Acceptance

- `tests/test_ui.c` test_simple passes: 2 + 3 × 4 is 14 on the keypad
  with Num Lock keysyms off and on; continuation after =.
- Fred tries it on tam-pane.

## Dependencies

tam-atom 0.4.14 (`atom_entry_insert`).

## Risks

None known.

## Open points

None.
