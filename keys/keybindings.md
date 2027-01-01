# tam-math keybindings

tam-math follows the
[Tamlinux keybinding standard](https://github.com/greenermoose/tam-idol/blob/dev/keys/keybindings.md):
each Ctrl key has its one meaning, Alt carries tam-math's own keys,
and Meta is never bound (it belongs to tam-pane). `src/ui/keys.c` (window)
and `src/binds.c` (terminal, `--binds`, user key files) hold the tables;
change them with this file. `Ctrl+G` opens the Guide in both interfaces,
and `Ctrl+E` runs any action or inserts any function by name.

Because a calculator accepts expressions with letters (`g(x)`, `grad`,
`gcd`, `q = 2`), bare `g` and `q` stay typeable in the line instead of
acting as single-letter shortcuts; `Ctrl+G` and `Ctrl+Q` work everywhere.

## Window and terminal

| Keys | Action | What it does |
|---|---|---|
| `Ctrl+Q` | `quit` | Quit tam-math |
| `Ctrl+G` | `guidance` | Show the keys and open the Guide |
| `Ctrl+E` | `execute` | Run any action or insert any function or constant by name |
| `Ctrl+F` | `find` | Find an earlier calculation |
| `Ctrl+C` | `copy` | Copy the selection; with none, the result |
| `Ctrl+X`, `Ctrl+V` | `cut`, `paste` | In the line (window) |
| `Ctrl+Z`, `Ctrl+Y` | `undo`, `redo` | In the line (window) |
| `Ctrl+A` | `select-all` | In the line (window) |
| `Ctrl+K` | `kill-line` | Clear the line |
| `Ctrl+L` | `clear-screen` | Clear the history (scientific) |
| `Ctrl+S` | `save` | History as text (scientific); graph as PNG (graph window) |
| `Ctrl+N` | `new` | Start a new formula (graph window) |
| `Ctrl+P` | `pause` | Pause tam-math in the terminal |
| `Enter`, keypad `Enter` | `evaluate` | Calculate; in graph mode, go to the next formula |
| `=` | `evaluate` | In simple mode; elsewhere it types `=` for definitions |
| `Escape` | `cancel-mode` | Close the guide or palette, clear/unfocus in terminal, or close the window |
| `Alt+1`, `Alt+2`, `Alt+3` | `mode-simple`, `mode-scientific`, `mode-graph` | Switch modes (`Alt+1`, `Alt+2` in terminal) |
| `Alt+A` | `angle-unit` | Radians, degrees, grads |
| `Up`, `Down` | `history-prev`, `history-next` | In the scientific line; move in tape or buttons when focused |
| `Tab`, `Shift+Tab` | `next-pane`, `previous-pane` | Cycle between the line, buttons, and tape |
| `Ctrl+=`, `Ctrl+-`, `Ctrl+0` | `zoom-in`, `zoom-out`, `view-reset` | The graph (window) |

Ctrl keys that do nothing in a mode are no-ops, as the standard asks.
User key files (`~/.config/tamlinux/keys/`) can override terminal bindings
and reload live when signaled.

## Keypad

| Key | Types |
|---|---|
| keypad `0`-`9`, `.` | digits and the point, whether Num Lock is on or off |
| keypad `+ - * /` | `+ - × ÷` |
| keypad `Enter` | `evaluate` |

The keypad is an optional alias: every action also works from the main
keys and the on-screen keys.

## Graph canvas (window, when it has focus)

| Keys / mouse | 2D and 1D | 3D |
|---|---|---|
| Drag | Pan | Turn |
| Right-drag, middle-drag, `Shift`+drag | Pan | Pan |
| Wheel | Zoom around the pointer | Zoom |
| Arrows | Pan | Turn |
| `Shift`+Arrows | Pan | Pan |

The colour dot of a formula toggles it with a click, `Space` or `Enter`.
`Tab` moves between the lines, the keys and the graph.
