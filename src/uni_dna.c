/* Unicode DNA sequencer. See dna.h for what drives it. */
#include <string.h>

#include "dna.h"
#include "gfx.h"
#include "noise.h"

static const char letter[] = "ACGT";
static const Rgb  base_colour[4] = { RGB(82, 208, 112), RGB(72, 150, 255), RGB(250, 200, 66), RGB(246, 86, 84) };
static const Rgb  number_colour[5] = { 0xff8c5a, 0x64b0ff, 0xe0b460, 0x78d68c, 0xd08cf0 };      /* as in the help panel */
static const Rgb  READ = RGB(120, 214, 232), OTHER = RGB(240, 176, 128);                        /* the two strands */

static Rgb *liquid;

static void uni_dna_init(int w, int h, const Stats *s)
{
    gfx_init(w, h);
    dna_init((float)w, 2 * (float)h, s);
    for (int y = 0; y < gfx.h; y++) {           /* even, so that only what moves is sent */
        Rgb c = mix(RGB(10, 26, 46), RGB(5, 9, 24), floorf((float)y / (float)gfx.h * 10) / 10);
        for (int x = 0; x < gfx.w; x++)
            gfx.px[y * gfx.w + x] = c;
    }
    gfx_save(&liquid);
}

static int sx(float x) { return cell(2 * x); }

/* ---- The liquid --------------------------------------------------------------------- */

static void draw_far_helix(int k)               /* out of focus, for depth */
{
    float t = dna.clock * (0.5f + 0.2f * (float)k), amp = 4 + 2.0f * (float)k, mid = (0.20f + 0.50f * (float)k) * dna.h + 0.06f * dna.h * sinf(dna.clock * 0.07f + (float)k);
    float slope = k % 2 ? -0.22f : 0.18f;
    for (int x = 0; x < gfx.w; x++) {
        float u = (float)x / 2 + (k % 2 ? t : -t) * 2, y = mid + slope * ((float)x / 2 - 0.5f * dna.w), a = u * 0.21f + t;
        int   y1 = cell(y - amp * cosf(a)), y2 = cell(y - amp * cosf(a + 2.55f));
        Rgb   c = RGB(70, 110, 160);
        if (wrap(cell(2 * u), 6) < 2)
            for (int j = y1 < y2 ? y1 : y2; j <= (y1 < y2 ? y2 : y1); j++)
                px_mix(x, j, c, 0.09f);
        px_mix(x, y1, c, 0.20f), px_mix(x, y1 + 1, c, 0.20f);
        px_mix(x, y2, c, 0.20f), px_mix(x, y2 + 1, c, 0.20f);
    }
}

static void draw_spool(const Mote *m)
{
    int   cx = sx(m->x), cy = cell(m->y);
    float show = clampf(fminf(m->age, 1), 0, 1);

    for (int y = -5; y <= 5; y++)
        for (int x = -11; x <= 11; x++) {
            float u = (float)x / 11, v = (float)y / 5, d = u * u + v * v;
            if (d > 0.97f)
                continue;
            float lit = clampf(0.95f - 0.45f * d - 0.25f * (u + v), 0.15f, 1);
            Rgb   c = mix(RGB(110, 66, 44), RGB(230, 164, 96), lit);
            float wind = fmodf((float)x + 2 * (float)y + 40 - m->age * 5 + 400, 6);     /* DNA wound around it */
            if (fabsf(v) < 0.75f && wind < 2.2f)
                c = mix(c, wind < 1.1f ? READ : OTHER, 0.75f * lit + 0.1f);
            px_mix(cx + x, cy + y, c, show);
        }
    for (int i = 0; i < 16; i++)                                        /* its loose end */
        px_mix(cx - 11 - i, cy + 2 + (int)(1.8f * sinf((float)i * 0.5f + m->age * 3)), i % 4 < 2 ? READ : OTHER, 0.7f * show * (1 - (float)i / 18));
}

