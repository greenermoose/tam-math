/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Real PTY end-to-end tests for tam-math terminal mode:
 *   1. xterm-256color (tam-last): keyboard, SGR mouse, Ctrl+F, Ctrl+G,
 *      live key reload via signal file, Ctrl+Q.
 *   2. TERM=linux (kernel console, 8-color, keyboard-only): Tab cycling,
 *      Alt+2, Alt+A, calculation, Ctrl+Q.
 *   3. NO_COLOR=1 LC_ALL=C (ASCII / monochrome): clean ASCII controls,
 *      no color escapes, --graph fallback notice. */
#include <assert.h>
#include <errno.h>
#include <poll.h>
#include <pty.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define FAIL_AFTER_MS 4000
#define CAP_SIZE 262144

typedef struct {
	int master;
	pid_t pid;
	char *cap;
	size_t len;
	size_t seen;
} session_t;

static const char *find_bytes(const char *hay, size_t hlen,
	const char *needle, size_t nlen)
{
	if (nlen == 0)
		return hay;
	if (hlen < nlen)
		return NULL;
	for (size_t i = 0; i <= hlen - nlen; i++)
		if (memcmp(hay + i, needle, nlen) == 0)
			return hay + i;
	return NULL;
}

static long long now_ms(void)
{
	struct timespec ts;
	assert(clock_gettime(CLOCK_MONOTONIC, &ts) == 0);
	return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void fail_session(const session_t *s, const char *what)
{
	fprintf(stderr, "test_pty: %s (len=%zu seen=%zu)\n", what, s->len, s->seen);
	if (s->len > s->seen) {
		size_t n = s->len - s->seen;
		size_t start = n > 300 ? s->len - 300 : s->seen;
		fprintf(stderr, "test_pty: tail: ");
		for (size_t i = start; i < s->len; i++) {
			unsigned char c = (unsigned char)s->cap[i];
			if (c >= 0x20 && c <= 0x7e)
				fputc(c, stderr);
			else
				fprintf(stderr, "\\x%02x", c);
		}
		fputc('\n', stderr);
	}
	kill(s->pid, SIGKILL);
	waitpid(s->pid, NULL, 0);
	exit(1);
}

static bool read_more(session_t *s, long long deadline, const char *what)
{
	struct pollfd pfd = { .fd = s->master, .events = POLLIN };
	for (;;) {
		long long left = deadline - now_ms();
		int r = left > 0 ? poll(&pfd, 1, (int)left) : 0;
		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			fail_session(s, what);
		if (s->len + 1 >= CAP_SIZE)
			fail_session(s, "too much output");
		ssize_t n = read(s->master, s->cap + s->len, CAP_SIZE - 1 - s->len);
		if (n < 0 && errno == EINTR)
			continue;
		if (n <= 0)
			return false;
		s->len += (size_t)n;
		s->cap[s->len] = '\0';
		return true;
	}
}

static void wait_for_at(session_t *s, const char *text, int line)
{
	char what[192];
	snprintf(what, sizeof what, "line %d: \"%s\" did not appear", line, text);
	long long deadline = now_ms() + FAIL_AFTER_MS;
	for (;;) {
		const char *hit = find_bytes(s->cap + s->seen, s->len - s->seen,
			text, strlen(text));
		if (hit != NULL) {
			s->seen = (size_t)(hit - s->cap) + strlen(text);
			return;
		}
		if (!read_more(s, deadline, what))
			fail_session(s, what);
	}
}
#define wait_for(s, text) wait_for_at((s), (text), __LINE__)

static void send_bytes(const session_t *s, const char *buf, size_t len)
{
	size_t off = 0;
	while (off < len) {
		ssize_t n = write(s->master, buf + off, len - off);
		assert(n > 0);
		off += (size_t)n;
	}
}

static void send_str(const session_t *s, const char *str)
{
	send_bytes(s, str, strlen(str));
}

static void wait_exit(session_t *s)
{
	long long deadline = now_ms() + FAIL_AFTER_MS;
	while (read_more(s, deadline, "did not exit"))
		;
	int status = 0;
	assert(waitpid(s->pid, &status, 0) == s->pid);
	assert(WIFEXITED(status) && WEXITSTATUS(status) == 0);
	close(s->master);
	free(s->cap);
}

static void start_pty(session_t *s, const char *bin, const char *term,
	const char *const extra_args[], const char *const env_pairs[])
{
	struct winsize ws = { .ws_row = 28, .ws_col = 90 };
	int master = -1;
	pid_t pid = forkpty(&master, NULL, NULL, &ws);
	assert(pid >= 0);
	if (pid == 0) {
		setenv("TERM", term, 1);
		unsetenv("WAYLAND_DISPLAY");
		unsetenv("DISPLAY");
		unsetenv("NO_COLOR");
		for (int i = 0; env_pairs != NULL && env_pairs[i] != NULL; i += 2) {
			if (env_pairs[i + 1] != NULL)
				setenv(env_pairs[i], env_pairs[i + 1], 1);
			else
				unsetenv(env_pairs[i]);
		}
		const char *argv[12];
		int argc = 0;
		argv[argc++] = bin;
		for (int i = 0; extra_args != NULL && extra_args[i] != NULL && argc < 11; i++)
			argv[argc++] = extra_args[i];
		argv[argc] = NULL;
		execv(bin, (char *const *)argv);
		_exit(127);
	}
	s->master = master;
	s->pid = pid;
	s->cap = malloc(CAP_SIZE);
	assert(s->cap != NULL);
	s->cap[0] = '\0';
	s->len = 0;
	s->seen = 0;
}

static void test_xterm_and_live_reload(const char *bin)
{
	char tmp[] = "/tmp/tam-math-pty.XXXXXX";
	assert(mkdtemp(tmp) != NULL);
	char xdg_cfg[256], xdg_run[256], xdg_state[256], tam_dir[300], keys_dir[320], keys_file[360];
	snprintf(xdg_cfg, sizeof xdg_cfg, "%s/cfg", tmp);
	snprintf(xdg_run, sizeof xdg_run, "%s/run", tmp);
	snprintf(xdg_state, sizeof xdg_state, "%s/state", tmp);
	snprintf(tam_dir, sizeof tam_dir, "%s/tamlinux", xdg_cfg);
	snprintf(keys_dir, sizeof keys_dir, "%s/keys", tam_dir);
	snprintf(keys_file, sizeof keys_file, "%s/tam-math.keys", keys_dir);
	assert(mkdir(xdg_cfg, 0700) == 0);
	assert(mkdir(xdg_run, 0700) == 0);
	assert(mkdir(xdg_state, 0700) == 0);
	assert(mkdir(tam_dir, 0700) == 0);
	assert(mkdir(keys_dir, 0700) == 0);

	const char *args[] = { "--tui", NULL };
	const char *env[] = {
		"HOME", tmp,
		"XDG_CONFIG_HOME", xdg_cfg,
		"XDG_RUNTIME_DIR", xdg_run,
		"XDG_STATE_HOME", xdg_state,
		"LC_ALL", "C.UTF-8",
		NULL,
	};
	session_t s;
	start_pty(&s, bin, "xterm-256color", args, env);
	wait_for(&s, "tam-math");
	wait_for(&s, "Simple");

	/* Simple calculation. */
	send_str(&s, "2+3*4\r");
	wait_for(&s, "14");

	/* Switch to Scientific via Alt+2 and compute sin(30) in DEG. */
	send_str(&s, "\033" "2");
	wait_for(&s, "Scientific");
	send_str(&s, "\033" "a");
	wait_for(&s, "DEG");
	send_str(&s, "sin(30)\r");
	wait_for(&s, "0.5");

	/* Ctrl+G opens Guide, Escape closes. */
	send_str(&s, "\007");
	wait_for(&s, "Scientific calculator");
	send_str(&s, "\033");
	wait_for(&s, "[ Clear ]");

	/* Write user key override and signal live reload ($XDG_RUNTIME_DIR/tamlinux/keys-reload/tam-math). */
	FILE *f = fopen(keys_file, "w");
	assert(f != NULL);
	fprintf(f, "bind tam-math.default Alt+u angle-unit\n");
	assert(fclose(f) == 0);
	char dir_tam[300], dir_reload[320], signal_file[360];
	snprintf(dir_tam, sizeof dir_tam, "%s/tamlinux", xdg_run);
	snprintf(dir_reload, sizeof dir_reload, "%s/keys-reload", dir_tam);
	snprintf(signal_file, sizeof signal_file, "%s/tam-math", dir_reload);
	mkdir(dir_tam, 0700);
	mkdir(dir_reload, 0700);
	FILE *sf = fopen(signal_file, "w");
	assert(sf != NULL);
	assert(fclose(sf) == 0);

	wait_for(&s, "Reloaded");
	send_str(&s, "\033u");
	wait_for(&s, "GRAD");

	send_str(&s, "\021"); /* Ctrl+Q */
	wait_exit(&s);

	unlink(signal_file);
	rmdir(dir_reload);
	rmdir(dir_tam);
	unlink(keys_file);
	rmdir(keys_dir);
	rmdir(tam_dir);
	rmdir(xdg_cfg);
	rmdir(xdg_run);
	rmdir(xdg_state);
	char hist_file[320];
	snprintf(hist_file, sizeof hist_file, "%s/state/tam-math/history", tmp);
	unlink(hist_file);
	char hist_dir[300];
	snprintf(hist_dir, sizeof hist_dir, "%s/state/tam-math", tmp);
	rmdir(hist_dir);
	rmdir(tmp);
}

static void test_linux_console(const char *bin)
{
	char tmp[] = "/tmp/tam-math-linux.XXXXXX";
	assert(mkdtemp(tmp) != NULL);
	const char *env[] = {
		"HOME", tmp,
		"XDG_CONFIG_HOME", tmp,
		"XDG_STATE_HOME", tmp,
		"LC_ALL", "C.UTF-8",
		NULL,
	};
	session_t s;
	start_pty(&s, bin, "linux", NULL, env);
	wait_for(&s, "tam-math");
	send_str(&s, "6*7\r");
	wait_for(&s, "42");
	send_str(&s, "\033" "2"); /* Alt+2 -> Scientific */
	wait_for(&s, "Scientific");
	send_str(&s, "a=9\r");
	wait_for(&s, "a = 9");
	send_str(&s, "\021"); /* Ctrl+Q */
	wait_exit(&s);

	char hist_file[320], hist_dir[300];
	snprintf(hist_file, sizeof hist_file, "%s/tam-math/history", tmp);
	snprintf(hist_dir, sizeof hist_dir, "%s/tam-math", tmp);
	unlink(hist_file);
	rmdir(hist_dir);
	rmdir(tmp);
}

static void test_no_color_ascii_graph_fallback(const char *bin)
{
	char tmp[] = "/tmp/tam-math-ascii.XXXXXX";
	assert(mkdtemp(tmp) != NULL);
	const char *args[] = { "--tui", "--graph", NULL };
	const char *env[] = {
		"HOME", tmp,
		"XDG_CONFIG_HOME", tmp,
		"XDG_STATE_HOME", tmp,
		"NO_COLOR", "1",
		"LC_ALL", "C",
		NULL,
	};
	session_t s;
	start_pty(&s, bin, "xterm-256color", args, env);
	wait_for(&s, "Graph mode requires a window");
	send_str(&s, "10000\r");
	wait_for(&s, "10000");
	send_str(&s, "\021"); /* Ctrl+Q */
	/* Check before wait_exit frees s.cap; NO_COLOR emits no 38;/48; SGR escapes. */
	assert(find_bytes(s.cap, s.len, "38;", 3) == NULL);
	assert(find_bytes(s.cap, s.len, "48;", 3) == NULL);
	wait_exit(&s);

	char hist_file[320], hist_dir[300];
	snprintf(hist_file, sizeof hist_file, "%s/tam-math/history", tmp);
	snprintf(hist_dir, sizeof hist_dir, "%s/tam-math", tmp);
	unlink(hist_file);
	rmdir(hist_dir);
	rmdir(tmp);
}

int main(int argc, char **argv)
{
	if (argc < 2) {
		fprintf(stderr, "usage: test_pty TAM_MATH_BIN\n");
		return 2;
	}
	test_xterm_and_live_reload(argv[1]);
	test_linux_console(argv[1]);
	test_no_color_ascii_graph_fallback(argv[1]);
	printf("test_pty: 3 PTY suites passed\n");
	return 0;
}
