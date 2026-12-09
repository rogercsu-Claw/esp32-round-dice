#include "game.h"
#include <assert.h>
#include <stdio.h>

static uint32_t random_next;
static uint32_t next_word(void) { return random_next++; }

static void tap(Game *g, int x, int y, unsigned now)
{
    game_input(g, true, x, y, now, next_word);
    game_input(g, false, x, y, now + 65, next_word);
}

static void snapshot(const Game *g, unsigned now, const char *path)
{
    static uint16_t pixels[SCREEN * SCREEN];
    draw_screen(pixels, g, now);
    FILE *out = fopen(path, "wb");
    assert(out);
    assert(fwrite(pixels, sizeof(pixels), 1, out) == 1);
    assert(fclose(out) == 0);
}

int main(void)
{
    Game g;
    game_init(&g);
    assert(g.phase == SETUP && g.players == 4);
    for (int i = 0; i < 8; ++i) tap(&g, 70, 115, i * 70);
    assert(g.players == 2);
    for (int i = 0; i < 9; ++i) tap(&g, 170, 115, 600 + i * 70);
    assert(g.players == 8);
    snapshot(&g, 1300, "setup.rgb565");
    tap(&g, 120, 180, 1400);
    assert(g.phase == READY && g.player == 0);
    tap(&g, 120, 110, 1500);
    assert(g.phase == READY && random_next == 0);
    tap(&g, 120, 183, 1600);
    assert(g.phase == READY && random_next == 0);

    for (unsigned i = 0; i < g.players; ++i) {
        unsigned now = 2000 + 5500 * i;
        game_input(&g, true, 120, 110, now, next_word);
        assert(g.phase == CHARGING);
        if (!i) snapshot(&g, now + 950, "charge.rgb565");
        random_next = i ? 6 + i : 0;
        game_input(&g, false, 120, 110, now + 2000, next_word);
        assert(g.phase == ROLLING && g.power_ms == CHARGE_MS);
        assert(g.face == (i ? 1 + i % 6 : 5));
        if (!i) snapshot(&g, now + 2360, "roll.rgb565");
        tap(&g, 120, 183, now + 2040);
        assert(g.phase == ROLLING && g.results[i] == 0);
        game_tick(&g, now + 2000 + g.roll_ms);
        assert(g.phase == RESULT && g.results[i] == g.face);
        if (!i) snapshot(&g, now + 3500, "result.rgb565");

        if (i + 1 < g.players) {
            tap(&g, 120, 183, now + 3550);
            assert(g.phase == READY && g.player == i + 1);
        } else {
            game_tick(&g, now + 2000 + g.roll_ms + 1500);
            assert(g.phase == SUMMARY && g.player == i);
        }
    }
    snapshot(&g, 42000, "summary.rgb565");
    for (unsigned i = 0; i < 8; ++i) assert(g.results[i] >= 1 && g.results[i] <= 6);
    tap(&g, 152, 183, 43000);
    assert(g.phase == READY && g.player == 0 && g.players == 8);
    for (unsigned i = 0; i < 8; ++i) assert(!g.results[i]);
    puts("Round flow, player bounds, tap guard, random range, and replay passed.");
    return 0;
}
