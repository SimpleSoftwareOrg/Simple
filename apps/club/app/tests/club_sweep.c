#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/tests/club_sweep.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"

enum { CLUB_SWEEP_FRONT_NUMBER = CLUB_FRONT + 1 };

const club_sim_range club_sweep_fresh[CLUB_SWEEP_FRESH_CASES] = {
    {1, 8}, {9, 16}, {17, 24}, {25, 32}, {33, 40}, {41, 48}, {49, 56}, {57, 64},
    {65, 72}, {73, 80}, {81, 88}, {89, 96}, {97, 104}, {105, 112}, {113, 120}, {121, 128},
    {129, 136}, {137, 144}, {145, 152}, {153, 160}, {161, 168}, {169, 176}, {177, 184}, {185, 192},
    {193, 200}, {201, 208}, {209, 216}, {217, 224}, {225, 232}, {233, 240}, {241, 248}, {249, 256},
    {257, 264}, {265, 272}, {273, 280}, {281, 288}, {289, 296}, {297, 304}, {305, 312}, {313, 320},
    {321, 328}, {329, 336}, {337, 344}, {345, 352}, {353, 360}, {361, 368}, {369, 376}, {377, 384},
    {385, 392}, {393, 400}, {401, 408}, {409, 416}, {417, 424}, {425, 432}, {433, 440},
};

const club_sim_range club_sweep_restart[CLUB_SWEEP_RESTART_CASES] = {
    {1, 8}, {9, 16}, {17, 24}, {25, 32}, {33, 40}, {41, 48}, {49, 56},
};

void club_sweep(ctest_t *test, bool restart, club_sim_range range) {
    uint64_t points = club_sim_clean_points(restart);
    CHECK(test, points >= CLUB_SWEEP_LEAST_POINTS);
    for (uint64_t point = range.first; point <= range.last && point <= points; point++) {
        CHECK(test, club_sim_until(restart, point));
        CHECK_EQ_U64(test, club_sim_crash_left(CLUB_SWEEP_FRONT_NUMBER, MCP_OUTCALL_REQUEST), CLUB_SIM_SOUND);
    }
}
