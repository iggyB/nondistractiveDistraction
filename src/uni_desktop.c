/* Unicode desktop. See desktop.h for what drives it. */
#include "desktop.h"
#include "gfx.h"
#include "noise.h"

static const Skin skin = {
    .fine = true,
    .glyph = {
        [BLANK] = ' ',
        [LETTER] = 0x2336, 0x233d, 0x233f, 0x2340, 0x2342, 0x2349, 0x234a, 0x234b, 0x234e, 0x2351,      /* APL signs */
                   0x2352, 0x2355, 0x2356, 0x2359, 0x235a, 0x235b, 0x235c, 0x235d, 0x235f, 0x2361,
                   0x2362, 0x2363, 0x2364, 0x2365, 0x2366, 0x2367, 0x2368, 0x2369, 0x236a, 0x236b,
                   0x236d, 0x2371, 0x2372, 0x2374, 0x2375, 0x2377, 0x2378, 0x2379, 0x237a, 0x2207,
        [DIGIT] = 0x22a2, 0x22a3, 0x22a4, 0x22a5, 0x228f, 0x2290, 0x2293, 0x2294, 0x22c4, 0x2016,
        [OPERATOR] = 0x27e8, 0x27e9, 0x27e6, 0x27e7, 0x2236, 0x2254, 0x2033, 0x2215, 0x00b7, 0x2248, 0x2295, 0x2297,
        [BULLET] = 0x25cf, [ELBOW] = 0x2514, [CHECK] = 0x2713, [CROSS] = 0x2717, [PROMPT] = 0x276f, [PLUS] = '+', [MINUS] = 0x2212,
        [FULL] = 0x2588, [SHADE] = 0x2591, [BOX_ON] = 0x25a3, [BOX_OFF] = 0x25a1, [WALL_V] = 0x2502, [WALL_H] = 0x2500,
        [CORNER_1] = 0x256d, [CORNER_2] = 0x256e, [CORNER_3] = 0x2570, [CORNER_4] = 0x256f, [ARROW_IN] = 0x2190, [ARROW_OUT] = 0x2192,
        [TRIANGLE] = 0x25b8, [EYE] = 0x25c9, [FOOT] = 0x2580, [HORN_1] = 0x2572, [HORN_2] = 0x2571,
    },
    .bar = { 0x2581, 0x2582, 0x2583, 0x2584, 0x2585, 0x2586, 0x2587, 0x2588 },
    .spinner = { 0x00b7, 0x2722, 0x2736, 0x273b, 0x273d, 0x273b },
    .pointer = 0x25e4,
};

static Rgb  *paper;                 /* the wallpaper, refreshed now and then */
static float paper_due;

static void uni_desktop_init(int w, int h, const Stats *s)
{
    gfx_init(w, h);
    FREE(paper);
    desktop_init(w, h, s);
}

static void draw_wallpaper(float dt)
{
    float t = desktop.clock;

    if (paper && (paper_due -= dt) > 0) {
        gfx_load(paper);
        return;
    }
    paper_due = 0.4f;
    for (int y = 0; y < gfx.h; y++)
        for (int x = 0; x < gfx.w; x++) {
            float u = (float)x / (float)gfx.w, v = (float)y / (float)gfx.h;
            float n = noise2((float)x * 0.018f + t * 0.12f, (float)y * 0.04f - t * 0.05f, 3), m = noise2((float)x * 0.03f - t * 0.10f, (float)y * 0.06f, 9);
            float fold = fabsf(sinf(6 * (u + v) + 5 * n + t * 0.10f));
            Rgb   c = mix(mix(RGB(24, 16, 62), RGB(16, 66, 104), clampf(v + n - 0.4f, 0, 1)), RGB(170, 52, 120), clampf(m * 1.7f - 0.75f, 0, 0.8f));
            c = mix(c, RGB(250, 150, 110), fold > 0.94f ? 0.35f : 0);
            gfx.px[y * gfx.w + x] = c;
        }
    gfx_save(&paper);
}

static void uni_desktop_frame(Canvas *c, const Stats *s, float dt)
{
    desktop_step(s, dt);
    draw_wallpaper(dt);
    gfx_present(c);
    desktop_draw(c, s, &skin);
}

static void uni_desktop_release(void)
{
    FREE(paper);
    gfx_release();
}

const Theme uni_desktop = { 15, uni_desktop_init, uni_desktop_frame, uni_desktop_release };
