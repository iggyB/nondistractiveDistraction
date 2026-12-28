/* Runs the real program in a terminal of its own and checks how it behaves there:
 * keys, focus, resizing, and that the terminal is left as it was found.
 * Usage: terminal PROGRAM */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pty.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

static const char *program, *label;
static int    master, slave, failed;
static pid_t  child;
static struct termios before;
static char   tail[256];            /* end of the output */
static size_t frames, bytes;        /* since the last count() */
static bool   explained;            /* the panel of the ? key was drawn, likewise */

static double seconds(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static void expect(bool ok, const char *what)
{
    printf("%-4s %s: %s\n", ok ? "ok" : "FAIL", label, what);
    failed += !ok;
}

/* Read what the program sends for a while. */
static void watch(double time)
{
    static char buf[1 << 16];
    double end = seconds() + time, left;

    frames = bytes = 0;
    explained = false;
    while ((left = end - seconds()) > 0) {
        struct pollfd pfd = { .fd = master, .events = POLLIN };
        if (poll(&pfd, 1, (int)(left * 1000) + 1) <= 0)
            continue;
        ssize_t n = read(master, buf, sizeof buf);
        if (n <= 0)
            break;
        bytes += (size_t)n;
        explained = explained || memmem(buf, (size_t)n, "close", 5);
        for (ssize_t i = 0; i + 7 < n; i++)
            frames += memcmp(buf + i, "\x1b[?2026h", 8) == 0;      /* a Unicode frame */
        size_t keep = (size_t)n < sizeof tail - 1 ? (size_t)n : sizeof tail - 1;
        memmove(tail, tail + keep, sizeof tail - 1 - keep);
        memcpy(tail + sizeof tail - 1 - keep, buf + n - keep, keep);
    }
}

static void start(const char *name, const char *mode, const char *option, const char *value)
{
    struct winsize ws = { .ws_col = 100, .ws_row = 30 };

    label = name;
    memset(tail, ' ', sizeof tail - 1);
    if (openpty(&master, &slave, NULL, NULL, &ws) != 0) {
        perror("openpty");
        exit(1);
    }
    tcgetattr(master, &before);
    fflush(stdout);
    child = fork();
    if (child == 0) {
        /* No session of its own: its end would hang up the terminal, and with that
         * reset the settings that are checked here. */
        dup2(slave, 0), dup2(slave, 1);
        close(master), close(slave);
        execl(program, program, "--demo", mode, option, value, (char *)NULL);
        _exit(127);
    }
    watch(1.5);
}

static bool running(void)
{
    return waitpid(child, NULL, WNOHANG) == 0;
}

static void send_keys(const char *keys)
{
    if (write(master, keys, strlen(keys)) < 0)
        perror("write");
}

static bool same_settings(const struct termios *a, const struct termios *b)
{
    return a->c_iflag == b->c_iflag && a->c_oflag == b->c_oflag && a->c_cflag == b->c_cflag &&
           a->c_lflag == b->c_lflag && memcmp(a->c_cc, b->c_cc, sizeof a->c_cc) == 0;
}

/* The program should end within two seconds, and tidy up. */
static void finish(void)
{
    int    status = -1;
    double end = seconds() + 2;
    struct termios after;

    while (waitpid(child, &status, WNOHANG) == 0 && seconds() < end)
        watch(0.05);
    watch(0.1);
    if (status == -1) {
        kill(child, SIGKILL);
        waitpid(child, NULL, 0);
    }
    expect(WIFEXITED(status) && WEXITSTATUS(status) == 0, "ends without errors");
    tcgetattr(master, &after);
    expect(same_settings(&before, &after), "terminal settings are restored");
    expect(strstr(tail, "\x1b[?1004l") && strstr(tail, "\x1b[?25h") && strstr(tail, "\x1b[?1049l"),
           "screen, cursor and focus reports are restored");
    close(master), close(slave);
}

static void resize(int w, int h)
{
    struct winsize ws = { .ws_col = (unsigned short)w, .ws_row = (unsigned short)h };
    ioctl(master, TIOCSWINSZ, &ws);
    kill(child, SIGWINCH);
    watch(0.25);
}

/* Without -u or -a, the environment decides on the version; frames counts Unicode ones. */
static void check_version(const char *name, const char *colour, const char *locale, const char *mode, bool unicode)
{
    setenv("COLORTERM", colour, 1);
    setenv("LC_ALL", locale, 1);
    start(name, mode, "-t", "city");
    expect(running() && bytes > 0 && (frames > 0) == unicode, unicode ? "shows Unicode" : "shows ASCII");
    send_keys("q");
    finish();
    unsetenv("COLORTERM");
}

int main(int argc, char **argv)
{
    static const struct { const char *name, *keys; } exits[] = {
        { "space key", " " }, { "escape key", "\x1b" }, { "arrow key", "\x1b[A" }, { "Ctrl-C", "\x03" },
    };

    if (argc != 2)
        return 2;
    program = argv[1];
    setvbuf(stdout, NULL, _IOLBF, 0);
    unsetenv("COLORTERM");              /* also tests the change to 256 colours */

    for (size_t i = 0; i < sizeof exits / sizeof *exits; i++) {
        start(exits[i].name, i % 2 ? "-u" : "-n", "-t", "city");
        send_keys(exits[i].keys);
        finish();
    }
    check_version("full colour and UTF-8", "truecolor", "en_US.UTF-8", "-n", true);
    check_version("256 colours", "", "en_US.UTF-8", "-n", false);
    check_version("no UTF-8", "truecolor", "C", "-n", false);
    check_version("--ascii", "truecolor", "C.utf8", "-a", false);
    check_version("--unicode", "", "C", "-u", true);

    start("SIGTERM", "-u", "-t", "plasma");
    kill(child, SIGTERM);
    finish();

    start("resizing", "-u", "--every", "0.02");
    static const int sizes[][2] = { { 7, 3 }, { 1, 1 }, { 300, 90 }, { 500, 2 }, { 33, 11 }, { 100, 30 } };
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; i++)
        resize(sizes[i][0], sizes[i][1]);
    expect(running(), "survives all sizes");
    send_keys("q");
    finish();

    start("theme changes", "-u", "-t", "city");
    for (int i = 0; i < 6; i++) {
        send_keys("n");
        watch(1.0);
    }
    send_keys("i");
    watch(0.3);
    expect(running(), "n and i do not end it");
    send_keys("q");
    finish();

    start("help", "-u", "-t", "city");
    send_keys("?");
    watch(0.5);
    expect(explained, "? explains the theme");
    send_keys("\x1b[A");
    watch(0.3);
    expect(running(), "an arrow key only closes the explanation");
    send_keys("?");
    watch(0.3);
    send_keys("n");
    watch(1.5);
    send_keys(" ");
    watch(0.3);
    expect(running(), "it stays open for the next theme, and a space only closes it");
    send_keys("?");
    watch(0.3);
    send_keys("q");
    finish();

    start("focus", "-u", "-t", "shooter");
    watch(2);
    size_t seen = frames;
    send_keys("\x1b[O");
    watch(0.3);
    watch(4);
    size_t unseen = frames;
    send_keys("\x1b");                  /* a report in pieces */
    usleep(10000);
    send_keys("[I");
    watch(2);
    printf("     frames per second: %.1f with focus, %.1f without, %.1f with it again\n",
           (double)seen / 2, (double)unseen / 4, (double)frames / 2);
    expect(running(), "focus reports are not taken for keys");
    expect(seen >= 20 && frames >= 20, "full speed with focus");
    expect(unseen >= 3 && unseen <= 5, "one frame per second without");
    send_keys("q");
    finish();
    return failed > 0;
}
