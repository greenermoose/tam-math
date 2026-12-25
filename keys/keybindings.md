# tam-math keybindings

tam-math follows the
[Tamlinux keybinding standard](https://github.com/greenermoose/tam-idol/blob/dev/keys/keybindings.md):
each Ctrl key has its one meaning, Alt carries tam-math's own keys,
and Meta is never bound (it belongs to tam-pane). The table in
`src/ui/keys.c` is the source; change both together. Ctrl+G shows them
in the window, and Ctrl+E runs any action by name.

## Window-wide

| Keys | Action | What it does |
|---|---|---|
| `Ctrl+Q` | `quit` | Quit tam-math |
| `Ctrl+G` | `guidance` | Show or hide the keys and mouse guide |
| `Ctrl+E` | `execute` | Run any action or insert any function by name |
| `Ctrl+F` | `find` | Find an earlier calculation |
| `Ctrl+C` | `copy` | Copy the selection; with none, the result |
| `Ctrl+X`, `Ctrl+V` | `cut`, `paste` | In the line |
| `Ctrl+Z`, `Ctrl+Y` | `undo`, `redo` | In the line |
| `Ctrl+A` | `select-all` | In the line |
| `Ctrl+K` | `kill-line` | Clear the line |
| `Ctrl+L` | `clear-screen` | Clear the history (scientific) |
| `Ctrl+S` | `save` | History as text (scientific); graph as PNG (graph) |
| `Ctrl+N` | `new` | Start a new formula (graph) |
| `Enter`, keypad `Enter` | `evaluate` | Calculate; in graph mode, go to the next formula |
| `=` | `evaluate` | In simple mode; elsewhere it types `=` for definitions |
| `Escape` | `cancel-mode` | Close the guide or palette, otherwise close the window |
| `Alt+1`, `Alt+2`, `Alt+3` | `mode-simple`, `mode-scientific`, `mode-graph` | Switch modes |
| `Alt+A` | `angle-unit` | Radians, degrees, grads |
| `Up`, `Down` | `history-prev`, `history-next` | In the scientific line |
| `Ctrl+=`, `Ctrl+-`, `Ctrl+0` | `zoom-in`, `zoom-out`, `view-reset` | The graph |

Ctrl keys that do nothing in a mode are no-ops, as the standard asks.
`Ctrl+P` and `Ctrl+\` are not used (a graphical program has no
foreground child).

## Keypad

| Key | Types |
|---|---|
| keypad `0`-`9`, `.` | digits and the point, whether Num Lock is on or off |
| keypad `+ - * /` | `+ - × ÷` |
| keypad `Enter` | `evaluate` |

The keypad is an optional alias: every action also works from the main
keys and the on-screen keys.

## Graph canvas (when it has focus)

| Keys / mouse | 2D and 1D | 3D |
|---|---|---|
| Drag | Pan | Turn |
| Right-drag, middle-drag, `Shift`+drag | Pan | Pan |
| Wheel | Zoom around the pointer | Zoom |
| Arrows | Pan | Turn |
| `Shift`+Arrows | Pan | Pan |

The colour dot of a formula toggles it with a click, `Space` or `Enter`.
`Tab` moves between the lines, the keys and the graph.
