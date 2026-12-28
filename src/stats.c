#include "stats.h"

#include <math.h>
#include <net/if.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define SAMPLE_EVERY 0.5    /* seconds between reads of /proc */
#define ROUTE_EVERY  10.0   /* seconds between checks for the active interface and disks */
#define EASE_RATE    4.0    /* how fast shown values follow samples */
#define MAX_IFACES   64
#define MAX_DISKS    128

typedef unsigned long long u64;

typedef struct { u64 busy, total; } CpuTicks;

typedef struct {
    char name[IFNAMSIZ];
    u64  rx, tx;
} IfCount;

static Stats       st;
static float      *core_target;
static float       cpu_target;
static double      rx_target, tx_target, io_target;
static float       mem_target;
static CpuTicks   *ticks;               /* [0] = total, [1 + n] = core n */
static bool        demo_mode;
static const char *fixed_iface;
static char        watched[MAX_IFACES][IFNAMSIZ];
static int         nwatched;
static IfCount     counts[MAX_IFACES];
static int         ncounts;
static struct { char name[32]; u64 sectors; } disk[MAX_DISKS];
static int         ndisks;
static double      last_update, last_sample, next_sample, next_route;
static bool        started;

/* ---- CPU ---------------------------------------------------------------- */

static float cpu_delta(CpuTicks *prev, CpuTicks now)
{
    float load = 0;
    if (now.total > prev->total && now.busy >= prev->busy)
        load = (float)(now.busy - prev->busy) / (float)(now.total - prev->total);
    *prev = now;
    return load > 1 ? 1 : load;
}

static bool sample_cpu(void)
{
    FILE *f = fopen("/proc/stat", "r");
    char  line[512];

    if (!f)
        return false;
    for (int i = 0; i < st.ncores; i++)
        core_target[i] = 0;             /* cores that are offline are not listed */

    while (fgets(line, sizeof line, f) && strncmp(line, "cpu", 3) == 0) {
        u64 v[8] = { 0 };   /* user nice system idle iowait irq softirq steal */
        const char *vals = strchr(line, ' ');
        if (!vals || sscanf(vals, "%llu %llu %llu %llu %llu %llu %llu %llu",
                            &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]) < 4)
            continue;

        CpuTicks t = { .busy = v[0] + v[1] + v[2] + v[5] + v[6] + v[7] };
        t.total = t.busy + v[3] + v[4];

        if (line[3] == ' ') {
            cpu_target = cpu_delta(&ticks[0], t);
        } else {
            int n = atoi(line + 3);
            if (n >= 0 && n < st.ncores)
                core_target[n] = cpu_delta(&ticks[1 + n], t);
        }
    }
    fclose(f);
    return true;
}

/* ---- Network ------------------------------------------------------------ */

static void watch(const char *name)
{
    for (int i = 0; i < nwatched; i++)
        if (strcmp(watched[i], name) == 0)
            return;
    if (nwatched < MAX_IFACES)
        snprintf(watched[nwatched++], IFNAMSIZ, "%s", name);
}

static bool is_watched(const char *name)
{
    for (int i = 0; i < nwatched; i++)
        if (strcmp(watched[i], name) == 0)
            return true;
    return false;
}

/* Split a /proc/net/dev line into name and byte counters. */
static bool parse_dev(char *line, IfCount *c)
{
    char *colon = strchr(line, ':');
    if (!colon)
        return false;
    *colon = 0;
    return sscanf(line, "%15s", c->name) == 1 &&
           sscanf(colon + 1, "%llu %*u %*u %*u %*u %*u %*u %*u %llu", &c->rx, &c->tx) == 2;
}

/* Watch the interfaces that carry the default route. Counting everything would
 * count container and bridge traffic twice. */
