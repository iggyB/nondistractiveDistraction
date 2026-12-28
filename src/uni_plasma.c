/* Unicode abstract scene. Four patterns blend into each other over time. CPU load
 * is heat and turbulence; network traffic sends ripples, download from the left
 * edge and upload from the right. The more memory is in use, the finer the pattern;
 * disk traffic falls as drops. */
#include "gfx.h"
#include "noise.h"

#define SINES 1024              /* table size, a power of two */
#define MAX_RIPPLES 18
#define DROP_SIZE 15.0f         /* how far the ring of a drop spreads */
#define RIPPLE_SPEED 34.0f
#define RIPPLE_WIDTH 5.0f
#define SHADES 40               /* few enough that calm areas need no redrawing */
#define NBLOBS 7
#define HOLD 26.0f              /* seconds per pattern, and to blend to the next */
#define BLEND 7.0f

typedef struct { float x, y, radius, power, reach, speed; bool alive; } Ripple;
enum { WAVES, BLOBS, KALEIDOSCOPE, MARBLE, NPATTERNS };

/* Colour from dark to bright; one row per heat step, cool to hot. */
#define STOPS 6
#define HEATS 5
static const Rgb gradient[HEATS][STOPS] = {
    { RGB(3, 6, 22),   RGB(8, 26, 74),   RGB(14, 74, 128),  RGB(28, 146, 164), RGB(120, 214, 200), RGB(236, 255, 240) },
    { RGB(8, 5, 30),   RGB(38, 20, 98),  RGB(72, 52, 170),  RGB(98, 108, 222), RGB(152, 186, 250), RGB(240, 246, 255) },
    { RGB(16, 4, 34),  RGB(70, 14, 98),  RGB(146, 32, 142), RGB(218, 74, 150), RGB(252, 150, 160), RGB(255, 236, 226) },
    { RGB(22, 4, 20),  RGB(98, 12, 52),  RGB(182, 32, 52),  RGB(238, 92, 48),  RGB(254, 172, 80),  RGB(255, 244, 200) },
    { RGB(30, 4, 6),   RGB(130, 12, 12), RGB(214, 44, 12),  RGB(255, 122, 16), RGB(255, 206, 60),  RGB(255, 255, 224) },
};

static int    W, H;                     /* W counts pixel pairs: square pixels */
static float  sine[SINES];
static float *angle, *radius;           /* polar position, for a picture twice the size */
static int    centre;                   /* where in it the screen starts */
static Ripple ripple[MAX_RIPPLES];
static float  clock_, phase, down_due, up_due, drop_due, held;
static int    now_pattern = -1, next_pattern;
static struct { float x, y; } blob[NBLOBS];

static inline float wave(float turns)   /* sin(2 pi turns) */
{
    /* The offset keeps the number positive, so that the cast rounds down. */
    return sine[(int)(turns * SINES + 4096.0f * SINES) & (SINES - 1)];
}

static void plasma_init(int w, int h, const Stats *s)
{
    (void)s;
    gfx_init(w, h);
    W = w;
    H = gfx.h;
    for (int i = 0; i < SINES; i++)
        sine[i] = sinf(6.2831853f * (float)i / SINES);
    angle = renew(angle, (size_t)(4 * W * H), sizeof *angle);
    radius = renew(radius, (size_t)(4 * W * H), sizeof *radius);
    for (int y = 0; y < 2 * H; y++)
        for (int x = 0; x < 2 * W; x++) {
            float dx = (float)(x - W) + 0.5f, dy = (float)(y - H) + 0.5f;
            angle[y * 2 * W + x] = atan2f(dy, dx) / 6.2831853f;
            radius[y * 2 * W + x] = sqrtf(dx * dx + dy * dy);
        }
    if (now_pattern < 0) {
        phase = rndf(0, 500);
        now_pattern = rndi(NPATTERNS);
        next_pattern = (now_pattern + 1 + rndi(NPATTERNS - 1)) % NPATTERNS;
    }
    for (int i = 0; i < MAX_RIPPLES; i++)
        ripple[i].alive = false;
}

/* Every pattern returns about -1 .. 1. Speeds are multiples of 1/20 turn, so the
 * phase can wrap at 1000 without a jump. */