static void draw_liquid(void)
{
    gfx_load(liquid);
    for (int k = 0; k < 2; k++)
        draw_far_helix(k);

    float n = dna.crowd * (float)(gfx.w * gfx.h) / 150;
    for (int i = 0; (float)i < n; i++) {        /* loose bases */
        float speed = 0.5f + 1.7f * hash(i, 3), t = dna.clock * speed, show = clampf(n - (float)i, 0, 1) * (0.15f + 0.40f * hash(i, 5));
        int   x = wrap(cell(hash(i, 1) * (float)gfx.w + 2 * (i % 2 ? t : -t) + 4 * sinf(t * 0.7f)), gfx.w);
        int   y = wrap(cell(hash(i, 2) * (float)gfx.h + 0.45f * t + 2 * sinf(t * 0.5f + (float)i)), gfx.h);
        Rgb   c = base_colour[i % 4];
        px_mix(x, y, c, show), px_mix(x + 1, y, c, show);
        if (i % 3 == 0)
            px_mix(x, y + 1, c, 0.7f * show), px_mix(x + 1, y + 1, c, 0.7f * show), px_mix(x + 2, y + 1, RGB(210, 220, 235), 0.6f * show);
    }
    for (int i = 0; i < MAX_SPOOLS; i++)
        if (dna.spool[i].alive)
            draw_spool(&dna.spool[i]);
}

/* ---- The membrane and the pore --------------------------------------------------------- */

static void draw_membrane(void)
{
    float flow = dna.clock * 1.3f;
    for (int y = 0; y < gfx.h; y++) {
        int   mid = sx(dna.x + 0.8f * sinf((float)y * 0.15f + dna.clock * 0.7f));
        float at = (float)y + flow;
        int   lipid = cell(at / 3), part = (int)(at - 3 * (float)lipid);
        float tone = 0.72f + 0.28f * hash(lipid, 7);
        for (int x = -7; x < 7; x++) {
            int  out = x < 0 ? -x - 1 : x;                              /* 0 in the middle, 6 at the heads */
            bool head = out >= 4;
            Rgb  c = head ? mix(RGB(108, 86, 168), RGB(196, 170, 240), out == 5 ? tone : 0.45f * tone) : RGB(74, 58, 104);
            if (head && part == 2)
                c = RGB(50, 40, 84);
            if (!head)
                c = dim(c, wrap(out + part + lipid, 3) == 0 ? 0.55f : 0.9f * tone);
            px(mid + x, y, c);
        }
    }

    /* The pore: a barrel through it, narrow where the bases are told apart. */
    int  cx = sx(dna.x), cy = cell(dna.y), tall = clampi((int)(0.62f * dna.amp), 4, 10);
    Rgb  tint = base_colour[dna_base((long)dna.pos)];
    for (int y = -tall; y <= tall; y++)
        for (int x = -13; x <= 13; x++) {
            float u = (float)x / 13, v = (float)y / (float)tall, gap = 1.3f + 1.6f * u * u;
            float round = powf(fabsf(u), 3) + powf(fabsf(v), 3);
            if (round > 1)
                continue;
            if (fabsf((float)y) < gap) {
                px(cx + x, cy + y, mix(RGB(8, 20, 32), tint, 0.18f + 0.5f * dna.flash * (1 - fabsf(u))));
                continue;
            }
            float lit = clampf(0.85f - 0.5f * v - 0.25f * u, 0.1f, 1) * (wrap(x + (int)(dna.clock * 2), 5) == 0 ? 0.72f : 1);
            Rgb   c = mix(RGB(16, 74, 78), RGB(110, 222, 190), lit);
            px(cx + x, cy + y, mix(c, tint, 0.45f * dna.flash * clampf(1.4f - fabsf((float)y) / 4, 0, 1)));
        }
}

/* ---- DNA --------------------------------------------------------------------------------- */

