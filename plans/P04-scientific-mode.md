# P04: Scientific mode (PH04)

- **Status:** implemented in 0.1.0 (2026-11-30); waits for Fred to try it
- **Goal:** a complete scientific calculator that stays easy: type an
  expression, see the answer as you type, keep a paper tape.

## Versions

- **0.1.0**
  - Paper tape (history list) kept in `$XDG_STATE_HOME/tam-math/history`;
    click a line or press Up and Down to recall it.
  - Live preview of the answer; errors in words, the line kept.
  - Seven labelled rows of function keys (trig, hyperbolic, powers,
    logs, number, values and memory, bits) and a number pad. Each key
    does one thing; tooltips say what.
  - Lines starting with an operator continue from `ans`.
  - The command palette (Ctrl+E), history search (Ctrl+F) and the keys
    guide (Ctrl+G).
  - Ctrl+S saves the tape as text in the home folder.

## Acceptance

- `tests/test_ui.c` test_scientific passes.
- Fred tries it on tam-pane.

## Dependencies

tam-atom 0.4.14.

## Risks

- The function keys take room on small windows. A narrower layout
  could hide the rarer rows.

## Open points

- Whether clicking a tape line should recall its expression (now) or
  insert its result.
