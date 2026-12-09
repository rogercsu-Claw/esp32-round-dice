#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { SCREEN = 240, MAX_PLAYERS = 8, CHARGE_MS = 1500 };
typedef enum { SETUP, READY, CHARGING, ROLLING, RESULT, SUMMARY } Phase;

typedef struct {
    Phase phase;
    unsigned players, player, results[MAX_PLAYERS], face;
    unsigned roll_ms, power_ms;
    uint32_t since;
    bool touching;
    unsigned button;
} Game;

void game_init(Game *game);
void game_input(Game *game, bool down, int x, int y, uint32_t now,
                uint32_t (*random_word)(void));
void game_tick(Game *game, uint32_t now);
void draw_screen(uint16_t *pixels, const Game *game, uint32_t now);
