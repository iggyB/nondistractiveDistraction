#include "dream.h"

#include <string.h>

#include "noise.h"

Sleeper sleeper;
static float word_due, idea_due, snore_due, look_due, look_to;

/* ---- Things to dream of ------------------------------------------------------- */

enum { SWIM, FLAP, TURN, ROCK, TICK, SCUTTLE, FLOAT };

static const struct { int move; bool nightmare; const char *row[18]; } shapes[] = {
    { SWIM, false, {
        "      C  C",
        "     C CC C",
        "        C",
        "     BBBBBBBB",
        "  BBBBBBBBBBBBBB            BB",
        " BBBBBBBBBBBBBBBBB       BB BB",
        "BBBBBBBBBBBBBBBBBBBB      BBBB",
        "BBWKBBBBBBBBBBBBBBBBBB   BBB",
        "BBBBBBBBBBBBBBBBBBBBBBBBBBB",
        "bCCCCCCBBBbbBBBBBBBBBBBBB",
        " CbCbCbCCbbbbBBBBBBBBBb",
        "  CCCCCCCCbbbCCCbbbb",
        "     CCCCCCbb" } },
    { TURN, false, {
        "                        SSSSSS",
        "                        WWWWWW",
        "                    SSSSPPPPPP",
        "                    WWWWPPPPPP",
        "                SSSSPPPPPPPPPP",
        "                WWWWPPPPPPPPPP",
        "            SSSSPPPPPPPP",
        "            WWWWPPPPPPPP",
        "        SSSSPPPPPPPP",
        "        WWWWPPPPPPPP",
        "    SSSSPPPPPPPP",
        "    WWWWPPPPPPPP",
        "SSSSPPPPPPPP",
        "WWWWPPPPPPPP" } },
    { TICK, false, {
        "       YYYYYYYY",
        "    YYYWWWWWWWWYYY",
        "   YWWWWWWKKWWWWWWY",
        "  YWWWWWWWWWWWWWWWWY",
        " YWWKWWWWWWWWWWWWKWWY",
        " YWWWWWWWWWWWWWWWWWWY",
        "YWWWWWWWWWWWWWWWWWWWWY",
        "YWKWWWWWWWWWWWWWWWWKWY",
        "YWKWWWWWWWWWWWWWWWWKWY",
        "YWWWWWWWWWWWWWWWWWWWWY",
        " YWWWWWWWWWWWWWWWWWWY",
        " YWWKWWWWWWWWWWWWKWWY",
        "  YWWWWWWWWWWWWWWWWY",
        "   YWWWWWWKKWWWWWWY",
        "    YYYWWWWWWWWYYY",
        "       YYYYYYYY",
        "mmmmmmmmhhhhhh" } },
    { FLAP, false, {
        " OOOOO            OOOOO",
        "OOYYYOOO        OOOYYYOO",
        "OYYpYYYOO  KK  OOYYYpYYO",
        "OYpppYYYOO KK OOYYYpppYO",
        "OOYpYYYYYOOKKOOYYYYYpYOO",
        " OOYYYYYYYOKKOYYYYYYYOO",
        "  OOOYYYYYOKKOYYYYYOOO",
        "     OOOOOOKKOOOOOO",
        "    RRRRRROKKORRRRRR",
        "   RRpppRROKKORRpppRR",
        "   RppppRR KK RRppppR",
        "    RRRRR      RRRRR" } },
    { TURN, false, {
        "      YYYYYY",
        "    YYYYYYYYYY",
        "   YYYY    YYYY",
        "   YYY      YYYYYYYYYYYYYYYYYY",
        "   YYY      YYYYYYYYYYYYYYYYYY",
        "   YYYY    YYYY        OO  OO",
        "    YYYYYYYYYY         OO  OO",
        "      YYYYYY           OO  OO" } },
    { ROCK, false, {
        "             N",
        "        WWW  N",
        "      WWWWW  N pp",
        "     WWWWWW  N pppp",
        "    WWWWWWW  N pppppp",
        "   WWWWWWWW  N ppppppp",
        "  WWWWWWWWW  N pppppppp",
        " WWWWWWWWWW  N ppppppppp",
        "             N",
        "NNNNNNNNNNNNNNNNNNNNNNNNNN",
        " RRRRRRRRRRRRRRRRRRRRRRRR",
        "  NNNNYYNNNNYYNNNNYYNNN",
        "    NNNNNNNNNNNNNNNNN" } },
    { SCUTTLE, false, {
        "          SS",
        "    RRRRRRSSRRRR",
        "   RRRRRRRSSRRRRR",
        "  RRRRRRRRRRRRRRRR",
        " RRRRRRRRRRRRRRRRRR",
        "   WWWWWWWWWWWWWW",
        "   WWYYWWWWWWYYWW",
        "   WWYYWWNNWWYYWW",
        "   WWWWWWNNWWWWWW",
        "   WWWWWWNNWWWWWW",
        "     OO      OO",
        "     OO      OO",
        "     OO      OO",
        "    OOOO    OOOO" } },
    { FLOAT, false, {
        "          RR",
        "      PPPPRRPPPP",
        "   PPPPPpRRRRpPPPPP",
        "  PPPPPppRRRRppPPPPP",
        " PPPPPpppRRRRpppPPPPP",
        "PPPPPppppRRRRppppPPPPP",
        "PP  PP  PPSSPP  PP  PP",
        "          SS",
        "          SS",
        "          SS",
        "          SS",
        "          SS  SS",
        "          SSSSSS",
        "            SS" } },
    { FLOAT, false, {
        "         GGGGG",
        "      GGGGGGGGGGG",
        "    GGGpGGGGGGGGGGG",
        "   GGGGGGGGGpGGGGGGG",
        "  GGGGGgGGGGGGGGpGGGG",
        "  GpGGGGGggGGGGGGGGGG",
        "   GGGggGGGGGggGGGGG",
        "     GGG NNNNN GGG",
        "          NNN",
        "          NNN",
        "          NNN",
        "         NNNNN",
        "       NN N N NN",
        "      N  N   N  N" } },
    { ROCK, false, {
        "   NN          NN",
        "   NNNN      NNNN",
        "   NNNNNNNNNNNNNN",
        "  NNNNNNNNNNNNNNNN",
        "  NNGGKNNNNNNGGKNN",
        "  NNGGKNNNNNNGGKNN",
        " WWNNNNNNppNNNNNNWW",
        "  WWNNNNWWWWNNNNWW",
        "    NNNNWWWWNNNN       NN",
        "     NNNNNNNNNN         NN",
        "    NNNNNNNNNNNNN       NN",
        "   NNNNNWWWNNNNNNN     NN",
        "   NNNNNWWWNNNNNNNNNNNNN",
        "   NNNN     NNNNNNNNN" } },
    { TURN, false, {
        "NNNNNNNNNNNNNNNN",
        " CC          CC",
        " CCYYYYYYYYYYCC",
        "  CCYYYYYYYYCC",
        "   CCYYYYYYCC",
        "     CYYYYC",
        "      CYYC",
        "      CYYC",
        "     C YY C",
        "   CC  YY  CC",
        "  CC   YY   CC",
        " CC  YYYYYY  CC",
        " CCYYYYYYYYYYCC",
        "NNNNNNNNNNNNNNNN" } },
    { SCUTTLE, true, {
        " KK      KK      KK      KK",
        "K  K    K  K    K  K    K  K",
        "K   KK K    KKKK    K KK   K",
        "     KK   PPPPPPPP   KK",
        "   KKK  PPPPPPPPPPPP  KKK",
        " KK   PPPRRPPPPPPRRPPP   KK",
        "K    PPPPRRPPRRPPRRPPPP    K",
        "K KKKKPPPPPPPPPPPPPPPPKKKK K",
        " K    KPPPPPPPPPPPPPPK    K",
        "    KK  PPWWPPPPWWPP  KK",
        "   K      W      W      K",
        "  K                      K" } },
    { ROCK, true, {
        "          RRRRRRRR",
        "      RRRRWWWWWWWWRRRR",
        "   RRRWWWWWYYYYYYWWWWWRRR",
        "  RWWWWWWYYYOOOOYYYWWWWWWR",
        " RWWRWWWYYOOKKKKOOYYWWWRWWR",
        "RWWWWWWWYOOKKKWWKOOYWWWWWWWR",
        "RWWRWWWWYOOKKKKKKOOYWWWWRWWR",
        " RWWWWWWYYOOKKKKOOYYWWWWWWR",
        "  RWWWRWWYYYOOOOYYYWWRWWWR",
        "   RRRWWWWWYYYYYYWWWWWRRR",
        "      RRRRWWWWWWWWRRRR",
        "          RRRRRRRR" } },
    { FLOAT, true, {
        "        SSSSSSS",
        "     SSSSSSSSSSSSS SSSS",
        "   SSSSSSSSSSSSSSSSSSSSSS",
        "  SSSSSbSSSSSSSSSbSSSSSSSS",
        " SSSSSbbbSSSSSSbbbSSSSSSSS",
        "  bbbbbbbbbbbbbbbbbbbbbbb",
        "         YYYY      C",
        "   C    YYYY    C",
        "       YYYYYYY      C",
        "  C        YYY  C",
        "         YYY       C",
        "    C   YYY   C",
        "        Y" } },
    { SWIM, true, {
        "              SS",
        "             SSS",
        "            SSSS              SS",
        "       SSSSSSSSSSSSSS        SS",
        "   SSSSSSSSSSSSSSSSSSSSS    SSS",
        " SSSRRSSSSSbSbSbSSSSSSSSSSSSSS",
        "SSSSSSSSSSSbSbSbSSSSSSSSSSSSS",
        " SSSRRRRRSSSSSSSSSSSSSSS   SSS",
        "  WWRWRWRWSSSSWWWWWWW       SS",
        "    RWRWRWWWWWWWWW           S",
        "    WWWWWWWWSSS",
        "             SSS",
        "              SS" } },
};
#define NSHAPES ((int)(sizeof shapes / sizeof *shapes))

