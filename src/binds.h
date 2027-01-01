/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Shared action table for tam-math terminal mode, user key files,
 * live key reload, and --binds output. */
#ifndef TM_BINDS_H
#define TM_BINDS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include <tam_tui.h>

#define TM_TUI_VIEW "default"

/* Build the action table for tam-math. When user is true, merges
 * ~/.config/tamlinux/ action files. Returns NULL only if out of memory or
 * built-in keys fail. */
tam_tui_actions_t *tm_binds_new(bool user, char *err, size_t cap);

/* Print effective keybindings in tam-idol --binds format. */
int tm_binds_print(FILE *out);

#endif