static inline float pattern(int which, int col, int row, float bend, float fine)
{
    float x = (float)col * fine, y = (float)row * fine, v;
    float a = angle[centre + row * 2 * W + col], r = radius[centre + row * 2 * W + col] * fine;

    switch (which) {
    case WAVES:
        v = wave(x / 83 + phase + bend * wave(y / 47 + phase * 1.2f))
          + wave(y / 61 - phase * 0.7f)
          + wave((x + y) / 97 + phase * 0.55f + bend * wave(x / 39 - phase * 1.5f))
          + wave((x - y) / 71 - phase * 0.85f) * (0.4f + 2 * bend);
        return v / (3.2f + 2 * bend);
    case BLOBS:
        v = 0;
        for (int i = 0; i < NBLOBS; i++) {
            float dx = x - blob[i].x * fine, dy = y - blob[i].y * fine;
            v += (float)(60 + 26 * (i % 3)) * (float)H / 80 / (dx * dx + dy * dy + 30);
        }
        v += bend * 0.35f * wave(x / 31 + phase) * wave(y / 23 - phase * 1.1f);
        v = v > 0 ? v : 0;
        return 2.2f * v / (0.7f + v) - 0.95f;
    case KALEIDOSCOPE: {
        float turn = a * 6 + phase * 0.25f;
        float fold = fabsf(turn - (float)cell(turn) - 0.5f) * 2;
        v = wave(r / 37 - phase + bend * wave(fold + phase * 0.6f))
          + wave(fold * 0.9f + r / 90 + phase * 0.4f)
          + wave((r * (0.5f + fold)) / 29 + phase * 0.5f) * 0.8f;
        return v / 2.5f;
    }
    default: {                                  /* marble: waves bent by waves */
        float u = x / 71 + 0.35f * wave(y / 53 + phase * 0.5f) + bend * wave(x / 27 + y / 35 - phase);
        float w = y / 49 + 0.35f * wave(x / 67 - phase * 0.4f) + bend * wave(y / 21 - x / 44 + phase * 0.7f);
        v = wave(u + 0.5f * wave(w + phase * 0.3f)) + 0.6f * wave(w * 1.7f + u);
        return v / 1.6f;
    }
    }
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
    add_ripple((Ripple){ x, rndf(0, (float)H), 0, 0.35f + 0.9f * level,
                         (float)W * 0.8f + 10, RIPPLE_SPEED, true });
    *due = lerpf(6, 0.7f, sqrtf(level)) * rndf(0.7f, 1.3f);
}

static void plasma_frame(Canvas *c, const Stats *s, float dt)
{
    float heat = s->heat, bend = 0.05f + 0.30f * heat;
    float fine = lerpf(0.6f, 1.7f, s->full);     /* how small the pattern is */
    Rgb   shade[SHADES];

    phase += dt * lerpf(0.03f, 0.15f, heat);
    if (phase > 1000)
        phase -= 1000;
    held += dt;
    if (held > HOLD + BLEND) {
        held = 0;
        now_pattern = next_pattern;
        next_pattern = (now_pattern + 1 + rndi(NPATTERNS - 1)) % NPATTERNS;
    }
    float blend = clampf((held - HOLD) / BLEND, 0, 1);
    blend = smooth(blend);

    /* The palette moves in small heat steps, so it is not all redrawn each frame. */
    float g = floorf(heat * 24) / 24 * (HEATS - 1);
    int   gi = clampi((int)g, 0, HEATS - 2);
    for (int i = 0; i < SHADES; i++) {
        float t = (float)i / (SHADES - 1) * (STOPS - 1);
        int   k = clampi((int)t, 0, STOPS - 2);
        shade[i] = mix(mix(gradient[gi][k], gradient[gi][k + 1], t - (float)k),
                       mix(gradient[gi + 1][k], gradient[gi + 1][k + 1], t - (float)k),
                       g - (float)gi);
    }

    for (int i = 0; i < NBLOBS; i++) {
        float f = (float)i;
        blob[i].x = (float)W * (0.5f + 0.42f * wave(phase * (0.25f + 0.05f * f) + f * 0.31f));
        blob[i].y = (float)H * (0.5f + 0.42f * wave(phase * (0.45f - 0.05f * f) + f * 0.17f));
    }
    clock_ += dt;                               /* the screen wanders over the big picture */
    centre = (int)((float)H * (0.5f + 0.30f * sinf(clock_ * 0.083f))) * 2 * W
           + (int)((float)W * (0.5f + 0.34f * sinf(clock_ * 0.051f)));
    send_ripple(&down_due, s->down, 0, dt);
    send_ripple(&up_due, s->up, (float)W, dt);
    drop_due -= dt;
    if (s->disk > 0 && drop_due <= 0) {
        add_ripple((Ripple){ rndf(0, (float)W), rndf(0, (float)H), 0, 1.0f, DROP_SIZE, 11, true });
        drop_due = lerpf(6, 0.25f, sqrtf(s->disk)) * rndf(0.6f, 1.4f);
    }
    for (int i = 0; i < MAX_RIPPLES; i++) {
        ripple[i].radius += ripple[i].speed * dt;
        if (ripple[i].radius > ripple[i].reach)
            ripple[i].alive = false;
    }

    for (int row = 0; row < H; row++)
        for (int col = 0; col < W; col++) {
            float v = pattern(now_pattern, col, row, bend, fine);
            if (blend > 0)
                v = lerpf(v, pattern(next_pattern, col, row, bend, fine), blend);

            for (int i = 0; i < MAX_RIPPLES; i++) {
                const Ripple *r = &ripple[i];
                if (!r->alive)
                    continue;
                float dx = (float)col - r->x, dy = (float)row - r->y, d2 = dx * dx + dy * dy;
                float in = r->radius - RIPPLE_WIDTH, out = r->radius + RIPPLE_WIDTH;
                if (d2 > out * out || (in > 0 && d2 < in * in))
                    continue;
                float off = 1 - fabsf(sqrtf(d2) - r->radius) / RIPPLE_WIDTH;
                if (off > 0)
                    v += off * (1 - r->radius / r->reach) * r->power;
            }
            Rgb p = shade[clampi((int)((v * 0.52f + 0.44f) * SHADES), 0, SHADES - 1)];
            gfx.px[row * gfx.w + 2 * col] = p;
            gfx.px[row * gfx.w + 2 * col + 1] = p;
        }
    gfx_present(c);
}

static void plasma_release(void)
{
    FREE(angle);
    FREE(radius);
    gfx_release();
}

const Theme uni_plasma = { 12, plasma_init, plasma_frame, plasma_release };