static struct { int n, w, h; int8_t x[BITS], y[BITS]; char ink[BITS]; } spots[NSHAPES];

static void learn_shapes(void)
{
    for (int i = 0; i < NSHAPES; i++) {
        spots[i].n = spots[i].w = spots[i].h = 0;
        for (int y = 0; y < 18 && shapes[i].row[y]; y++)
            for (int x = 0; shapes[i].row[y][x]; x++) {
                char ink = shapes[i].row[y][x];
                if (ink == ' ' || spots[i].n >= BITS)
                    continue;
                int n = spots[i].n++;
                spots[i].x[n] = (int8_t)x;
                spots[i].y[n] = (int8_t)y;
                spots[i].ink[n] = ink;
                if (ink != 'm' && ink != 'h') {
                    spots[i].w = x >= spots[i].w ? x + 1 : spots[i].w;
                    spots[i].h = y >= spots[i].h ? y + 1 : spots[i].h;
                }
            }
    }
}

uint32_t dream_ink(char ink)
{
    switch (ink) {
    case 'B': return 0x4c84dc;
    case 'b': return 0x3458a0;
    case 'C': return 0x96dcf4;
    case 'W': return 0xf0ecdc;
    case 'S': return 0x9aa2b8;
    case 'K': return 0x54487a;
    case 'R': return 0xe4504c;
    case 'O': return 0xf08c38;
    case 'Y': return 0xfcd460;
    case 'G': return 0x6cc864;
    case 'g': return 0x3c8c4c;
    case 'N': return 0xb47c4c;
    case 'P': return 0xa06cdc;
    case 'p': return 0xf49cc8;
    default: return 0xc03050;               /* the hands of the clock */
    }
}

