# P09: Terminal mode (PH09)

- **Status:** implemented in 0.2.0 (`dev`); waits for Fred to try it
- **Goal:** `tam-math` runs Simple and Scientific modes in `tam-balm`,
  `tam-last`, and the kernel console on `libtam-tui`, from the same
  `tam-math` command as the graphical window (`tam_ui_choose`, `--tui`,
  `--gui`), sharing one calculation and history core.

## Versions

- **0.2.0**
  - Extract toolkit-free calculation, formatting, editing helpers, and
    history persistence into `src/calc.{h,c}` and `src/ui/history.c`.
  - Add `src/binds.{h,c}` on `libtam-tui` with `text_input = true`,
    `~/.config/tamlinux/keys/` overrides, live reload watch, and
    `--binds`.
  - Add `src/tui.{h,c}` on `libtam-tui` with Simple and Scientific tabs,
    clickable toolbar/keypad/function buttons, scrollable paper tape,
    keyboard-only focus navigation (`Tab` / `Shift+Tab`), `Ctrl+F` history
    search, `Ctrl+E` command/function palette, `Ctrl+G` Guide, `Ctrl+S`
    history save, `Ctrl+C` OSC 52 copy, and `Ctrl+P` pause.
  - Use `tam_ui_choose` in `src/main.c`; redirected I/O evaluates `stdin`
    lines or exits without opening a window; `--graph` in terminal mode
    falls back to Scientific mode with `"Graph mode requires a window"` on
    the status line.

## Acceptance

- `make test` (`test-engine`, `test-ui`, `test-tui`, `test-pty`, `cli.sh`)
  and `make sanitize` pass.
- `test-tui` proves cross-interface calculation/history parity between
  GUI and TUI and clicks every visible Simple and Scientific control.
- `test-pty` passes in `xterm-256color` (with live key reload), `TERM=linux`,
  and `NO_COLOR=1 LC_ALL=C`.
- `tam-idol/tools/check-keys.lua`, `--binds`, and `idol-check` pass.
- Fred tries it in `tam-balm` and `tam-last`.
