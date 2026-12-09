#include "game.h"

#include <math.h>
#include <stddef.h>

#include "labels.h"

#define RGB(r,g,b) ((uint16_t)((((r) & 248) << 8) | (((g) & 252) << 3) | ((b) >> 3)))
#define PI 3.14159265f

static const uint16_t black = RGB(4, 10, 14);
static const uint16_t surface = RGB(11, 25, 32);
static const uint16_t line = RGB(27, 57, 66);
static const uint16_t white = RGB(248, 248, 229);
static const uint16_t light = RGB(168, 203, 204);
static const uint16_t mint = RGB(79, 249, 196);
static const uint16_t amber = RGB(255, 193, 83);
static const uint16_t ink = RGB(8, 32, 38);
static const uint16_t ivory = RGB(255, 237, 192);

typedef struct { uint16_t *pixels; } Canvas;

static void pixel(Canvas c, int x, int y, uint16_t color)
{
    if ((unsigned)x < SCREEN && (unsigned)y < SCREEN) c.pixels[y * SCREEN + x] = color;
}

static void rect(Canvas c, int x, int y, int w, int h, uint16_t color)
{
    for (int i = 0; i < h; ++i)
        for (int j = 0; j < w; ++j) pixel(c, x + j, y + i, color);
}

static void disk(Canvas c, int x, int y, int r, uint16_t color)
{
    for (int j = -r; j <= r; ++j)
        for (int i = -r; i <= r; ++i)
            if (i * i + j * j <= r * r) pixel(c, x + i, y + j, color);
}

static void pill(Canvas c, int x, int y, int w, int h, uint16_t color)
{
    int radius = h / 2;
    rect(c, x + radius, y, w - 2 * radius, h + 1, color);
    disk(c, x + radius, y + radius, radius, color);
    disk(c, x + w - radius - 1, y + radius, radius, color);
}

static uint16_t blend(uint16_t bg, uint16_t fg, unsigned a)
{
    unsigned b = 255 - a;
    unsigned red = ((bg >> 11) * b + (fg >> 11) * a + 127) / 255;
    unsigned green = (((bg >> 5) & 63) * b + ((fg >> 5) & 63) * a + 127) / 255;
    unsigned blue = ((bg & 31) * b + (fg & 31) * a + 127) / 255;
    return (uint16_t)((red << 11) | (green << 5) | blue);
}

static void label(Canvas c, int cx, int cy, Label text, uint16_t color)
{
    for (int y = 0; y < text.height; ++y) {
        for (int x = 0; x < text.width; ++x) {
            unsigned a = text.alpha[y * text.width + x];
            if (!a) continue;
            int px = cx - text.width / 2 + x;
            int py = cy - text.height / 2 + y;
            if ((unsigned)px < SCREEN && (unsigned)py < SCREEN) {
                uint16_t *dst = &c.pixels[py * SCREEN + px];
                *dst = a == 255 ? color : blend(*dst, color, a);
            }
        }
    }
}

static const uint8_t numerals[][5] = {
    {7,5,5,5,7}, {2,6,2,2,7}, {7,1,7,4,7}, {7,1,7,1,7}, {5,5,7,1,1},
    {7,4,7,1,7}, {7,4,7,5,7}, {7,1,1,1,1}, {7,5,7,5,7}, {7,5,7,1,7},
};

static void digit(Canvas c, int cx, int cy, unsigned value, int size, uint16_t color)
{
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 3; ++x)
            if (numerals[value][y] & (4 >> x))
                rect(c, cx + x * size - 3 * size / 2,
                     cy + y * size - 5 * size / 2, size, size, color);
}

static void ring(Canvas c, float power, uint16_t highlight)
{
    for (int i = 0; i < 64; ++i) {
        float angle = 2 * PI * i / 64 - PI / 2;
        int x = 120 + (int)lroundf(110 * cosf(angle));
        int y = 120 + (int)lroundf(110 * sinf(angle));
        bool active = i < (int)(power * 64);
        disk(c, x, y, i % 8 == 0 || active ? 2 : 1, active ? highlight : line);
    }
}

static void button(Canvas c, int x, int cy, int width, Label text, uint16_t fill, uint16_t fg)
{
    pill(c, x, cy - 16, width, 32, fill);
    label(c, x + width / 2, cy, text, fg);
}

