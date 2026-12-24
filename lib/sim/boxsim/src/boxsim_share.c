#include "lib/sim/boxsim/src/boxsim_share.h"

static uint64_t wish_of(const boxsim_box *box, uint32_t shared) {
    const bool works = box->state == BOXSIM_RUNNING && box->left[shared] > 0;
    return works ? box->script.steps[box->step].most[shared] : 0;
}

static uint64_t wishes_for(const boxsim *boxes, uint32_t shared) {
    uint64_t total = 0;
    for (uint32_t index = 0; index < BOXSIM_BOXES; index++) {
        total += wish_of(&boxes->boxes[index], shared);
    }
    return total;
}

static uint64_t share_of(uint64_t wish, uint64_t total, uint64_t capacity, uint64_t scale) {
    if (total <= capacity) {
        return wish * scale;
    }
    const uint64_t share = wish * capacity / total * scale + wish * capacity % total * scale / total;
    return share == 0 ? 1u : share;
}

void boxsim_share_load(boxsim_box *box) {
    for (uint32_t shared = 0; shared < BOXSIM_SHARED; shared++) {
        box->left[shared] = box->script.steps[box->step].work[shared] * BOXSIM_WORK_UNITS;
    }
}

bool boxsim_share_is_done(const boxsim_box *box) {
    bool done = true;
    for (uint32_t shared = 0; shared < BOXSIM_SHARED; shared++) {
        done = done && box->left[shared] == 0;
    }
    return done;
}

static void work_on(boxsim *boxes, uint32_t shared, uint64_t for_ms) {
    const uint64_t total = wishes_for(boxes, shared);
    for (uint32_t index = 0; index < BOXSIM_BOXES; index++) {
        boxsim_box *box = &boxes->boxes[index];
        const uint64_t wish = wish_of(box, shared);
        if (wish > 0) {
            const uint64_t able = for_ms * share_of(wish, total, boxes->capacity[shared], boxes->scale[shared]);
            const uint64_t done = able < box->left[shared] ? able : box->left[shared];
            box->left[shared] -= done;
            box->cpu_used += shared == BOXSIM_CPU ? done : 0;
        }
    }
}

void boxsim_share_work(boxsim *boxes, uint64_t for_ms) {
    for (uint32_t shared = 0; shared < BOXSIM_SHARED; shared++) {
        work_on(boxes, shared, for_ms);
    }
}

static uint64_t done_in_ms(const boxsim *boxes, uint32_t shared) {
    const uint64_t total = wishes_for(boxes, shared);
    uint64_t least_ms = BOXSIM_NEVER;
    for (uint32_t index = 0; index < BOXSIM_BOXES; index++) {
        const uint64_t wish = wish_of(&boxes->boxes[index], shared);
        if (wish > 0) {
            const uint64_t share = share_of(wish, total, boxes->capacity[shared], boxes->scale[shared]);
            const uint64_t need_ms = (boxes->boxes[index].left[shared] - 1u) / share + 1u;
            least_ms = need_ms < least_ms ? need_ms : least_ms;
        }
    }
    return least_ms;
}

uint64_t boxsim_share_next_ms(const boxsim *boxes) {
    uint64_t least_ms = BOXSIM_NEVER;
    for (uint32_t shared = 0; shared < BOXSIM_SHARED; shared++) {
        const uint64_t need_ms = done_in_ms(boxes, shared);
        least_ms = need_ms < least_ms ? need_ms : least_ms;
    }
    return least_ms > BOXSIM_NEVER - boxes->now_ms ? BOXSIM_NEVER : boxes->now_ms + least_ms;
}