static int new_shape(void)
{
    for (int tries = 0; ; tries++) {
        int  shape = rndi(NSHAPES);
        bool used = false, wanted = shapes[shape].nightmare == (rndf(0.35f, 1) < sleeper.heat);
        for (int i = 0; i < MAX_DREAMS; i++)
            used = used || sleeper.vision[i].shape == shape;
        if ((!used && wanted) || tries > 60)
            return shape;
    }
}

static void change(Vision *v)
{
    v->shape = new_shape();
    v->age = 0;
    v->life = rndf(16, 26);
    for (int k = 0; k < BITS; k++) {
        v->bit[k].wait = rndf(0, 1.6f);
        v->bit[k].vx += rndf(-9, 9);
        v->bit[k].vy += rndf(-9, 5);
    }
}

/* Where a speck belongs, from the middle of the vision. */
static bool place(const Vision *v, int k, float *x, float *y, char *ink)
{
    int   i = v->shape, n = spots[i].n, m = k % n;
    float t = sleeper.clock + (float)i;

    *ink = spots[i].ink[m];
    *x = (float)spots[i].x[m] - (float)(spots[i].w - 1) / 2;
    *y = (float)spots[i].y[m] - (float)(spots[i].h - 1) / 2;
    if (*ink == 'm' || *ink == 'h') {
        float turn = t * (*ink == 'm' ? 1.4f : 0.117f);
        float r = 0.95f * (float)(*ink == 'm' ? spots[i].x[m] : spots[i].x[m] - 8);
        *x = r * sinf(turn);
        *y = -r * cosf(turn);
        return true;
    }
    switch (shapes[i].move) {
    case SWIM: *y += (0.4f + 0.05f * (*x + 15)) * sinf(*x * 0.2f - t * 2.6f); break;
    case FLAP: *x *= 0.40f + 0.60f * fabsf(cosf(t * 1.3f)); *y += 0.7f * sinf(t * 2.6f); break;
    case TURN: *x *= 0.62f + 0.38f * cosf(t * 0.8f); break;
    case ROCK: {
        float a = 0.13f * sinf(t * 1.1f), u = *x, w = *y;
        *x = u * cosf(a) - w * sinf(a);
        *y = u * sinf(a) + w * cosf(a);
        break;
    }
    case SCUTTLE: {
        bool leg = *y > (float)spots[i].h / 2 - 4 || *ink == 'K';
        *y += leg ? 0.9f * sinf(t * 6 + (*x > 0 ? 3.14f : 0)) : 0.4f * sinf(t * 12);
        *x += 2 * sinf(t * 0.9f);
        break;
    }
    case FLOAT: *x += 1.6f * sinf(t * 0.7f); *y += 1.2f * sinf(t * 0.9f + *x * 0.05f); break;
    default: break;
    }
    return k < n;                       /* the others orbit as loose specks */
}