static void find_ifaces(void)
{
    char  line[512], name[IFNAMSIZ];
    FILE *f;

    nwatched = 0;
    if (fixed_iface) {
        watch(fixed_iface);
        return;
    }

    if ((f = fopen("/proc/net/route", "r"))) {
        while (fgets(line, sizeof line, f)) {
            unsigned long dest, mask;
            unsigned flags;
            if (sscanf(line, "%15s %lx %*x %x %*d %*d %*d %lx",
                       name, &dest, &flags, &mask) == 4 &&
                dest == 0 && mask == 0 && (flags & 1))
                watch(name);
        }
        fclose(f);
    }

    /* No default route: physical interfaces, or failing that all except lo. */
    for (int physical = 1; nwatched == 0 && physical >= 0; physical--) {
        if (!(f = fopen("/proc/net/dev", "r")))
            return;
        while (fgets(line, sizeof line, f)) {
            IfCount c;
            char    path[64];
            if (!parse_dev(line, &c) || strcmp(c.name, "lo") == 0)
                continue;
            snprintf(path, sizeof path, "/sys/class/net/%s/device", c.name);
            if (!physical || access(path, F_OK) == 0)
                watch(c.name);
        }
        fclose(f);
    }
}

static void sample_net(double elapsed)
{
    IfCount fresh[MAX_IFACES];
    int     nfresh = 0;
    u64     rx = 0, tx = 0;
    char    line[512];
    FILE   *f = fopen("/proc/net/dev", "r");

    if (!f)
        return;
    while (nfresh < MAX_IFACES && fgets(line, sizeof line, f)) {
        IfCount *c = &fresh[nfresh];
        if (!parse_dev(line, c) || !is_watched(c->name))
            continue;
        nfresh++;
        for (int i = 0; i < ncounts; i++) {
            if (strcmp(counts[i].name, c->name) != 0)
                continue;
            if (c->rx > counts[i].rx) rx += c->rx - counts[i].rx;
            if (c->tx > counts[i].tx) tx += c->tx - counts[i].tx;
        }
    }
    fclose(f);

    memcpy(counts, fresh, (size_t)nfresh * sizeof *fresh);
    ncounts = nfresh;
    rx_target = elapsed > 0 ? (double)rx / elapsed : 0;
    tx_target = elapsed > 0 ? (double)tx / elapsed : 0;
}

/* ---- Memory and disks ---------------------------------------------------- */

static void sample_mem(void)
{
    u64   total = 0, avail = 0;
    char  line[128];
    FILE *f = fopen("/proc/meminfo", "r");

    if (!f)
        return;
    while ((!total || !avail) && fgets(line, sizeof line, f)) {
        sscanf(line, "MemTotal: %llu", &total);
        sscanf(line, "MemAvailable: %llu", &avail);
    }
    fclose(f);
    if (total && avail <= total)
        mem_target = (float)(total - avail) / (float)total;
}

/* Real disks have a device behind them. Partitions, RAID arrays and loop devices do
 * not, and counting those would count the same data twice. */
static bool is_disk(const char *name)
{
    char path[64];
    snprintf(path, sizeof path, "/sys/block/%s/device", name);
    return access(path, F_OK) == 0;
}

/* rescan: look for disks that were added. Only then are unknown names looked up. */
static void sample_disks(double elapsed, bool rescan)
{
    u64   moved = 0;
    char  line[512], name[32];
    FILE *f = fopen("/proc/diskstats", "r");

    if (!f)
        return;
    while (fgets(line, sizeof line, f)) {
        u64 in, out;
        int i = 0;
        if (sscanf(line, "%*u %*u %31s %*u %*u %llu %*u %*u %*u %llu", name, &in, &out) != 3)
            continue;
        while (i < ndisks && strcmp(disk[i].name, name) != 0)
            i++;
        if (i < ndisks) {
            if (in + out > disk[i].sectors)
                moved += in + out - disk[i].sectors;
        } else if (rescan && ndisks < MAX_DISKS && is_disk(name)) {
            snprintf(disk[ndisks++].name, sizeof disk->name, "%s", name);
        } else {
            continue;
        }
        disk[i].sectors = in + out;
    }
    fclose(f);
    io_target = elapsed > 0 ? (double)moved * 512 / elapsed : 0;    /* always 512 here */
}

/* ---- Demo --------------------------------------------------------------- */

static float wave(double t, double period, double phase)
{
    return (float)(0.5 - 0.5 * cos(6.28318530718 * (t / period + phase)));
}

