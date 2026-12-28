/* ASCII DNA sequencer. See dna.h for what drives it. */
#include <string.h>

#include "dna.h"
#include "noise.h"

static const char    letter[] = "ACGT";
static const uint8_t base_colour[4] = { 77, 75, 221, 203 };
static const uint8_t base_faint[4] = { 65, 67, 137, 131 };
static const uint8_t number_colour[5] = { 209, 75, 179, 114, 176 };     /* as in the help panel */

static void ascii_dna_init(int w, int h, const Stats *s)
{
    dna_init((float)w, 2 * (float)h, s);
}

static int row(float y) { return cell(y / 2); }

static void draw_liquid(Canvas *c)
{
    int n = (int)(dna.crowd * (float)(c->w * c->h) / 26);
    for (int i = 0; i < n; i++) {               /* loose bases, drifting about */
        float speed = 0.5f + 1.6f * hash(i, 3), t = dna.clock * speed;
        int   x = wrap(cell(hash(i, 1) * (float)c->w + (i % 2 ? t : -t) + 2 * sinf(t * 0.7f)), c->w);
        int   y = wrap(cell(hash(i, 2) * (float)c->h + 0.3f * t + sinf(t * 0.5f + (float)i)), c->h);
        put(c, x, y, i % 3 ? '.' : "acgt"[i / 3 % 4], i % 3 ? (uint8_t)(239 + i % 4) : base_faint[i / 3 % 4]);
    }
    for (int i = 0; i < MAX_SPOOLS; i++) {
        static const char *const thread[3] = { "(//|\\\\)", "(/|\\\\\\)", "(///|\\)" };
        const Mote *m = &dna.spool[i];
        if (!m->alive)
            continue;
        int x = cell(m->x) - 3, y = row(m->y);
        put_str(c, x, y - 1, " .---. ", 179);
        put_str(c, x, y, thread[(int)(m->age * 4) % 3], 215);
        put_str(c, x, y + 1, " `---' ", 179);
        put_str(c, x - 4, y + ((int)(m->age * 2) % 2), "~-~", 137);
    }
}

static void draw_membrane(Canvas *c)
{
    int gate = row(dna.y), thick = c->h >= 20 ? 3 : 1;

    for (int y = 0; y < c->h; y++) {
        int x = cell(dna.x + 0.9f * sinf((float)y * 0.33f + dna.clock * 0.7f)) - 3;
        int lipid = y + (int)(dna.clock * 0.8f), kind = (int)(hash(lipid, 7) * 2.99f);
        if (abs(y - gate) <= thick)
            continue;
        put_str(c, x, y, wrap(lipid, 2) ? "O~--~O" : "o-~~-o", (uint8_t)(97 + kind));
        put(c, x, y, wrap(lipid, 2) ? 'O' : 'o', (uint8_t)(139 + kind));
        put(c, x + 5, y, wrap(lipid, 2) ? 'O' : 'o', (uint8_t)(139 + kind));
    }
    int x = cell(dna.x) - 4;
    for (int k = -thick; k <= thick; k++) {
        const char *part = k == 0 ? "        " : abs(k) == 1 ? "{%####%}" : abs(k) == 2 ? " {%##%} " : "  {##}  ";
        put_str(c, x, gate + k, part, abs(k) == 1 && dna.flash > 0.3f ? 158 : 72);
    }
}

static void draw_helix(Canvas *c)
{
    int from = cell(dna.x + dna.fork), fork = (int)dna_fork();

    for (long n = fork + 1; ; n++) {                                    /* the pairs */
        int x = cell(dna.x + (float)((double)n + 0.5 - dna.pos) * dna.step);
        if (x >= c->w)
            break;
        Cut cut = dna_cut((float)x + 0.5f);
        int a = row(cut.y1), b = row(cut.y2), dir = b > a ? 1 : -1, len = abs(b - a), one = dna_base(n), two = 3 - one;
        for (int k = 1; k < len; k++) {
            bool first = 2 * k < len, mid = 2 * k == len;
            bool named = len > 2 && (k == (len + 2) / 4 || k == len - (len + 2) / 4);
            put(c, x, a + dir * k, mid ? ':' : named ? letter[first ? one : two] : '|', mid ? 244 : base_colour[first ? one : two]);
        }
    }
    for (int pass = 0; pass < 2; pass++)                                /* the strands, the near one last */
        for (int x = from; x < c->w; x++) {
            Cut cut = dna_cut((float)x + 0.5f), next = dna_cut((float)x + 1.5f);
            for (int k = 0; k < 2; k++) {
                float z = k ? cut.z2 : cut.z1, y = k ? cut.y2 : cut.y1, y_next = k ? next.y2 : next.y1;
                if ((z > 0) != pass)
                    continue;
                float slope = y_next - y;
                char  ch = pass ? (slope < -0.9f ? '/' : slope > 0.9f ? '\\' : '@') : slope < -0.9f ? '/' : slope > 0.9f ? '\\' : 'o';
                put(c, x, row(y), ch, k ? (pass ? 223 : 137) : pass ? 159 : 66);
            }
        }
}