/* ---- The face ------------------------------------------------------------------ */

static float curve(const float (*p)[2], int n, float s)
{
    int i = 0;
    while (i < n - 2 && p[i + 1][0] < s)
        i++;
    float h = p[i + 1][0] - p[i][0], u = clampf((s - p[i][0]) / h, 0, 1);
    float before = i > 0 ? (p[i + 1][1] - p[i - 1][1]) / (p[i + 1][0] - p[i - 1][0]) : (p[1][1] - p[0][1]) / h;
    float after = i < n - 2 ? (p[i + 2][1] - p[i][1]) / (p[i + 2][0] - p[i][0]) : 0;
    float u2 = u * u, u3 = u2 * u;
    return (2 * u3 - 3 * u2 + 1) * p[i][1] + (u3 - 2 * u2 + u) * h * before
           + (3 * u2 - 2 * u3) * p[i + 1][1] + (u3 - u2) * h * after;
}

static const float front[][2] = {
    { 0, 0 }, { 0.02f, 0.13f }, { 0.08f, 0.26f }, { 0.18f, 0.36f }, { 0.30f, 0.415f }, { 0.39f, 0.43f }, { 0.455f, 0.40f },
    { 0.54f, 0.47f }, { 0.625f, 0.56f }, { 0.655f, 0.54f }, { 0.69f, 0.435f }, { 0.735f, 0.435f }, { 0.77f, 0.47f },
    { 0.805f, 0.43f }, { 0.84f, 0.46f }, { 0.88f, 0.405f }, { 0.94f, 0.43f }, { 0.99f, 0.39f }, { 1.04f, 0.27f },
    { 1.12f, 0.12f }, { 1.30f, 0.08f }, { 1.60f, 0.08f },
};
static const float plain[][2] = {       /* the same without nose and mouth */
    { 0, 0 }, { 0.02f, 0.13f }, { 0.08f, 0.26f }, { 0.18f, 0.36f }, { 0.30f, 0.415f }, { 0.45f, 0.43f }, { 0.70f, 0.43f },
    { 0.90f, 0.41f }, { 0.99f, 0.37f }, { 1.04f, 0.27f }, { 1.12f, 0.12f }, { 1.30f, 0.08f }, { 1.60f, 0.08f },
};
static const float back[][2] = {
    { 0, 0 }, { 0.02f, -0.13f }, { 0.08f, -0.26f }, { 0.20f, -0.38f }, { 0.36f, -0.42f }, { 0.55f, -0.38f }, { 0.72f, -0.29f },
    { 0.90f, -0.25f }, { 1.20f, -0.26f }, { 1.60f, -0.30f },
};
#define CURVE(c, s) curve(c, (int)(sizeof c / sizeof *c), s)

