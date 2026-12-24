#include "lib/ds/landline/tests/landline_kit.h"

#include <string.h>

enum { KIT_TIME = 77 };

void kit_begin(landline *line, uint32_t count) {
    memset(line, 0, sizeof *line);
    kit_main_moved(line, 1);
    for (uint32_t seat = 1; seat <= count; seat++) kit_join(line, seat);
}

landline_rc kit_join_version(landline *line, uint32_t seat, uint32_t change) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_JOINED, .seat = seat, .change = change});
}

landline_rc kit_join(landline *line, uint32_t seat) {
    return kit_join_version(line, seat, KIT_CHANGE + seat);
}

landline_rc kit_join_repair(landline *line, uint32_t seat) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_JOINED, .seat = seat, .change = KIT_CHANGE + seat, .repair = true});
}

landline_rc kit_leave(landline *line, uint32_t seat) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_LEFT, .seat = seat, .why = LANDLINE_WITHDRAWN});
}

landline_rc kit_landing(landline *line, uint64_t digest) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_LANDING, .digest = digest});
}

landline_rc kit_landed(landline *line, uint64_t digest) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_LANDED, .digest = digest});
}

landline_rc kit_main_moved(landline *line, uint32_t number) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_MAIN_MOVED, .main_number = number});
}

landline_rc kit_main_red(landline *line, uint32_t check) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_MAIN_RED, .check = check, .time_s = KIT_TIME});
}

landline_rc kit_main_green(landline *line, uint32_t check) {
    return landline_apply(line, &(landline_fact){.kind = LANDLINE_MAIN_GREEN, .check = check});
}
