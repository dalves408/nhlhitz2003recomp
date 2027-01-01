/* extras_table.c -- the EXTRAS options and their words: the game (extras.c) and config.exe. */
#include "extras.h"

const ExOption nhl_ex_option[EX_COUNT] = {
    { "skip_intros",  "Skip intro movies",     2, { "Off", "On" }, "Goes past the company movies and the opening movie. Used the next time the game starts." },
    { "reflections",  "Ice reflections",       3, { "Game's own", "Stronger", "Mirror" }, "How clearly the players, the boards and the lights show in the ice." },
    { "ice_spray",    "Ice spray",             3, { "Normal", "More", "A lot" }, "How far the snow flies when skates dig in." },
    { "hide_bench",   "Players on the bench",  2, { "Shown", "Hidden" }, "Hidden leaves the benches empty, which is less work for a slow PC." },
    { "big_heads",    "Big heads",             3, { "Game's own", "Big", "Huge" }, "Every player, both teams." },
    { "turbo",        "Unlimited turbo",       2, { "Off", "On" }, "Turbo never runs out, for every controller." },
    { "bulldozer",    "Bulldozer puck",        2, { "Off", "On" }, "The puck knocks over whoever it hits." },
    { "fights",       "Fights",                3, { "Game's own", "None", "Up to 10 a game" }, "How many fights one game may have." },
    { "puck_size",    "Puck size",             4, { "Game's own", "Large", "Extra large", "Giant" }, "How big the puck looks." },
    { "puck_effect",  "Puck trail",            5, { "Game's own", "Style 1", "Style 2", "Style 3", "Style 4" }, "What the puck leaves behind it." },
    { "puck_glow",    "Puck glow",             5, { "Game's own", "Style 1", "Style 2", "Style 3", "Style 4" }, "The glow that helps you find the puck." },
    { "puck_shadow",  "Puck shadow",           3, { "Game's own", "Off", "On" }, "The puck's shadow on the ice." },
    { "empty_stands", "Crowd",                 2, { "Game's own", "Empty stands" }, "Play with nobody in the seats." },
};