static float bump(float s, float t, float cs, float ct, float rs, float rt)
{
    float u = (s - cs) / rs, v = (t - ct) / rt, d = u * u + v * v;
    return d > 6 ? 0 : expf(-d);
}

static bool in_head(float s, float t)
{
    return s > 0 && s < 1.6f && t < CURVE(front, s) && t > CURVE(back, s);
}

static float depth(float s, float t)
{
    if (!in_head(s, t)) {
        float u = (s - 0.38f) / 0.80f, v = (t + 0.40f) / 0.20f, d = u * u * u * u + v * v;
        return d < 1 ? 0.14f * sqrtf(1 - d) + 0.012f * sinf(s * 40 + t * 25) * (1 - d) : -0.2f;
    }
    float up = CURVE(plain, s), down = CURVE(back, s), half = (up - down) / 2;
    float q = clampf((t - down) / half - 1, -1, 1);
    float z = 0.36f * powf(1 - 0.97f * q * q, 0.55f) * clampf(0.35f + 2.2f * s, 0, 1);
    float edge = clampf((CURVE(front, s) - t) / 0.13f, 0.02f, 1);
    z *= sqrtf(edge * (2 - edge));                      /* rounds off the profile */
    z -= 0.050f * bump(s, t, 0.475f, 0.305f, 0.050f, 0.075f);    /* eye socket, lid */
    z += 0.052f * bump(s, t, 0.485f, 0.285f, 0.030f, 0.050f);
    z += 0.030f * bump(s, t, 0.400f, 0.330f, 0.030f, 0.090f);    /* brow */
    z += 0.035f * bump(s, t, 0.600f, 0.170f, 0.110f, 0.100f);    /* cheek */
    z += 0.040f * bump(s, t, 0.655f, 0.415f, 0.028f, 0.035f);    /* side of the nose */
    z -= 0.045f * bump(s, t, 0.688f, 0.440f, 0.012f, 0.022f);
    z -= 0.030f * bump(s, t, 0.720f, 0.330f, 0.025f, 0.060f);
    z += 0.030f * bump(s, t, 0.772f, 0.400f, 0.018f, 0.050f);    /* lips */
    z += 0.030f * bump(s, t, 0.838f, 0.390f, 0.018f, 0.045f);
    z -= 0.050f * bump(s, t, 0.805f, 0.370f, 0.010f, 0.075f);
    z -= 0.030f * bump(s, t, 0.882f, 0.370f, 0.020f, 0.060f);
    z += 0.030f * bump(s, t, 0.940f, 0.340f, 0.045f, 0.060f);    /* chin */
    float u = (s - 0.54f) / 0.085f, v = (t + 0.06f) / 0.055f, r = sqrtf(u * u + v * v);     /* ear */
    z += 0.055f * expf(-14 * (r - 0.85f) * (r - 0.85f)) - (r < 0.7f ? 0.03f : 0);
    return z;
}

