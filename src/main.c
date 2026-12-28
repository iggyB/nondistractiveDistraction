#include <errno.h>
#include <getopt.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "help.h"
#include "status.h"
#include "themes.h"
#include "version.h"

#define THEME_MINUTES 10.0  /* before moving on to another theme */
#define UNSEEN_FPS 1        /* while the window does not have the focus */

static volatile sig_atomic_t quit, resized;

static double now_seconds(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static void on_signal(int sig)
{
    if (sig == SIGWINCH)
        resized = 1;
    else
        quit = 1;
}

static void catch_signals(void)
{
    struct sigaction sa = { .sa_handler = on_signal };
    const int sigs[] = { SIGWINCH, SIGINT, SIGTERM, SIGHUP, SIGQUIT };

    sigemptyset(&sa.sa_mask);
    for (size_t i = 0; i < sizeof sigs / sizeof *sigs; i++)
        sigaction(sigs[i], &sa, NULL);
    signal(SIGPIPE, SIG_IGN);
}

/* ---- Main --------------------------------------------------------------- */

typedef struct {
    bool show_status;
    bool next;              /* go to the next theme */
    bool help;              /* the panel that explains the theme is open */
    double help_since;
    bool focused;           /* false: nobody is looking, as far as the terminal knows */
} Controls;

static bool key_waiting(int ms)
{
    struct pollfd pfd = { .fd = STDIN_FILENO, .events = POLLIN };
    return poll(&pfd, 1, ms) > 0;
}

static void read_keys(Controls *ctl)
{
    char    keys[64];
    ssize_t n = read(STDIN_FILENO, keys, sizeof keys);

    if (n == 0 || (n < 0 && errno != EINTR && errno != EAGAIN))
        quit = 1;           /* terminal closed */
    for (ssize_t i = 0; i < n && !quit; i++) {
        if (keys[i] == 0x1b) {
            /* A focus report, which may arrive in pieces, or a key such as an arrow. */
            while (n - i < 3 && n < (ssize_t)sizeof keys && key_waiting(50)) {
                ssize_t more = read(STDIN_FILENO, keys + n, 1);
                if (more <= 0)
                    break;
                n += more;
            }
            if (n - i >= 3 && keys[i + 1] == '[' && (keys[i + 2] == 'I' || keys[i + 2] == 'O')) {
                ctl->focused = keys[i + 2] == 'I';
                i += 2;
            } else if (ctl->help) {
                ctl->help = false;
                return;                         /* also drops the rest of an arrow key */
            } else {
                quit = 1;
            }
        } else if (keys[i] == 'i' || keys[i] == 'I') {
            ctl->show_status = !ctl->show_status;
        } else if (keys[i] == 'n' || keys[i] == 'N') {
            ctl->next = true;
            ctl->help_since = now_seconds();
        } else if (keys[i] == '?') {
            ctl->help = !ctl->help;
            ctl->help_since = now_seconds();
        } else if (ctl->help && keys[i] != 0x03 && keys[i] != 'q' && keys[i] != 'Q') {
            ctl->help = false;                  /* any key closes it, and only it */
        } else {
            quit = 1;
        }
    }
}

/* Wait until the given time, handling keys. Returns early on a signal, and when the
 * window gets the focus back. */
static void wait_until(double when, Controls *ctl)
{
    double left;
    bool   focused = ctl->focused;

    while (!quit && !resized && (left = when - now_seconds()) > 0) {
        if (key_waiting((int)ceil(left * 1000)))
            read_keys(ctl);
        if (ctl->focused && !focused)
            return;
        focused = ctl->focused;
    }
}

static void list_themes(FILE *f)
{
    for (int i = 0; i < nthemes; i++)
        fprintf(f, "  %-10s %s\n", themes[i].name, themes[i].desc);
}

static void usage(FILE *f)
{
    fprintf(f,
        "Usage: ndd [options]\n"
        "nondistractiveDistraction: a terminal screensaver shaped by CPU load, memory,\n"
        "network and disk traffic.\n\n"
        "  -t, --theme NAME   theme to show (default: random, changing now and then)\n"
        "      --every MIN    minutes per theme, 0 = never change (default: 10, or 0\n"
        "                     with --theme)\n"
        "  -u, --unicode      detailed version: Unicode graphics in full colour (default,\n"
        "                     if the terminal is known to support it)\n"
        "  -a, --ascii        plain version: ASCII characters in 256 colours\n"
        "  -l, --list         list themes\n"
        "  -n, --no-status    start with the status line hidden\n"
        "      --iface NAME   network interface to watch (default: automatic)\n"
        "      --demo         use made-up, cycling load\n"
        "  -h, --help         show this help\n"
        "  -V, --version      show the version\n\n"
        "Keys: ? explains the theme, i shows or hides the status line, n goes to the\n"
        "next theme, any other key exits.\n\n"
        "Themes:\n");
    list_themes(f);
}

int main(int argc, char **argv)
{
    enum { OPT_IFACE = 256, OPT_DEMO, OPT_EVERY };
    static const struct option opts[] = {
        { "theme",     required_argument, NULL, 't' },
        { "unicode",   no_argument,       NULL, 'u' },
        { "ascii",     no_argument,       NULL, 'a' },
        { "list",      no_argument,       NULL, 'l' },
        { "no-status", no_argument,       NULL, 'n' },
        { "every",     required_argument, NULL, OPT_EVERY },
        { "iface",     required_argument, NULL, OPT_IFACE },
        { "demo",      no_argument,       NULL, OPT_DEMO },
        { "help",      no_argument,       NULL, 'h' },
        { "version",   no_argument,       NULL, 'V' },
        { 0 },
    };
    int  pick = -1;
    const char  *iface = NULL;
    bool demo = false, unicode = term_suits_unicode();
    Controls ctl = { .show_status = true, .focused = true };
    double every = -1;                  /* seconds; -1 = not given */
    char  *end;
    int  o;

    while ((o = getopt_long(argc, argv, "t:ualnhV", opts, NULL)) != -1) {
        switch (o) {
        case 't':
            for (int i = 0; i < nthemes; i++)
                if (strcmp(themes[i].name, optarg) == 0)
                    pick = i;
            if (pick < 0) {
                fprintf(stderr, "ndd: unknown theme '%s'. Available:\n", optarg);
                list_themes(stderr);
                return 2;
            }
            break;
        case 'u': unicode = true; break;
        case 'a': unicode = false; break;
        case 'l': list_themes(stdout); return 0;
        case 'n': ctl.show_status = false; break;
        case OPT_EVERY:
            every = strtod(optarg, &end) * 60;
            if (end == optarg || *end || !(every >= 0 && every < 1e9)) {
                fprintf(stderr, "ndd: --every needs a number of minutes, not '%s'\n", optarg);
                return 2;
            }
            break;
        case OPT_IFACE: iface = optarg; break;
        case OPT_DEMO: demo = true; break;
        case 'h': usage(stdout); return 0;
        case 'V': puts("ndd " VERSION); return 0;
        default:
            fprintf(stderr, "Try 'ndd --help'.\n");
            return 2;
        }
    }
    if (optind < argc) {
        fprintf(stderr, "ndd: unexpected argument '%s'\n"
                        "Try 'ndd --help'.\n", argv[optind]);
        return 2;
    }

    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    rnd_seed((uint32_t)ts.tv_nsec ^ (uint32_t)ts.tv_sec ^ ((uint32_t)getpid() << 16));
    if (every < 0)
        every = pick < 0 ? THEME_MINUTES * 60 : 0;
    int order[MAX_THEMES], at = 0;                 /* shuffled, so that none comes back early */
    for (int i = 0; i < nthemes; i++) {
        int j = rndi(i + 1);
        order[i] = order[j];
        order[j] = i;
    }
    while (pick >= 0 && order[at] != pick)
        at++;
    const Theme *theme = unicode ? themes[order[at]].unicode : themes[order[at]].ascii;

    if (!stats_open(iface, demo))
        return 1;
    catch_signals();
    if (!term_open(unicode))
        return 1;

    Canvas *c = term_canvas();
    double  start = now_seconds(), prev = start, next = start, change = start + every;
    float   covered = 0;
    bool    leaving = false;
    const Stats *s = stats_update(prev);
    theme->init(c->w, c->h, s);

    while (!quit) {
        double now = now_seconds();
        float  dt = clampf((float)(now - prev), 0, 1.1f);   /* e.g. after suspend */
        prev = now;
        s = stats_update(now);

        if (ctl.next || (every > 0 && now >= change)) {
            ctl.next = false;
            leaving = true;
            change = now + every;
        }
        covered = clampf(covered + (leaving ? dt : -dt) / FADE_TIME, 0, 1);
        if (leaving && covered >= 1) {
            leaving = false;
            theme->release();
            at = (at + 1) % nthemes;
            theme = unicode ? themes[order[at]].unicode : themes[order[at]].ascii;
            theme->init(c->w, c->h, s);
        }
        if (resized) {
            resized = 0;
            term_resize();
            theme->init(c->w, c->h, s);
        }

        term_clear();
        theme->frame(c, s, dt);
        if (covered > 0)
            cover(c, covered, unicode);
        if (ctl.show_status)
            draw_status(c, s, (float)(now - start), unicode);
        if (ctl.help && now - ctl.help_since > HELP_SECONDS)
            ctl.help = false;
        if (ctl.help)
            draw_help(c, themes[order[at]].name, s, clampf((float)(now - ctl.help_since), 0, HELP_SECONDS), unicode);
        if (!term_present())
            break;

        /* Time in the scene goes on at the same speed; it is only drawn less often. */
        double period = 1.0 / (ctl.focused ? theme->fps : UNSEEN_FPS);
        next += period;
        if (next < now || next > now + period)
            next = now + period;
        wait_until(next, &ctl);
        if (next > now_seconds())               /* woken early */
            next = now_seconds();
    }

    theme->release();
    stats_close();
    term_close();
    return 0;
}