static void stroke(int x, float y, float y_next, int thick, Rgb c, float shine)
{
    int a = cell(y < y_next ? y : y_next), b = cell(y < y_next ? y_next : y);
    if (b > a)
        b--;
    for (int j = a - thick / 2; j < b - thick / 2 + thick; j++)
        px(x, j, j == a - thick / 2 ? mix(c, RGB(255, 255, 255), shine) : c);
}

static void draw_helix(void)
{
    int   from = sx(dna.x + dna.fork), thick = dna.amp > 8 ? 3 : 2, wide = dna.step >= 3 ? 3 : 2;
    float half = 1 / (2 * dna.amp);

    for (int pass = 0; pass < 2; pass++) {
        for (int x = from; x < gfx.w; x++) {
            Cut a = dna_cut((float)x / 2), b = dna_cut((float)(x + 1) / 2);
            for (int k = 0; k < 2; k++) {
                float z = k ? a.z2 : a.z1;
                if ((z > 0) == pass)
                    stroke(x, k ? a.y2 : a.y1, k ? b.y2 : b.y1, thick - !pass, dim(k ? OTHER : READ, 0.62f + 0.38f * z), pass ? 0.45f * z : 0);
            }
        }
        for (long n = dna_fork() + 1; !pass; n++) {                     /* the pairs, between the far and the near strand */
            float at = dna.x + (float)((double)n + 0.5 - dna.pos) * dna.step;
            int   x = sx(at), one = dna_base(n), two = 3 - one;
            if (x - wide > gfx.w)
                break;
            if (x < from)
                continue;
            Cut   cut = dna_cut(at);
            float len = cut.y2 - cut.y1, z = 0.5f * (cut.z1 + cut.z2);
            int   a = cell(cut.y1), b = cell(cut.y2), dir = b > a ? 1 : -1, all = abs(b - a);
            for (int j = 0; j <= all; j++) {
                float u = all ? (float)j / (float)all : 0, shade = 0.66f + 0.30f * z + 0.12f * fabsf(len) * half;
                Rgb   c = base_colour[u < 0.5f ? one : two];
                if (all > 4 && fabsf(u - 0.5f) * (float)all < 1)
                    shade *= 0.45f;                                     /* where they hold on to each other */
                for (int i = 0; i < wide; i++)
                    px(x + i, a + dir * j, dim(c, clampf(shade, 0.2f, 1) * (i ? 1 : 0.8f)));
            }
            if (fabsf(len) > 8) {
                glyph(x / 2, cell(cut.y1 + 0.27f * len) / 2, (unsigned char)letter[one], RGB(250, 252, 255));
                glyph(x / 2, cell(cut.y1 + 0.75f * len) / 2, (unsigned char)letter[two], RGB(250, 252, 255));
            }
        }
    }
}

static void draw_base(float x, float y, int b, float shade)     /* of a single strand: a stem with its letter */
{
    int col = cell(x), r = cell(y) / 2;
    box(2 * col, 2 * r, 2, 2, dim(base_colour[b], shade));
    glyph(col, r, (unsigned char)letter[b], RGB(8, 14, 26));
}

static void draw_strands(void)
{
    static float fx[MAX_FREED], fy[MAX_FREED];
    long fork = dna_fork();
    int  n = dna_freed(fx, fy);

    for (int i = 0; i + 1 < n; i++)                                     /* the one that is not read */
        for (int k = 0; k < 6; k++) {
            float u = (float)k / 6, x = lerpf(fx[i], fx[i + 1], u), y = lerpf(fy[i], fy[i + 1], u);
            px(sx(x), cell(y), dim(OTHER, 0.75f)), px(sx(x) + 1, cell(y), dim(OTHER, 0.75f)), px(sx(x), cell(y) + 1, dim(OTHER, 0.5f));
        }
    for (int i = 0; i < n; i++)
        draw_base(fx[i], fy[i], 3 - dna_base(fork - i), 0.75f);

    for (int x = 0; x < sx(dna.x + dna.fork); x++) {                    /* the one that is */
        float y = dna_strand((float)x / 2);
        stroke(x, y, dna_strand((float)(x + 1) / 2), 2, READ, 0.3f);
    }
    for (long k = (long)dna.pos; dna_x(k) > -1; k--)
        draw_base(dna_x(k), dna_strand(dna_x(k)), dna_base(k), 1);
    for (long k = (long)dna.pos + 1; k <= fork; k++)
        draw_base(dna.x + (float)((double)k + 0.5 - dna.pos) * dna.step, dna.y, dna_base(k), 1);
}

