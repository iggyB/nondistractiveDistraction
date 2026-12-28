/* ASCII dreaming machine. See dream.h for what drives it. */
#include <string.h>

#include "dream.h"
#include "noise.h"

static Relief *face;                /* the sculpture, once per size */
static int     fw, fh;
static float   first_s, first_t;

static uint8_t near_colour(uint32_t rgb)        /* in the 6 x 6 x 6 cube */
{
    int r = (int)(rgb >> 16 & 255), g = (int)(rgb >> 8 & 255), b = (int)(rgb & 255);
    return (uint8_t)(16 + 36 * ((r + 25) / 51) + 6 * ((g + 25) / 51) + (b + 25) / 51);
}

static void ascii_dream_init(int w, int h, const Stats *s)
{
    (void)s;
    dream_init((float)w, 2 * (float)h);
    float size = sleeper.size;
    first_s = -0.45f;
    first_t = 0.60f;
    fw = (int)(2.1f * size) + 1;
    fh = (int)(1.25f * size / 2) + 1;
    face = renew(face, (size_t)(fw * fh), sizeof *face);
    for (int y = 0; y < fh; y++)
        for (int x = 0; x < fw; x++)
            face[y * fw + x] = dream_face(first_s + (float)x / size, first_t - (float)y * 2 / size, 1.4f / size);
}

static void dream_frame(Canvas *c, const Stats *s, float dt)
{
    static const char ramp[] = " .,:;-~=+*xo%#&@";
    dream_step(s, dt);

    float size = sleeper.size, t = sleeper.clock;
    int   left = cell(sleeper.head_x + first_s * size), top = cell((sleeper.head_y - first_t * size) / 2);
    float lx = 0.75f * sinf(t * 0.21f), ly = -0.75f, lz = 0.55f;        /* the light above wanders */

    for (int i = 0; i < c->w * c->h / 60; i++) {                       /* mist */
        float x = hash(i, 1) * (float)c->w + t * (0.4f + 1.2f * hash(i, 3)) * (1 + 3 * sleeper.heat);
        put(c, wrap(cell(x), c->w), (int)(hash(i, 2) * (float)c->h * 0.7f), i % 3 ? '.' : '\'', sleeper.heat > 0.6f ? 52 : 236 + i % 3);
    }

    for (int y = 0; y < fh; y++)
        for (int x = 0; x < fw; x++) {
            const Relief *r = &face[y * fw + x];
            float u = first_s + (float)x / size, v = first_t - (float)y * 2 / size;
            if (r->part == NOTHING || v < dream_blanket(u))
                continue;
            float b = clampf(r->nx * lx + r->ny * ly + r->nz * lz, 0, 1);
            int   shade = clampi((int)(b * 15) + (int)(1.6f * hash(x, y)), 1, 15);
            char  ch = ramp[shade];
            int   colour = 237 + shade;
            if (r->part == PILLOW)
                ch = "\"'~,"[(x + 2 * y) % 4], colour = b > 0.45f ? 103 : b > 0.2f ? 60 : 238;
            else if (shade < 4 && r->part == SKIN && wrap(x + 2 * y, 4) < 2)
                ch = ' ';                       /* shadow, with some grain */
            else if (r->part == LASHES)
                ch = '|', colour = 16;
            else if (r->part == SEAM)
                ch = ':', colour = 238;
            else if (r->part == LIPS)
                colour = shade > 9 ? 175 : shade > 4 ? 132 : 95;
            else if (r->part == SKULL) {
                float glow = dream_circuit(u, v);
                if (glow > 0)
                    ch = glow > 0.5f ? '*' : '+', colour = glow > 0.6f ? (sleeper.heat > 0.5f ? 220 : 123) : glow > 0.35f ? (sleeper.heat > 0.5f ? 166 : 37) : 24;
                else
                    colour = 235 + shade / 3;
            }
            float e = (v - 0.285f - 0.035f * sleeper.eye) / 0.035f, f = (u - 0.485f) / 0.03f;
            if (e * e + f * f < 1)
                ch = 'O', colour = sleeper.rem > 0.05f ? (sleeper.rem > 0.5f ? 226 : 180) : 252;
            put(c, left + x, top + y, ch, (uint8_t)colour);
        }

    for (int x = 0; x < c->w; x++) {                                   /* blanket and sheet */
        float u = ((float)x - sleeper.head_x) / size, edge = dream_blanket(u);
        for (int y = c->h - 1; y >= 0; y--) {
            float v = (sleeper.head_y - 2 * (float)y) / size;
            if (v < edge) {
                int  i = cell(u * 7), j = cell((v - edge) * 7);
                bool rim = v > edge - 2.2f / size;
                put(c, x, y, rim ? (wrap(cell((float)x - sleeper.head_x), 5) ? '=' : '+') : wrap(cell((float)x - sleeper.head_x) + y, 4) ? "/\\:x"[(int)(hash(i, j) * 3.99f)] : '.', rim ? 146 : (uint8_t)(hash(i, j + 40) < 0.5f ? 61 : 97));
            } else if (v < -0.52f)
                put(c, x, y, hash(cell(u * 20), y) < 0.3f ? '_' : ' ', 239);
        }
    }

    for (int i = 0; i < MAX_DREAMS; i++)
        for (int k = BITS - 1; k >= 0; k--) {
            const Bit *b = &sleeper.vision[i].bit[k];
            if (b->y / 2 < 0)
                continue;
            char ch = b->home ? (b->ink == 'W' || b->ink == 'C' ? 'o' : b->ink == 'K' ? 'x' : b->ink == 'Y' ? '*' : '#') : '.';
            put(c, cell(b->x), cell(b->y / 2), ch, near_colour(dream_ink(b->ink)));
        }
    for (int i = 0; i < MAX_IDEAS; i++) {
        const Idea *d = &sleeper.idea[i];
        for (int k = 3; k >= 0 && d->alive; k--)
            put(c, cell(d->x - d->vx * 0.05f * (float)k), cell((d->y - d->vy * 0.05f * (float)k) / 2), "*+-."[k], k ? 222 : 231);
    }
    for (int i = 0; i < MAX_WORDS; i++) {
        const Words *w = &sleeper.words[i];
        if (w->alive)
            put_str(c, cell(w->x), cell(w->y / 2), w->text, (uint8_t)(254 - (int)(w->age * 2)));
    }
}

static void dream_release(void)
{
    FREE(face);
}

const Theme theme_dream = { 12, ascii_dream_init, dream_frame, dream_release };