Relief dream_face(float s, float t, float detail)
{
    float  z = depth(s, t), e = 0.6f * detail;
    Relief r = { NOTHING, 0, 0, 1 };

    if (z < 0)
        return r;
    r.nx = (depth(s - e, t) - depth(s + e, t)) / (2 * e);
    r.ny = (depth(s, t + e) - depth(s, t - e)) / (2 * e);       /* screen direction: down */
    r.nx = clampf(r.nx, -3, 3);
    r.ny = clampf(r.ny, -3, 3);
    float len = sqrtf(r.nx * r.nx + r.ny * r.ny + 1);
    r.nx /= len, r.ny /= len, r.nz = 1 / len;

    if (!in_head(s, t)) {
        r.part = PILLOW;
        return r;
    }
    /* A plate from the forehead, around the ear, to the neck. */
    float line = s < 0.62f ? 0.24f - 0.10f * t + 0.75f * clampf(0.16f - t, 0, 0.55f) : 9;
    float seam = s - line;
    r.part = s > 0.62f ? SKIN : fabsf(seam) < 0.55f * detail ? SEAM : seam < 0 ? SKULL : SKIN;
    float lash = 0.522f - 1.6f * (t - 0.275f) * (t - 0.275f);
    if (t > 0.20f && t < 0.35f && fabsf(s - lash) < 0.6f * detail)
        r.part = LASHES;
    if (t > 0.33f && s > 0.75f && s < 0.862f)
        r.part = fabsf(s - 0.805f) < 0.5f * detail ? SEAM : LIPS;
    return r;
}

float dream_blanket(float s)
{
    if (s < 1.10f)
        return -9;
    float u = smooth(clampf((s - 1.10f) / 0.5f, 0, 1));
    return -0.30f + u * (0.52f + 0.035f * sleeper.breath) + 0.03f * sinf(s * 7) - 0.10f * clampf(s - 2, 0, 3);
}

float dream_circuit(float s, float t)
{
    float u = s - 0.50f, v = t + 0.04f, r = sqrtf(u * u + v * v) * 15, turn = atan2f(v, u) / 6.2832f + 0.5f;
    int   ring = cell(r), part = cell(turn * 14 + hash(ring, 3));
    if (r - (float)ring > 0.36f || hash(ring, part) < 0.22f)
        return 0;
    float at = turn * 3 + hash(ring, 9) - sleeper.clock * (0.10f + 0.5f * sleeper.heat) * (ring % 2 ? 1 : -1);
    float pulse = at - floorf(at);
    return 0.22f + 0.78f * pulse * pulse * pulse;
}

/* ---- Movement ------------------------------------------------------------------ */

static float to_and_fro(float t, float range)       /* at an even speed */
{
    t = fmodf(t, 2 * range);
    return t < range ? t : 2 * range - t;
}

void dream_init(float w, float h)
{
    bool first = sleeper.clock <= 0;

    learn_shapes();
    sleeper.w = w;
    sleeper.h = h;
    sleeper.size = clampf(h * 0.45f, 6, w * 0.45f);
    memset(sleeper.words, 0, sizeof sleeper.words);
    memset(sleeper.idea, 0, sizeof sleeper.idea);
    for (int i = 0; i < MAX_DREAMS; i++) {
        Vision *v = &sleeper.vision[i];
        if (first) {
            v->shape = -1;
            change(v);
        }
        for (int k = 0; k < BITS; k++)
            v->bit[k] = (Bit){ rndf(0, w), rndf(0, h * 0.6f), 0, 0, rndf(0, 2), 'P', false };
    }
}

