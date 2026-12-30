#include <string.h>

#include "tools/landtrial/landtrial.h"

enum { HOUR_S = 3600, SLOTS = 8 };

static bool try_rule(landtrial_room *room, const landtrial_request *request, uint32_t index, uint32_t ends_s) {
    if (!landworld_start(&room->world, &room->plan)) return false;
    if (index == LANDTRIAL_ORDER) {
        room->setup = (landsim_setup){.blame = request->blame, .next_build = landrule_next_build, .may_land = landrule_may_land,
                                      .log = room->log, .capacity = LANDTRIAL_RECORDS, .machine_slots = SLOTS, .ends_s = ends_s};
        return landsim_run(&room->sim, &room->world, &room->setup, &room->score);
    }
    room->rule = (landplain_rule){.batch_most = index / 2u == 0 ? 1u : LANDPLAIN_BATCH, .machine_slots = SLOTS, .ends_s = ends_s,
                                  .repeats_elsewhere = index % 2u != 0};
    return landplain_run(&room->plain, &room->world, &room->rule, &room->score);
}

bool landtrial_run_case(landtrial_room *room, const landtrial_request *request, const landtrial_case *tried) {
    memset(room->rules, 0, sizeof room->rules);
    for (uint32_t index = 0; index < request->seeds; index++) {
        landtrial_world(&room->config, tried, request->first_seed + index);
        if (!landworld_invent(&room->plan, &room->config)) return false;
        for (uint32_t rule = 0; rule < LANDTRIAL_RULES; rule++) {
            if (!try_rule(room, request, rule, tried->ends_hours * HOUR_S)) return false;
            landtrial_add(&room->rules[rule], room);
        }
    }
    return true;
}
