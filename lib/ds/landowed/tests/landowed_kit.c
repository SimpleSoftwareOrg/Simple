#include "lib/ds/landowed/tests/landowed_kit.h"

#include <stdint.h>

landowed_rc landowed_kit_name(landowed *table, landowed_change change, uint64_t first_folder, uint32_t count) {
    static uint64_t folders[LANDOWED_FOLDERS + 1];
    landowed_fact fact = {.kind = LANDOWED_BREAKS_NAMED, .change = change, .folders = folders, .folder_count = count};
    for (uint32_t index = 0; index <= LANDOWED_FOLDERS; index++) folders[index] = first_folder + index;
    return landowed_apply(table, &fact);
}

landowed_rc landowed_kit_agree(landowed *table, landowed_change change) {
    return landowed_apply(table, &(landowed_fact){.kind = LANDOWED_BREAKS_AGREED, .change = change});
}

landowed_rc landowed_kit_gone(landowed *table, uint32_t change) {
    return landowed_apply(table, &(landowed_fact){.kind = LANDOWED_OFFER_GONE, .change = {.change = change}});
}

landowed_rc landowed_kit_land(landowed *table, uint32_t landing, const landowed_build *build) {
    landowed_fact fact = {.kind = LANDOWED_LANDED, .landing = landing, .time_s = LANDOWED_KIT_TIME + landing, .build = *build};
    return landowed_apply(table, &fact);
}

landowed_rc landowed_kit_land_one(landowed *table, uint32_t landing, landowed_change change, landowed_red red) {
    landowed_build build = {.changes = &change, .reds = &red, .change_count = 1, .red_count = 1};
    return landowed_kit_land(table, landing, &build);
}

landowed_rc landowed_kit_break(landowed *table, uint32_t landing, landowed_change change, landowed_red red) {
    landowed_rc answer = landowed_kit_name(table, change, red.folder, 1);
    if (answer == LANDOWED_APPLIED) answer = landowed_kit_agree(table, change);
    return answer == LANDOWED_APPLIED ? landowed_kit_land_one(table, landing, change, red) : answer;
}

landowed_rc landowed_kit_task(landowed *table, landowed_red red, uint32_t task) {
    return landowed_apply(table, &(landowed_fact){.kind = LANDOWED_TASK_OPENED, .red = red, .task = task});
}

landowed_rc landowed_kit_green(landowed *table, uint32_t landing, landowed_red red) {
    return landowed_apply(table, &(landowed_fact){.kind = LANDOWED_CHECK_GREEN, .landing = landing, .red = red});
}
