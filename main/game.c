#include "game.h"

enum { NONE, LESS, MORE, START, DICE, NEXT, AGAIN, SETTINGS };

static bool hit(int x, int y, int left, int top, int right, int bottom)
{
    return x >= left && x < right && y >= top && y < bottom;
}

static unsigned target(const Game *g, int x, int y)
{
    if (g->phase == SETUP) {
        if (hit(x, y, 39, 93, 94, 144)) return LESS;
        if (hit(x, y, 146, 93, 201, 144)) return MORE;
        if (hit(x, y, 61, 158, 179, 204)) return START;
    }
    if (g->phase == READY && hit(x, y, 50, 68, 190, 157)) return DICE;
    if (g->phase == RESULT && hit(x, y, 57, 162, 183, 204)) return NEXT;
    if (g->phase == SUMMARY) {
        if (hit(x, y, 52, 166, 122, 211)) return SETTINGS;
        if (hit(x, y, 124, 166, 190, 211)) return AGAIN;
    }
    return NONE;
}

static void change(Game *g, Phase phase, uint32_t now)
{
    g->phase = phase;
    g->since = now;
}

void game_init(Game *g)
{
    *g = (Game){.phase = SETUP, .players = 4};
}

static void begin_round(Game *g, uint32_t now)
{
    for (unsigned i = 0; i < MAX_PLAYERS; ++i) g->results[i] = 0;
    g->player = 0;
    g->face = 0;
    change(g, READY, now);
}

static unsigned roll_die(uint32_t (*random_word)(void))
{
    uint32_t word;
    do { word = random_word(); } while (word < 4u);
    return 1u + word % 6u;
}

void game_input(Game *g, bool down, int x, int y, uint32_t now,
                uint32_t (*random_word)(void))
{
    if (down == g->touching) return;
    g->touching = down;
    if (down) {
        g->button = target(g, x, y);
        if (g->button == DICE) change(g, CHARGING, now);
        return;
    }

    if (g->phase == CHARGING) {
        unsigned held = now - g->since;
        if (held < 90) {
            change(g, READY, now);
        } else {
            g->power_ms = held > CHARGE_MS ? CHARGE_MS : held;
            g->roll_ms = 820 + g->power_ms * 520 / CHARGE_MS;
            g->face = roll_die(random_word);
            change(g, ROLLING, now);
        }
    } else if (g->button && g->button == target(g, x, y)) {
        switch (g->button) {
        case LESS: if (g->players > 2) --g->players; break;
        case MORE: if (g->players < MAX_PLAYERS) ++g->players; break;
        case START: case AGAIN: begin_round(g, now); break;
        case SETTINGS: change(g, SETUP, now); break;
        case NEXT:
            if (g->player + 1 == g->players) change(g, SUMMARY, now);
            else { ++g->player; change(g, READY, now); }
            break;
        default: break;
        }
    }
    g->button = NONE;
}

void game_tick(Game *g, uint32_t now)
{
    if (g->phase == ROLLING && now - g->since >= g->roll_ms) {
        g->results[g->player] = g->face;
        change(g, RESULT, now);
    }
    if (g->phase == RESULT && g->player + 1 == g->players && now - g->since >= 1500) {
        g->button = NONE;
        change(g, SUMMARY, now);
    }
}