static void draw_motor(void)
{
    float part = (float)(dna.pos - floor(dna.pos)), rx = 0.62f * dna.amp + 3, ry = 0.95f * dna.amp + 1, mx = dna.x + dna.fork - 0.5f * rx;
    float bite = 0.10f * sinf(6.2831853f * part);

    for (int y = cell(dna.y - 1.4f * ry); y <= cell(dna.y + 1.4f * ry); y++)
        for (int x = sx(mx - 1.4f * rx); x <= sx(mx + 1.4f * rx); x++) {
            float dx = ((float)x / 2 - mx) / rx, dy = ((float)y - dna.y) / ry, turn = atan2f(dy, dx);
            float edge = 1 + 0.09f * sinf(3 * turn + dna.clock * 1.6f) + 0.05f * sinf(5 * turn - dna.clock * 1.1f) + (dy > 0 ? bite : -bite) * fabsf(dy);
            float d = sqrtf(dx * dx + dy * dy) / edge, open = 0.10f + 0.30f * clampf(dx, 0, 1);
            if (d > 1 || fabsf(dy) < open)      /* open where the strands go in and out */
                continue;
            float bump = noise2(dx * 3 + 20 + 0.3f * dna.clock, dy * 3 + 20 - bite * 4, 31);
            float lit = clampf(0.80f - 0.40f * dy - 0.20f * dx - 0.45f * d * d + 0.55f * (bump - 0.5f), 0, 1);
            Rgb   c = mix(RGB(66, 30, 104), RGB(222, 140, 250), lit);
            c = mix(c, RGB(255, 150, 96), 0.45f * dna.heat * (1 - d));
            px_mix(x, y, mix(c, RGB(255, 250, 210), 0.5f * dna.spark * (1 - 0.6f * d)), d > 0.86f ? 0.65f : 0.90f);
        }
    if (dna.spark > 0)
        glow(sx(dna.x + dna.fork + 0.5f * dna.amp), cell(dna.y - 0.5f * dna.amp), 5, RGB(190, 255, 150), 0.8f * dna.spark);
}

/* ---- The graph ------------------------------------------------------------------------------ */

