# Dependencies

| Library | Used for | Version |
|---|---|---|
| libtam | arena allocation for parse trees, UTF-8 decoding | 0.31.1 or later (Ta needs `libtam-keymap.a`) |
| tam-atom | window, widgets, canvas drawing, text, keys, clipboard | 0.4.14 or later |
| libm | `long double` maths (`sinl`, `powl`, `tgammal`, ...) | the C library's |
| libc | everything else | C17 |

No others. tam-atom itself needs only libtam, libc and libm. Fred
decided (2026-11-30) that tam-math depends on libtam and tam-atom only;
libm is already a permanent dependency of tam-atom.

tam-atom 0.4.13 and 0.4.14 were made for tam-math: canvas wheel events,
right and middle buttons with drags, typed characters and pointer
shapes; `atom_entry_insert` and `atom_entry_selection_get`.

Nothing is planned to be removed. The PNG writer stores data
uncompressed so no zlib is needed.