static void move_visions(float full, float dt)
{
    float room = sleeper.h - 1.25f * sleeper.size;
    int   most = clampi((int)(sleeper.w * room / 760), 1, MAX_DREAMS);
    float t = sleeper.clock;

    sleeper.count = clampi((int)(0.6f + full * (float)most + 0.4f), 1, most);
    for (int i = 0; i < MAX_DREAMS; i++) {
        Vision *v = &sleeper.vision[i];
        float   n = (float)sleeper.count, pace = 1 + 0.6f * sleeper.heat;
        float   to_x = sleeper.w * ((float)i + 0.5f) / n + 0.07f * sleeper.w * sinf(t * 0.16f + (float)i * 0.8f);
        float   to_y = room * (n > 2 ? (i % 2 ? 0.70f : 0.30f) : 0.5f) + 0.13f * room * sinf(t * 0.23f + (float)i * 1.3f) + 1;
        to_x = clampf(to_x, 13, sleeper.w > 26 ? sleeper.w - 13 : 13);
        if (i >= sleeper.count)
            to_y = -30;                                 /* forgotten: drifts off */
        v->x += (to_x - v->x) * clampf(dt * 0.7f * pace, 0, 1);
        v->y += (to_y - v->y) * clampf(dt * 0.7f * pace, 0, 1);
        v->age += dt;
        if (v->age > v->life / pace)
            change(v);

        for (int k = 0; k < BITS; k++) {
            Bit  *b = &v->bit[k];
            float x, y, a = noise2(b->x * 0.09f, b->y * 0.09f + t * 0.35f, 7) * 12.6f;
            char  ink;
            bool  part = place(v, k, &x, &y, &ink);
            if (!part) {                                /* the loose ones circle around it */
                float r = 1.25f + 0.5f * hash(k, 2), turn = t * (0.35f + 0.3f * hash(k, 3)) + (float)k;
                x = (float)spots[v->shape].w * 0.5f * r * cosf(turn);
                y = (float)spots[v->shape].h * 0.55f * r * sinf(turn);
            }
            float shiver = 1.0f * sleeper.heat * sleeper.heat;
            x += v->x + shiver * (hash(k, (int)(t * 6)) - 0.5f);
            y += v->y + shiver * (hash(k + 500, (int)(t * 6)) - 0.5f);
            b->wait -= dt;
            float pull = b->wait > 0 ? 0 : 16, drag = b->wait > 0 ? 1.2f : 6.5f, flow = b->wait > 0 ? 34 : 0;
            b->vx += ((x - b->x) * pull + flow * cosf(a) - b->vx * drag) * dt;
            b->vy += ((y - b->y) * pull + flow * sinf(a) - b->vy * drag) * dt;
            b->x += b->vx * dt;
            b->y += b->vy * dt;
            b->home = part && b->wait <= 0 && fabsf(x - b->x) + fabsf(y - b->y) < 2.4f;
            if (b->wait <= 0)
                b->ink = ink;
        }
    }
}

static void say(const char *text)
{
    for (int i = 0; i < MAX_WORDS; i++)
        if (!sleeper.words[i].alive) {
            sleeper.words[i] = (Words){ text, sleeper.head_x + 0.84f * sleeper.size, sleeper.head_y - 0.52f * sleeper.size, 0, true };
            return;
        }
}