static void draw_graph(void)
{
    if (dna.trace >= gfx.h / 2)
        return;

    int  top = 4 * dna.trace, span = 4 * (dna.letters - dna.trace) - 3, pen = sx(dna.x), last = -1;
    long now = (long)dna.pos, n = now;
    Rgb  tint = base_colour[dna_base(now)];

    for (int y = 2 * dna.trace - 1; y < 2 * dna.letters; y++)           /* the paper */
        for (int x = 0; x <= pen; x++)
            px_mix(x, y, wrap(x - sx(dna_x(now)), 8 * 4) == 0 ? RGB(34, 54, 80) : RGB(6, 14, 28), 0.80f);
    for (int y = cell(dna.y) * 2 + 8; y < top + span; y++)              /* from the pore to the pen */
        if (wrap(y - (int)(dna.clock * 24), 5) < 2)
            dot(pen, y, tint);

    for (int x = -1; x <= pen; x++) {
        float  at = (float)x / 2 - dna.x;
        double where = dna.pos + at / APART;
        long   b = (long)where;
        float  in = (float)(where - (double)b), here = dna_level(b), next = dna_level(b + 1), prev = dna_level(b - 1);
        float  level = in > 0.88f ? lerpf(here, next, (in - 0.88f) / 0.24f) : in < 0.12f ? lerpf(prev, here, 0.5f + in / 0.24f) : here;
        level += 0.13f * (hash((int)((long)(where * 8) % 99991), 5) - 0.5f);
        int y = top + (int)((1 - clampf(level, 0, 1)) * (float)span);
        for (int j = last < 0 ? y : last; j != y; j += y > j ? 1 : -1)
            dot(x, j, base_colour[dna_base(b)]);
        dot(x, y, base_colour[dna_base(b)]);
        last = y;
    }
    glow(pen, last / 2, 3, tint, 0.55f + 0.4f * dna.flash);

    while (dna_x(n) > -4 * APART)
        n--;
    for (; n <= now; n++) {
        int b = dna_base(n), x = cell(dna_x(n)), which;
        char buf[40];
        box(2 * x - 2, 2 * dna.letters, 6, 2, dim(base_colour[b], n == now ? 1 : 0.82f));
        glyph(x, dna.letters, (unsigned char)letter[b], RGB(8, 14, 26));

        int len = dna_number(n, &which, buf, sizeof buf), wide = len * APART - 1, size = (int)strlen(buf);
        if (!len)
            continue;
        Rgb c = which == START ? RGB(140, 150, 172) : number_colour[which];     /* what these letters say */
        int from = x - 1, say = from + (wide - size) / 2;
        for (int i = 0; i < wide; i++)
            if (from + i < say - 1 || from + i > say + size)
                glyph(from + i, dna.label, i == 0 ? 0x2570 : i == wide - 1 ? 0x256f : 0x2500, dim(c, 0.7f));
        text(say, dna.label, buf, c);
    }
}

static void draw_motes(void)
{
    for (int i = 0; i < MAX_IONS; i++) {
        const Mote *m = &dna.ion[i];
        if (!m->alive)
            continue;
        float show = clampf(m->life - m->age, 0, 1);
        int   x = sx(m->x), y = cell(m->y);
        glow(x, y, 2, RGB(208, 140, 240), 0.5f * show);
        px_mix(x, y, RGB(246, 220, 255), show), px_mix(x + 1, y, RGB(246, 220, 255), show);
        for (int k = 1; k < 5; k++)
            px_mix(x + 1 + k, y - (int)(m->vy * 0.03f * (float)k), RGB(190, 120, 230), show * 0.4f * (1 - (float)k / 5));
    }
    for (int i = 0; i < MAX_FUEL; i++) {
        const Mote *m = &dna.fuel[i];
        if (!m->alive)
            continue;
        int  x = sx(m->x), y = cell(m->y);
        bool up = (int)(m->age * 4) % 2;        /* three beads on a string, as ATP has */
        glow(x, y, 3, RGB(120, 230, 120), 0.35f);
        for (int k = 0; k < 3; k++)
            px(x + 2 * k, y + (k + up) % 2, RGB(214, 255, 150)), px(x + 2 * k + 1, y + (k + up) % 2, RGB(120, 214, 96));
    }
    if (dna.flash > 0) {                        /* a base is read; softer when it goes fast */
        float strong = dna.flash * clampf(2.6f / dna.speed, 0.35f, 1);
        glow(sx(dna.x), cell(dna.y), 0.6f * dna.amp + 2, base_colour[dna_base((long)dna.pos)], 0.9f * strong);
    }
}

static void uni_dna_frame(Canvas *c, const Stats *s, float dt)
{
    dna_step(s, dt);
    draw_liquid();
    draw_membrane();
    draw_helix();
    draw_motor();
    draw_strands();
    draw_graph();
    draw_motes();
    gfx_present(c);
}

static void uni_dna_release(void)
{
    FREE(liquid);
    dna_release();
    gfx_release();
}

const Theme uni_dna = { 14, uni_dna_init, uni_dna_frame, uni_dna_release };
