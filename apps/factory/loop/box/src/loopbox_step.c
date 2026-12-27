#include "apps/factory/loop/box/src/loopbox_parts.h"
#include "apps/factory/loop/read/looptext.h"

enum { LOOPBOX_PERSON_SAID = 200, LOOPBOX_DISK_GB = 10 };

typedef enum loopbox_room {
    LOOPBOX_ROOM_SHORT = 0,
    LOOPBOX_ROOM_STOPPED,
    LOOPBOX_ROOM_MEMORY,
    LOOPBOX_ROOM_DISK,
    LOOPBOX_ROOM_TAKEN,
    LOOPBOX_ROOM_FREE
} loopbox_room;

static const char *const loopbox_waits[LOOPBOX_ROOM_FREE] = {
    [LOOPBOX_ROOM_SHORT] = "the disk is below its floor",
    [LOOPBOX_ROOM_STOPPED] = "the loop is stopped",
    [LOOPBOX_ROOM_MEMORY] = "the memory is below its floor",
    [LOOPBOX_ROOM_DISK] = "the disk has less than 10 GB above its floor",
    [LOOPBOX_ROOM_TAKEN] = "another check is at work",
};

static loopbox_room loopbox_room_of(const loopbox *box, const loopbox_space *space) {
    const int64_t floor = box->conf->number[LOOPCONF_DISK_FLOOR];
    if (space->disk_gb < floor) return LOOPBOX_ROOM_SHORT;
    if (space->stopped) return LOOPBOX_ROOM_STOPPED;
    if (space->memory_gb < box->conf->number[LOOPCONF_MEMORY_FLOOR]) return LOOPBOX_ROOM_MEMORY;
    return space->disk_gb < floor + LOOPBOX_DISK_GB ? LOOPBOX_ROOM_DISK : LOOPBOX_ROOM_FREE;
}

static loopbox_next loopbox_wait(loopbox *box, loopbox_room room) {
    box->waits = loopbox_waits[room];
    return LOOPBOX_STEP_NO_ROOM;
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
    if (room != LOOPBOX_ROOM_FREE) return loopbox_wait(box, room);
    if (!loopbox_list(box, &boxes)) return LOOPBOX_STEP_FAILED;
    if (loopbox_is_at_work(boxes)) return loopbox_wait(box, LOOPBOX_ROOM_TAKEN);
    return loopbox_start(box, which) ? LOOPBOX_STEP_WAITS : LOOPBOX_STEP_FAILED;
}

static loopbox_next loopbox_go_on(loopbox *box, loopbox_room room) {
    if (room != LOOPBOX_ROOM_SHORT) return LOOPBOX_STEP_WAITS;
    box->said[0] = '\0';
    return LOOPBOX_STEP_ENDED;
}

static loopbox_next loopbox_cut(loopbox *box, loopbox_which which) {
    box->base_is_cut = which == LOOPBOX_BASE;
    return LOOPBOX_STEP_CUT;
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
        case LOOPBOX_NONE: return loopbox_begin(box, LOOPBOX_BASE, room);
        case LOOPBOX_WORKS: return loopbox_go_on(box, room);
        case LOOPBOX_GREEN: return loopbox_say_no(box);
        case LOOPBOX_CUT: return loopbox_cut(box, LOOPBOX_BASE);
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
        case LOOPBOX_NONE: return loopbox_before(box, room);
        case LOOPBOX_WORKS: return loopbox_go_on(box, room);
        case LOOPBOX_GREEN: return LOOPBOX_STEP_READ;
        case LOOPBOX_RED: return loopbox_after_red(box, room);
        case LOOPBOX_CUT: return loopbox_cut(box, LOOPBOX_PATCH);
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

loopbox_swept loopbox_sweep(loopbox *box, loopbox_needed needed, const void *context) {
    core_str_t boxes = {NULL, 0};
    if (!loopbox_list(box, &boxes)) return LOOPBOX_SWEEP_FAILED;
    box->run = loopbox_old(box, boxes, needed, context);
    box->swept = box->run;
    if (box->run == 0) return LOOPBOX_SWEEP_NONE;
    return loopbox_drop(box) ? LOOPBOX_SWEEP_GONE : LOOPBOX_SWEEP_STAYS;
}

const char *loopbox_why(loopbox_next next) {
    if (next == LOOPBOX_STEP_ENDED) return "the disk fell below its floor, so the checks were ended without an answer";
    if (next == LOOPBOX_STEP_CUT) return "the box of the checks never began or was ended from outside, twice";
    if (next == LOOPBOX_STEP_NO_ANSWER) return "the checks before the reading gave no answer";
    return "the checks are not green on the base alone, the patch is not judged";
}

void loopbox_put_stays(const loopbox *box, core_buf_t *into) {
    looptext_put(into, " run ");
    core_buf_put_u64(into, (uint64_t)box->run);
    looptext_put(into, ": ");
    looptext_put(into, box->trouble);
}

void loopbox_put_again(const loopbox *box, core_buf_t *into) {
    looptext_put(into, " run ");
    core_buf_put_u64(into, (uint64_t)box->run);
    looptext_put(into, box->base_is_cut ? ": the box of the checks on the base alone" : ": the box of the checks");
    looptext_put(into, " never began or was ended from outside; it is begun once more");
}

static void loopbox_put_last(const loopbox *box, core_buf_t *into) {
    if (box->said[0] == '\0') return;
    looptext_put(into, "; the last words: ");
    core_buf_put_str(into, looptext_cut(loopbox_last_line(core_str_from_cstr(box->said)), LOOPBOX_PERSON_SAID));
}

void loopbox_put_person(const loopbox *box, loopbox_next next, int64_t issue, core_buf_t *into) {
    looptext_put(into, " run ");
    core_buf_put_u64(into, (uint64_t)box->run);
    looptext_put(into, ": ");
    looptext_put(into, loopbox_why(next));
    if (next == LOOPBOX_STEP_ENDED) {
        looptext_put(into, "; see whether the patch or something else filled it, then `retry ");
    } else {
        loopbox_put_last(box, into);
        looptext_put(into, "; see whether main or the box is at fault, then `retry ");
    }
    core_buf_put_u64(into, (uint64_t)issue);
    looptext_put(into, "` starts it anew without this patch");
}
