#include "apps/factory/loop/box/src/loopbox_parts.h"
#include "apps/factory/loop/read/looptext.h"

enum { LOOPBOX_SWEPT = 8, LOOPBOX_PERSON_SAID = 200, LOOPBOX_DISK_GB = 10, LOOPBOX_STARTS = 3 };

typedef enum loopbox_room { LOOPBOX_ROOM_SHORT = 0, LOOPBOX_ROOM_WAIT, LOOPBOX_ROOM_FREE } loopbox_room;

static loopbox_room loopbox_room_of(const loopbox *box, const loopbox_space *space) {
    const int64_t floor = box->conf->number[LOOPCONF_DISK_FLOOR];
    if (space->disk_gb < floor) return LOOPBOX_ROOM_SHORT;
    if (space->stopped || space->memory_gb < box->conf->number[LOOPCONF_MEMORY_FLOOR]) return LOOPBOX_ROOM_WAIT;
    return space->disk_gb < floor + LOOPBOX_DISK_GB ? LOOPBOX_ROOM_WAIT : LOOPBOX_ROOM_FREE;
}

static bool loopbox_is_at_work(core_str_t boxes) {
    core_str_t line;
    while (looptext_line(&boxes, &line)) {
        if (looptext_begins(line, "running ")) return true;
    }
    return false;
}

static loopbox_next loopbox_begin(loopbox *box, loopbox_which which, loopbox_room room) {
    core_str_t boxes = {NULL, 0};
    if (box->starts >= LOOPBOX_STARTS) return LOOPBOX_STEP_NEVER_BEGAN;
    if (room != LOOPBOX_ROOM_FREE) return LOOPBOX_STEP_NO_ROOM;
    if (!loopbox_list(box, &boxes)) return LOOPBOX_STEP_FAILED;
    if (loopbox_is_at_work(boxes)) return LOOPBOX_STEP_NO_ROOM;
    return loopbox_start(box, which) ? LOOPBOX_STEP_WAITS : LOOPBOX_STEP_FAILED;
}

static loopbox_next loopbox_go_on(loopbox *box, loopbox_room room) {
    if (room != LOOPBOX_ROOM_SHORT) return LOOPBOX_STEP_WAITS;
    (void)loopbox_drop(box);
    box->said[0] = '\0';
    return LOOPBOX_STEP_ENDED;
}

static loopbox_next loopbox_say_no(loopbox *box) {
    loopbox_state state = LOOPBOX_NONE;
    if (!loopbox_look(box, LOOPBOX_PATCH, &state)) return LOOPBOX_STEP_FAILED;
    if (state == LOOPBOX_RED) return LOOPBOX_STEP_SAYS_NO;
    looptext_fit(box->trouble, sizeof box->trouble, core_str_from_cstr("the box of the checks changed"));
    return LOOPBOX_STEP_FAILED;
}

static loopbox_next loopbox_after_red(loopbox *box, loopbox_room room) {
    loopbox_state state = LOOPBOX_NONE;
    if (!loopbox_look(box, LOOPBOX_BASE, &state)) return LOOPBOX_STEP_FAILED;
    switch (state) {
        case LOOPBOX_NONE:
        case LOOPBOX_CREATED: return loopbox_begin(box, LOOPBOX_BASE, room);
        case LOOPBOX_WORKS: return loopbox_go_on(box, room);
        case LOOPBOX_GREEN: return loopbox_say_no(box);
        default: return LOOPBOX_STEP_BASE_NOT_GREEN;
    }
}

static loopbox_next loopbox_before(loopbox *box, loopbox_room room) {
    bool has = false;
    if (!loopbox_base_has_check(box, &has)) return LOOPBOX_STEP_FAILED;
    return has ? loopbox_begin(box, LOOPBOX_PATCH, room) : LOOPBOX_STEP_READ;
}

loopbox_next loopbox_step(loopbox *box, const loopbox_space *space) {
    const loopbox_room room = loopbox_room_of(box, space);
    loopbox_state state = LOOPBOX_NONE;
    if (!loopbox_look(box, LOOPBOX_PATCH, &state)) return LOOPBOX_STEP_FAILED;
    switch (state) {
        case LOOPBOX_NONE:
        case LOOPBOX_CREATED: return loopbox_before(box, room);
        case LOOPBOX_WORKS: return loopbox_go_on(box, room);
        case LOOPBOX_GREEN: return LOOPBOX_STEP_READ;
        case LOOPBOX_RED: return loopbox_after_red(box, room);
        default: return LOOPBOX_STEP_NO_ANSWER;
    }
}

static int64_t loopbox_old(const loopbox *box, core_str_t boxes, loopbox_needed needed, const void *context) {
    core_str_t line;
    uint64_t run = 0;
    int64_t old = 0;
    while (looptext_line(&boxes, &line)) {
        if (!looptext_number_before(line, line.len, &run) || (int64_t)run <= box->swept || needed(context, (int64_t)run)) continue;
        if (old == 0 || (int64_t)run < old) old = (int64_t)run;
    }
    return old;
}

bool loopbox_sweep(loopbox *box, loopbox_needed needed, const void *context) {
    box->stays = 0;
    if (!loopbox_is_on(box->conf)) return true;
    for (uint32_t count = 0; count < LOOPBOX_SWEPT; count++) {
        core_str_t boxes = {NULL, 0};
        if (!loopbox_list(box, &boxes)) return false;
        box->run = loopbox_old(box, boxes, needed, context);
        box->swept = box->run;
        if (box->run == 0) break;
        if (!loopbox_drop(box)) box->stays = box->run;
    }
    return box->stays == 0;
}

const char *loopbox_why(loopbox_next next) {
    if (next == LOOPBOX_STEP_ENDED) return "the disk fell below its floor, so the checks were ended without an answer";
    if (next == LOOPBOX_STEP_NEVER_BEGAN) return "the box of the checks was made three times and never started";
    if (next == LOOPBOX_STEP_NO_ANSWER) return "the checks before the reading gave no answer";
    return "the checks are not green on the base alone, the patch is not judged";
}

void loopbox_put_stays(const loopbox *box, core_buf_t *into) {
    looptext_put(into, " run ");
    core_buf_put_u64(into, (uint64_t)box->stays);
    looptext_put(into, ": ");
    looptext_put(into, box->trouble);
}

void loopbox_put_person(const loopbox *box, loopbox_next next, int64_t issue, core_buf_t *into) {
    looptext_put(into, " run ");
    core_buf_put_u64(into, (uint64_t)box->run);
    looptext_put(into, ": ");
    looptext_put(into, loopbox_why(next));
    if (next == LOOPBOX_STEP_ENDED) {
        looptext_put(into, "; see whether the patch or something else filled it, then `retry ");
    } else if (next == LOOPBOX_STEP_NEVER_BEGAN) {
        looptext_put(into, "; see whether Docker or the disk is too slow, then `retry ");
    } else {
        looptext_put(into, "; the last words: ");
        core_buf_put_str(into, looptext_cut(loopbox_last_line(core_str_from_cstr(box->said)), LOOPBOX_PERSON_SAID));
        looptext_put(into, "; see whether main or the box is at fault, then `retry ");
    }
    core_buf_put_u64(into, (uint64_t)issue);
    looptext_put(into, "` starts it anew without this patch");
}
