#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/boxsim/boxsim.h"
#include "lib/sim/boxsim/src/boxsim_share.h"

enum { SPEED_MOST = 1000000, PER_SECOND_SCALE = 1000 };

static uint32_t place_of(const boxsim *boxes, uint64_t name) {
    uint32_t index = 0;
    while (index < BOXSIM_BOXES &&
           (boxes->boxes[index].state == BOXSIM_GONE || boxes->boxes[index].name != name)) {
        index++;
    }
    return index;
}

static uint32_t free_place(const boxsim *boxes) {
    uint32_t index = 0;
    while (index < BOXSIM_BOXES && boxes->boxes[index].state != BOXSIM_GONE) {
        index++;
    }
    return index;
}

static bool is_script(const boxsim_script *script) {
    if (script->step_count > BOXSIM_STEPS || script->start_ms > BOXSIM_START_MOST_MS) {
        return false;
    }
    for (uint32_t index = 0; index < script->step_count; index++) {
        for (uint32_t shared = 0; shared < BOXSIM_SHARED; shared++) {
            const uint64_t work = script->steps[index].work[shared];
            if (work > BOXSIM_WORK_MOST || (work > 0 && script->steps[index].most[shared] == 0)) {
                return false;
            }
        }
    }
    return true;
}

static const boxsim_step *step_of(const boxsim_box *box) {
    return box->step < box->script.step_count ? &box->script.steps[box->step] : NULL;
}

static void enter(boxsim_box *box, uint32_t step) {
    box->step = step;
    if (step_of(box) != NULL) {
        const uint64_t wanted = step_of(box)->memory_bytes;
        const uint64_t held = wanted < box->limits.memory_bytes ? wanted : box->limits.memory_bytes;
        box->memory_peak = held > box->memory_peak ? held : box->memory_peak;
        boxsim_share_load(box);
    }
}

static void finish(boxsim *boxes, boxsim_box *box, boxsim_cause cause) {
    const bool whole = cause == BOXSIM_EXIT;
    const boxsim_end end = {.cause = cause,
                            .code = whole ? box->script.code : 0,
                            .digest = whole ? box->script.digest : 0,
                            .cpu_ms = box->cpu_used / BOXSIM_WORK_UNITS,
                            .memory_bytes = box->memory_peak};
    box->state = BOXSIM_GONE;
    boxes->hooks.ops->ended(boxes->hooks.ctx, box->name, &end);
}

static bool begin(boxsim *boxes, boxsim_box *box) {
    const uint64_t wall_ms = box->limits.wall_ms;
    if (box->due_ms > boxes->now_ms) {
        return false;
    }
    if (!boxes->hooks.ops->started(boxes->hooks.ctx, box->name) || box->state != BOXSIM_STARTING) {
        box->state = BOXSIM_GONE;
        return false;
    }
    box->state = BOXSIM_RUNNING;
    box->due_ms = wall_ms == 0 || wall_ms > BOXSIM_NEVER - boxes->now_ms ? BOXSIM_NEVER : boxes->now_ms + wall_ms;
    enter(box, 0);
    return true;
}

static bool go_on(boxsim *boxes, boxsim_box *box) {
    const boxsim_step *step = step_of(box);
    boxsim_cause cause = BOXSIM_WALL;
    if (step == NULL && !box->script.endless) {
        cause = BOXSIM_EXIT;
    } else if (step != NULL && step->memory_bytes > box->limits.memory_bytes) {
        cause = BOXSIM_MEMORY;
    } else if (step != NULL && step->disk_bytes > box->limits.disk_bytes) {
        cause = BOXSIM_DISK;
    } else if (step != NULL && boxsim_share_is_done(box)) {
        enter(box, box->step + 1u);
        return true;
    } else if (box->due_ms > boxes->now_ms) {
        return false;
    }
    finish(boxes, box, cause);
    return false;
}

static bool turn(boxsim *boxes, boxsim_box *box) {
    if (box->state == BOXSIM_STARTING) {
        return begin(boxes, box);
    }
    return box->state == BOXSIM_RUNNING && go_on(boxes, box);
}