static void die(Canvas c, int cx, int cy, int size, float angle, float squeeze,
                unsigned face, uint16_t color)
{
    int area = size * 3 / 4 + 5;
    float co = cosf(angle), si = sinf(angle);
    int half = size / 2;
    int inner = half - 8;
    int cos_u = (int)lroundf(co * 256 / squeeze);
    int sin_u = (int)lroundf(si * 256 / squeeze);
    int cos_v = (int)lroundf(co * 256);
    int sin_v = (int)lroundf(si * 256);
    // Offset face first to give the die a visible edge while it spins.
    for (int y = -area; y <= area + 5; ++y) {
        for (int x = -area; x <= area; ++x) {
            int u = (cos_u * x + sin_u * (y - 5)) >> 8;
            int v = (cos_v * (y - 5) - sin_v * x) >> 8;
            int dx = (u < 0 ? -u : u) - inner;
            int dy = (v < 0 ? -v : v) - inner;
            if (dx < 0) dx = 0;
            if (dy < 0) dy = 0;
            if (dx * dx + dy * dy <= 64) pixel(c, cx + x, cy + y, RGB(108, 77, 49));
        }
    }
    for (int y = -area; y <= area; ++y) {
        for (int x = -area; x <= area; ++x) {
            int u = (cos_u * x + sin_u * y) >> 8;
            int v = (cos_v * y - sin_v * x) >> 8;
            int dx = (u < 0 ? -u : u) - inner;
            int dy = (v < 0 ? -v : v) - inner;
            if (dx < 0) dx = 0;
            if (dy < 0) dy = 0;
            if (dx * dx + dy * dy > 64) continue;
            pixel(c, cx + x, cy + y, v < -half + 3 ? white : color);
        }
    }

    static const uint16_t masks[7] = {0, 0x010, 0x101, 0x111, 0x145, 0x155, 0x16d};
    unsigned mask = masks[face];
    for (int i = 0; i < 9; ++i) {
        if (!(mask & (1u << i))) continue;
        float x = (i % 3 - 1) * size * 0.258f * squeeze;
        float y = (i / 3 - 1) * size * 0.258f;
        int px = cx + (int)lroundf(co * x - si * y);
        int py = cy + (int)lroundf(si * x + co * y);
        disk(c, px, py + 1, size / 11, RGB(127, 95, 65));
        disk(c, px, py, size / 11, ink);
    }
}

static void setup_screen(Canvas c, const Game *g)
{
    label(c, 120, 55, l_title, white);
    label(c, 120, 80, l_players, light);
    pill(c, 50, 100, 39, 36, surface);
    pill(c, 151, 100, 39, 36, surface);
    rect(c, 62, 117, 15, 3, g->players == 2 ? line : mint);
    rect(c, 162, 117, 15, 3, g->players == MAX_PLAYERS ? line : mint);
    rect(c, 168, 111, 3, 15, g->players == MAX_PLAYERS ? line : mint);
    digit(c, 120, 118, g->players, 8, white);
    button(c, 61, 179, 118, l_start, mint, ink);
}

static void progress(Canvas c, const Game *g)
{
    label(c, 111, 44, l_player, light);
    digit(c, 140, 44, g->player + 1, 3, white);
    int left = 120 - (int)(g->players - 1) * 5;
    for (unsigned i = 0; i < g->players; ++i)
        disk(c, left + (int)i * 10, 61, i == g->player ? 3 : 2,
             i == g->player ? amber : i < g->player ? mint : line);
}

static void summary(Canvas c, const Game *g)
{
    label(c, 120, 51, l_results, white);
    for (unsigned i = 0; i < g->players; ++i) {
        int x = i % 2 ? 124 : 59;
        int y = 73 + (i / 2) * 22;
        pill(c, x, y, 57, 17, surface);
        digit(c, x + 13, y + 9, i + 1, 2, light);
        rect(c, x + 26, y + 5, 1, 8, line);
        digit(c, x + 42, y + 9, g->results[i], 3, mint);
    }
    button(c, 53, 183, 66, l_settings, surface, white);
    button(c, 125, 183, 63, l_again, mint, ink);
}

void draw_screen(uint16_t *pixels, const Game *g, uint32_t now)
{
    Canvas c = {pixels};
    rect(c, 0, 0, SCREEN, SCREEN, black);
    disk(c, 120, 120, 104, surface);
    disk(c, 120, 120, 103, black);

    float power = 0.0f;
    uint32_t elapsed = now - g->since;
    if (g->phase == CHARGING) power = fminf(1.0f, (float)elapsed / CHARGE_MS);
    if (g->phase == ROLLING) power = 1.0f - fminf(1.0f, (float)elapsed / g->roll_ms);
    if (g->phase == RESULT || g->phase == SUMMARY) power = 1.0f;
    ring(c, power, g->phase == CHARGING || g->phase == ROLLING ? amber : mint);

    if (g->phase == SETUP) { setup_screen(c, g); return; }
    if (g->phase == SUMMARY) { summary(c, g); return; }

    progress(c, g);
    if (g->phase == READY) {
        die(c, 120, 111, 58, -0.16f, 1, 5, ivory);
        label(c, 120, 180, l_hold, mint);
    } else if (g->phase == CHARGING) {
        die(c, 120, 111, 58 + (int)(8 * power), -0.16f + 0.25f * power, 1, 5, ivory);
        label(c, 120, 180, l_release, amber);
    } else if (g->phase == ROLLING) {
        float progress_ratio = 1 - power;
        float eased = 1 - power * power * power;
        unsigned revolutions = 1 + (2 * g->power_ms + CHARGE_MS / 2) / CHARGE_MS;
        float angle = 2 * PI * revolutions * eased;
        float squeeze = 0.68f + 0.32f * fabsf(cosf(angle));
        int height = (int)(sinf(PI * progress_ratio) * 16);
        unsigned face = power < 0.23f ? g->face
                                     : 1 + ((unsigned)(eased * 24) + g->face) % 6;
        die(c, 120 + (int)(sinf(angle) * 10 * power), 111 - height, 57,
            angle, squeeze, face, ivory);
        label(c, 120, 180, l_rolling, light);
    } else {
        die(c, 120, 110, 66, 0, 1, g->face, ivory);
        button(c, 60, 183, 120, g->player + 1 == g->players ? l_show : l_next, mint, ink);
    }
}