static void mumble(float level, float dt)
{
    static const char *const said[] = {
        "not the stairs again", "it was a whale", "who moved the sea", "mm... no", "the clock is late", "seven... no, blue",
        "is it Tuesday", "tell the owl", "where are my wings", "I had the key", "too many doors", "yes, captain", "mmhm",
        "it can talk?", "don't wake the house", "the moon called", "just one more tea", "left at the lighthouse", "...cheese",
        "I can explain", "hold my umbrella", "it's only a dream", "ask the cat", "no, the other fish",
    };
    static const char *const calm[] = { "z", "Z", "z" };

    for (int i = 0; i < MAX_WORDS; i++) {
        Words *w = &sleeper.words[i];
        w->age += dt;
        w->y -= 2.6f * dt;
        w->x += (1.2f + 0.8f * sinf(w->age * 1.3f + (float)i)) * dt;
        w->alive = w->alive && w->age < 7 && w->y > 0;
    }
    if (level > 0 && (word_due -= dt) <= 0) {
        word_due = lerpf(10, 1.0f, sqrtf(level)) * rndf(0.7f, 1.4f);
        say(said[rndi(sizeof said / sizeof *said)]);
    }
    if ((snore_due -= dt) <= 0) {
        snore_due = lerpf(2.4f, 1.3f, sleeper.heat);
        if (sleeper.breath < 0)
            say(calm[rndi(3)]);
    }
}

static void get_ideas(float level, float dt)
{
    for (int i = 0; i < MAX_IDEAS; i++) {
        Idea   *d = &sleeper.idea[i];
        if (!d->alive)
            continue;
        Vision *v = &sleeper.vision[d->to % sleeper.count];
        float   dx = v->x - d->x, dy = v->y - d->y, far = sqrtf(dx * dx + dy * dy) + 0.01f;
        d->vx += (dx / far * 34 - d->vx) * clampf(2.5f * dt, 0, 1);
        d->vy += (dy / far * 34 - d->vy) * clampf(2.5f * dt, 0, 1);
        d->x += d->vx * dt;
        d->y += d->vy * dt;
        if (far < 5) {
            d->alive = false;
            if (v->age > lerpf(9, 3.5f, level))
                change(v);
        }
    }
    if (level <= 0 || (idea_due -= dt) > 0)
        return;
    idea_due = lerpf(6, 0.25f, sqrtf(level)) * rndf(0.6f, 1.4f);
    for (int i = 0; i < MAX_IDEAS; i++)
        if (!sleeper.idea[i].alive) {
            bool left = rndi(2);
            sleeper.idea[i] = (Idea){ left ? -2 : sleeper.w + 2, rndf(0, sleeper.h * 0.5f), left ? 20 : -20, rndf(-25, 25), rndi(MAX_DREAMS), true };
            return;
        }
}

void dream_step(const Stats *s, float dt)
{
    while (dt > 0) {                    /* small steps, also at one frame per second */
        float d = dt < 0.07f ? dt : 0.07f;
        dt -= 0.07f;
        sleeper.clock += d;
        sleeper.heat += (s->heat - sleeper.heat) * clampf(d, 0, 1);

        float t = sleeper.clock, toss = 1.2f * sleeper.heat * sleeper.heat * sinf(t * 2.3f);
        sleeper.breath = sinf(t * 1.5f);
        sleeper.head_x = sleeper.w * 0.10f + to_and_fro(t * 0.62f, 0.12f * sleeper.w + 2) + toss;
        sleeper.head_y = sleeper.h - 0.62f * sleeper.size + to_and_fro(t * 0.24f, 5) - 1.5f + 0.4f * sleeper.breath;

        /* Slow rolling under the lids; quick jumps when the disk is busy. */
        if ((look_due -= d) <= 0) {
            look_due = lerpf(2.5f, 0.12f, sqrtf(s->disk)) * rndf(0.7f, 1.3f);
            look_to = rndf(-1, 1);
        }
        sleeper.eye += (look_to - sleeper.eye) * clampf(d * lerpf(1.5f, 22, s->disk), 0, 1);
        sleeper.rem += (s->disk - sleeper.rem) * clampf(2 * d, 0, 1);

        move_visions(s->full, d);
        mumble(s->up, d);
        get_ideas(s->down, d);
    }
}