static void settle(boxsim *boxes) {
    for (uint32_t index = 0; index < BOXSIM_BOXES; index++) {
        while (turn(boxes, &boxes->boxes[index])) {
        }
    }
}

bool boxsim_init(boxsim *boxes, const machinesim_profile *profile, const boxsim_hooks *hooks, uint64_t now_ms) {
    memset(boxes, 0, sizeof *boxes);
    boxes->capacity[BOXSIM_CPU] = profile->cores_milli;
    boxes->capacity[BOXSIM_DISK_OPS] = profile->disk_ops;
    boxes->capacity[BOXSIM_NETWORK] = profile->network_bytes;
    boxes->scale[BOXSIM_CPU] = profile->speed_permille;
    boxes->scale[BOXSIM_DISK_OPS] = PER_SECOND_SCALE;
    boxes->scale[BOXSIM_NETWORK] = PER_SECOND_SCALE;
    boxes->hooks = *hooks;
    boxes->now_ms = now_ms;
    for (uint32_t shared = 0; shared < BOXSIM_SHARED; shared++) {
        if (boxes->capacity[shared] == 0 || boxes->capacity[shared] > UINT32_MAX) {
            return false;
        }
    }
    return profile->speed_permille > 0 && profile->speed_permille <= SPEED_MOST;
}

boxsim_rc boxsim_start(boxsim *boxes, uint64_t name, const boxsim_limits *limits, const boxsim_script *script) {
    const uint32_t index = free_place(boxes);
    if (!is_script(script)) {
        return BOXSIM_E_SCRIPT;
    }
    if (boxsim_state_of(boxes, name) != BOXSIM_GONE) {
        return BOXSIM_E_NAME;
    }
    if (index == BOXSIM_BOXES) {
        return BOXSIM_E_ROOM;
    }
    boxes->boxes[index] = (boxsim_box){.name = name,
                                       .script = *script,
                                       .limits = *limits,
                                       .due_ms = boxes->now_ms + script->start_ms,
                                       .state = BOXSIM_STARTING};
    return BOXSIM_OK;
}

bool boxsim_stop(boxsim *boxes, uint64_t name) {
    const uint32_t index = place_of(boxes, name);
    if (index == BOXSIM_BOXES) {
        return false;
    }
    if (boxes->boxes[index].state == BOXSIM_RUNNING) {
        finish(boxes, &boxes->boxes[index], BOXSIM_STOPPED);
    } else {
        boxes->boxes[index].state = BOXSIM_GONE;
    }
    return true;
}

void boxsim_crash(boxsim *boxes) {
    for (uint32_t index = 0; index < BOXSIM_BOXES; index++) {
        boxes->boxes[index].state = BOXSIM_GONE;
    }
}

void boxsim_advance(boxsim *boxes, uint64_t now_ms) {
    settle(boxes);
    while (boxes->now_ms < now_ms) {
        const uint64_t next_ms = boxsim_next_ms(boxes);
        const uint64_t until_ms = next_ms < now_ms ? next_ms : now_ms;
        boxsim_share_work(boxes, until_ms - boxes->now_ms);
        boxes->now_ms = until_ms;
        settle(boxes);
    }
}

uint64_t boxsim_next_ms(const boxsim *boxes) {
    uint64_t next_ms = boxsim_share_next_ms(boxes);
    for (uint32_t index = 0; index < BOXSIM_BOXES; index++) {
        const boxsim_box *box = &boxes->boxes[index];
        if (box->state != BOXSIM_GONE && box->due_ms < next_ms) {
            next_ms = box->due_ms;
        }
    }
    return next_ms;
}

boxsim_state boxsim_state_of(const boxsim *boxes, uint64_t name) {
    const uint32_t index = place_of(boxes, name);
    return index == BOXSIM_BOXES ? BOXSIM_GONE : boxes->boxes[index].state;
}

uint32_t boxsim_list(const boxsim *boxes, uint64_t *names, uint32_t capacity) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < BOXSIM_BOXES && count < capacity; index++) {
        if (boxes->boxes[index].state != BOXSIM_GONE) {
            names[count] = boxes->boxes[index].name;
            count++;
        }
    }
    return count;
}