static void draw_strands(Canvas *c)
{
    static float fx[MAX_FREED], fy[MAX_FREED];
    long fork = dna_fork();
    int  n = dna_freed(fx, fy);

    for (int i = 0; i < n; i++) {                                       /* the one that is not read */
        int b = 3 - dna_base(fork - i), x = cell(fx[i]), y = row(fy[i]);
        if (i + 1 < n)
            put(c, cell((fx[i] + fx[i + 1]) / 2), row((fy[i] + fy[i + 1]) / 2), '-', 137);
        put(c, x, y, letter[b], base_colour[b]);
    }
    for (int x = 0; (float)x < dna.x + dna.fork; x++)                   /* the one that is */
        put(c, x, row(dna_strand((float)x + 0.5f)), '-', 66);
    for (long k = (long)dna.pos; dna_x(k) > -1; k--) {
        int x = cell(dna_x(k));
        put(c, x, row(dna_strand((float)x + 0.5f)), letter[dna_base(k)], base_colour[dna_base(k)]);
    }
    for (long k = (long)dna.pos + 1; k <= fork; k++)
        put(c, cell(dna.x + (float)((double)k + 0.5 - dna.pos) * dna.step), row(dna.y), letter[dna_base(k)], base_colour[dna_base(k)]);
}

static void draw_motor(Canvas *c)
{
    float step = (float)(dna.pos - floor(dna.pos)), rx = 0.62f * dna.amp + 3, ry = 0.88f * dna.amp + 1, mx = dna.x + dna.fork - 0.5f * rx;
    int   reach = (int)rx + 3;

    for (int y = row(dna.y - ry) - 1; y <= row(dna.y + ry) + 1; y++)
        for (int x = cell(mx) - reach; x <= cell(mx) + reach; x++) {
            float dx = ((float)x + 0.5f - mx) / rx, dy = (2 * (float)y + 1 - dna.y) / ry;
            float turn = atan2f(dy, dx), edge = 1 + 0.10f * sinf(3 * turn + dna.clock * 1.6f) + 0.06f * sinf(6.2831853f * step) * (dy > 0 ? 1.0f : -1.0f);
            float d = sqrtf(dx * dx + dy * dy) / edge;
            if (d > 1 || y == row(dna.y) || (fabsf(dy) < 0.5f && dx > 0.45f))   /* open where the strands go in and out */
                continue;
            bool hot = dna.spark > 0.3f;
            if (d > 1 - 1.1f / fminf(rx, ry * 0.5f + 1))
                put(c, x, y, fabsf(dy) > 0.8f ? (dy < 0 ? '"' : '_') : dx * dy < 0 ? '/' : '\\', hot ? 231 : 183);
            else
                put(c, x, y, "%&#8"[(int)(hash(x - cell(mx), y + (int)(dna.clock * 1.5f)) * 3.99f)], hot ? 219 : dna.heat > 0.6f ? 170 : 97);
        }
}

static void draw_graph(Canvas *c)
{
    int span = dna.letters - dna.trace - 1, pen = cell(dna.x), before = -1;

    if (dna.trace >= c->h)
        return;
    for (int y = row(dna.y) + 2 + (c->h >= 20) * 2; y < dna.trace + span; y++)  /* from the pore to the pen */
        if (wrap(y - (int)(dna.clock * 6), 3) == 0)
            put(c, pen, y, ':', base_colour[dna_base((long)dna.pos)]);
    long n = (long)dna.pos;
    while (dna_x(n) > -APART)
        n--;
    for (; n <= (long)dna.pos; n++) {
        int   b = dna_base(n), x = cell(dna_x(n)), y = dna.trace + clampi((int)((1 - dna_level(n)) * (float)span + 0.5f), 0, span);
        float noise = hash((int)(n % 9973), 5);
        for (int k = -2; k < 2 && x + k <= pen; k++)
            put(c, x + k, y, noise * (float)(k + 3) - floorf(noise * (float)(k + 3)) > 0.7f ? '~' : '_', base_colour[b]);
        if (before >= 0)
            for (int j = before < y ? before + 1 : y + 1; j <= (before < y ? y : before); j++)
                put(c, x - 2, j, '|', 250);
        before = y;
        put(c, x, dna.letters, letter[b], base_colour[b]);

        char buf[40];
        int  which, len = dna_number(n, &which, buf, sizeof buf), wide = len * APART - 1, size = (int)strlen(buf);
        if (len) {                                                      /* what these letters say */
            int colour = which == START ? 246 : number_colour[which];
            x -= 1;
            put(c, x, dna.label, '[', (uint8_t)colour), put(c, x + wide - 1, dna.label, ']', (uint8_t)colour);
            put_str(c, x + (wide - size + 1) / 2, dna.label, buf, (uint8_t)colour);
        }
    }
}

static void draw_motes(Canvas *c)
{
    for (int i = 0; i < MAX_IONS; i++) {
        const Mote *m = &dna.ion[i];
        if (m->alive)
            put(c, cell(m->x), row(m->y), '+', m->age < 0.55f * m->life ? 177 : 96);
    }
    for (int i = 0; i < MAX_FUEL; i++) {
        const Mote *m = &dna.fuel[i];
        if (m->alive)
            put(c, cell(m->x), row(m->y), "*x"[(int)(m->age * 5) % 2], 120);
    }
    if (dna.flash > 0.45f) {                                            /* a base is read */
        int x = cell(dna.x), y = row(dna.y), b = dna_base((long)dna.pos - 1);
        put(c, x - 5, y - 1, '\\', base_colour[b]), put(c, x - 5, y + 1, '/', base_colour[b]);
        put(c, x - 1, y, letter[b], 231);
        put(c, x - 2, y, '(', base_colour[b]), put(c, x, y, ')', base_colour[b]);
    }
}

static void dna_frame(Canvas *c, const Stats *s, float dt)
{
    dna_step(s, dt);
    draw_liquid(c);
    draw_membrane(c);
    draw_helix(c);
    draw_motor(c);
    draw_strands(c);
    draw_graph(c);
    draw_motes(c);
}

const Theme theme_dna = { 14, ascii_dna_init, dna_frame, dna_release };
