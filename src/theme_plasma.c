/* Abstract plasma. CPU load is heat and turbulence; network traffic sends ripples,
 * download from the left edge and upload from the right. The more memory is in use,
 * the finer the pattern; disk traffic falls as drops. */
#include "theme.h"

#define SINES 1024          /* table size, a power of two */
#define DROP_SIZE 16.0f     /* how far the ring of a drop spreads */
#define MAX_RIPPLES 18
#define RIPPLE_SPEED 32.0f
#define RIPPLE_WIDTH 5.0f

typedef struct { float x, y, radius, power, reach, speed; bool alive; } Ripple;

static const char ramp[] = " .:-=+*#%@";
#define LEVELS 10

/* Cool to hot; each runs from dark to bright. */
static const uint8_t palette[4][LEVELS] = {
    { 0, 17, 18, 24, 25, 31, 37, 44, 80, 159 },
    { 0, 17, 54, 55, 91, 92, 134, 170, 177, 219 },
    { 0, 52, 53, 89, 125, 161, 167, 203, 209, 222 },
    { 0, 52, 88, 124, 160, 196, 202, 208, 220, 230 },
};

static int    W, H;
static float  sine[SINES];
static Ripple ripple[MAX_RIPPLES];
static float  phase, down_due, up_due, drop_due;

static inline float wave(float turns)       /* sin(2 pi turns) */
{
    return sine[(unsigned)(int)floorf(turns * SINES) & (SINES - 1)];
}

static void plasma_init(int w, int h, const Stats *s)
{
    (void)s;
    W = w;
    H = h;
    for (int i = 0; i < SINES; i++)
        sine[i] = sinf(6.2831853f * (float)i / SINES);
    if (phase == 0)
        phase = rndf(0, 500);
    for (int i = 0; i < MAX_RIPPLES; i++)
        ripple[i].alive = false;
}

static void add_ripple(Ripple r)
{
    for (int i = 0; i < MAX_RIPPLES; i++)
        if (!ripple[i].alive) {
            ripple[i] = r;
            return;
        }
}

static void send_ripple(float *due, float level, float x, float dt)
{
    *due -= dt;
    if (level <= 0 || *due > 0)
        return;
    add_ripple((Ripple){ x, rndf(0, (float)H * 2), 0, 0.5f + 1.3f * level,
                         (float)W * 0.8f + 10, RIPPLE_SPEED, true });
    *due = lerpf(6, 0.7f, sqrtf(level)) * rndf(0.7f, 1.3f);
}

static void plasma_frame(Canvas *c, const Stats *s, float dt)
{
    float heat = s->heat;
    float bend = 0.05f + 0.30f * heat;      /* turbulence */
    float fine = lerpf(0.6f, 1.7f, s->full); /* how small the pattern is */

    phase += dt * lerpf(0.045f, 0.16f, heat);
    if (phase > 1000)
        phase -= 1000;                      /* every speed below is n/20 turns */

    send_ripple(&down_due, s->down, 0, dt);
    send_ripple(&up_due, s->up, (float)W, dt);
    drop_due -= dt;
    if (s->disk > 0 && drop_due <= 0) {
        add_ripple((Ripple){ rndf(0, (float)W), rndf(0, (float)H * 2), 0, 1.3f, DROP_SIZE, 11, true });
        drop_due = lerpf(6, 0.25f, sqrtf(s->disk)) * rndf(0.6f, 1.4f);
    }
    for (int i = 0; i < MAX_RIPPLES; i++) {
        ripple[i].radius += ripple[i].speed * dt;
        if (ripple[i].radius > ripple[i].reach)
            ripple[i].alive = false;
    }

    for (int row = 0; row < H; row++) {
        float y = (float)row * 2;           /* cells are about twice as tall as wide */
        float fy = y * fine;
        float row_bend = bend * wave(fy / 47 + phase * 1.2f);
        float row_wave = wave(fy / 61 - phase * 0.7f);

        for (int col = 0; col < W; col++) {
            float x = (float)col, fx = x * fine;
            float v = wave(fx / 83 + phase + row_bend)
                    + row_wave
                    + wave((fx + fy) / 97 + phase * 0.55f + bend * wave(fx / 39 - phase * 1.5f))
                    + wave((fx - fy) / 71 - phase * 0.85f) * (0.4f + heat);
            v /= 3.4f + heat;               /* -1 .. 1 */

            for (int i = 0; i < MAX_RIPPLES; i++) {
                const Ripple *r = &ripple[i];
                if (!r->alive)
                    continue;
                float dx = x - r->x, dy = y - r->y, d2 = dx * dx + dy * dy;
                float in = r->radius - RIPPLE_WIDTH, out = r->radius + RIPPLE_WIDTH;
                if (d2 > out * out || (in > 0 && d2 < in * in))
                    continue;
                float off = 1 - fabsf(sqrtf(d2) - r->radius) / RIPPLE_WIDTH;
                float fade = 1 - r->radius / r->reach;
                if (off > 0)
                    v += off * fade * r->power;
            }

            int level = clampi((int)((v * 0.62f + 0.42f) * LEVELS), 0, LEVELS - 1);
            int hue = clampi((int)(heat * 3.4f + v * 0.6f), 0, 3);
            put(c, col, row, ramp[level], palette[hue][level]);
        }
    }
}

static void plasma_release(void)
{
}

const Theme theme_plasma = {
    12, plasma_init, plasma_frame, plasma_release,
};