static float hour_of_day(void)
{
    time_t    now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    return (float)tm.tm_hour + (float)tm.tm_min / 60 + (float)tm.tm_sec / 3600;
}

static void sample_demo(double t)
{
    float base = wave(t, 40, 0), sum = 0;
    for (int i = 0; i < st.ncores; i++) {
        float v = 1.3f * base * (0.4f + 0.6f * wave(t, 9 + i % 7, i * 0.37));
        core_target[i] = v > 1 ? 1 : v;
        sum += core_target[i];
    }
    cpu_target = sum / (float)st.ncores;
    rx_target = pow(10, 2.5 + 6.5 * wave(t, 30, 0));
    tx_target = pow(10, 2.5 + 6.0 * wave(t, 23, 0.3));
    io_target = pow(10, 2.5 + 6.5 * wave(t, 34, 0.6));
    mem_target = 0.1f + 0.85f * wave(t, 50, 0.2);
}

/* ---- Public ------------------------------------------------------------- */

static float log_level(double rate)
{
    double v = rate > 1e3 ? log10(rate / 1e3) / 6 : 0;
    return v > 1 ? 1 : (float)v;
}

bool stats_open(const char *iface, bool demo)
{
    long n = sysconf(_SC_NPROCESSORS_CONF);

    demo_mode = demo;
    fixed_iface = iface;
    st.ncores = n > 0 ? (int)n : 1;
    st.core = calloc((size_t)st.ncores, sizeof *st.core);
    core_target = calloc((size_t)st.ncores, sizeof *core_target);
    ticks = calloc((size_t)st.ncores + 1, sizeof *ticks);
    if (!st.core || !core_target || !ticks) {
        fprintf(stderr, "ndd: out of memory\n");
        return false;
    }
    if (demo)
        return true;

    if (iface && if_nametoindex(iface) == 0) {
        fprintf(stderr, "ndd: no network interface named '%s'\n", iface);
        return false;
    }
    if (!sample_cpu()) {
        perror("ndd: /proc/stat");
        return false;
    }
    return true;
}

const Stats *stats_update(double now)
{
    if (!started) {
        started = true;
        last_update = last_sample = now;
        next_route = now + ROUTE_EVERY;
        next_sample = now + 0.15;       /* first reading soon after start */
        if (!demo_mode) {
            sample_cpu();               /* only sets the starting counters */
            find_ifaces();
            sample_net(0);
            sample_disks(0, true);
            sample_mem();
            st.mem = mem_target;        /* it is a level, so no need to rise from 0 */
        }
        cpu_target = 0;
        memset(core_target, 0, (size_t)st.ncores * sizeof *core_target);
    }

    if (now >= next_sample) {
        if (demo_mode) {
            sample_demo(now);
        } else {
            bool rescan = now >= next_route;
            if (rescan) {
                find_ifaces();
                next_route = now + ROUTE_EVERY;
            }
            sample_cpu();
            sample_net(now - last_sample);
            sample_disks(now - last_sample, rescan);
            sample_mem();
        }
        last_sample = now;
        next_sample = now + SAMPLE_EVERY;
    }

    st.hour = demo_mode ? (float)(fmod(now, 90) / 90 * 24) : hour_of_day();

    float k = (float)(1 - exp(-(now - last_update) * EASE_RATE));
    last_update = now;
    st.peak = 0;
    for (int i = 0; i < st.ncores; i++) {
        st.core[i] += (core_target[i] - st.core[i]) * k;
        if (st.core[i] > st.peak)
            st.peak = st.core[i];
    }
    st.cpu += (cpu_target - st.cpu) * k;
    st.rx  += (rx_target - st.rx) * k;
    st.tx  += (tx_target - st.tx) * k;
    st.io  += (io_target - st.io) * k;
    st.mem += (mem_target - st.mem) * (float)k;
    st.heat = heat_of(st.cpu, st.peak);
    st.full = full_of(st.mem);
    st.down = log_level(st.rx);
    st.up   = log_level(st.tx);
    st.disk = log_level(st.io);
    return &st;
}

void stats_close(void)
{
    free(st.core);
    free(core_target);
    free(ticks);
}
