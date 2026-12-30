#include <string.h>

#include "lib/drv/rootplan/tests/walk.h"

enum { LOOK_MS = 1000 };

void walk_blame(walk_world *world, const char *fault) {
    if (world->fault == NULL) world->fault = fault;
}

bool walk_is_gone(const walk_world *world, uint8_t app) {
    return app >= WALK_APPS || world->apps[app].gone;
}

bool walk_can_read(const walk_world *world, uint8_t app) {
    return world->reads_on || (world->wrote >> app) <= 1u;
}

static void count_end(uint8_t *ends) {
    if (*ends < UINT8_MAX) (*ends)++;
}

void walk_now_last(walk_world *world, uint8_t app) {
    const uint8_t running = walk_app_of(world->plan.answer.running);
    if (app == world->last) return;
    world->before = running == app ? WALK_NOBODY : running;
    world->last = app;
}

// The second try of an order can end with a refusal that is killed before it is written: it was a try all the same.
static bool was_a_try(const walk_world *world) {
    const rootanswer_state state = world->plan.answer.state;
    return world->trying != WALK_NOBODY || state == ROOTANSWER_SERVING || (state == ROOTANSWER_REFUSED && world->plan.unwritten);
}

void walk_dies(walk_world *world, walk_process how) {
    world->process = how;
    if (how != WALK_ENDED_BADLY) return;
    if (was_a_try(world)) count_end(&world->order_ends[world->plan.answer.number]);
    if (world->last != WALK_NOBODY && (world->trying != WALK_NOBODY || world->serves == world->last)) count_end(&world->apps[world->last].ends);
}

bool walk_cannot_start(const walk_world *world, uint8_t app) {
    return walk_is_gone(world, app) || world->apps[app].fails || !walk_can_read(world, app);
}

static bool may_be_given_up(const walk_world *world) {
    const uint8_t last = world->last;
    if (last == WALK_NOBODY || walk_cannot_start(world, last)) return true;
    return world->before != WALK_NOBODY && world->apps[last].ends >= ROOTPLAN_TRIES;
}

void walk_judge_start(walk_world *world, uint8_t app) {
    if (app == world->last || app == WALK_NOBODY || (world->was_left && app == world->ordered)) return;
    if (!may_be_given_up(world)) walk_blame(world, "another one starts than the one that served last");
    else if (!walk_cannot_start(world, world->before) && app != world->before) walk_blame(world, "neither the last one starts nor the one before");
}

void walk_judge_refused(walk_world *world) {
    const uint64_t number = world->plan.answer.number;
    if (world->plan.used_up && world->order_ends[number] < ROOTPLAN_TRIES) walk_blame(world, "an order is refused without two tries");
}

void walk_judge_told(walk_world *world) {
    const rootanswer *answer = &world->plan.answer;
    const char *told = answer->served[0] != '\0' ? answer->served : answer->running;
    if (world->process == WALK_RUNS && walk_app_of(told) != world->serves) walk_blame(world, "the answer names another one than the one that serves");
}

static bool is_good(const walk_world *world, uint8_t app) {
    return !walk_cannot_start(world, app) && !world->apps[app].crashes;
}

static bool somebody_could(const walk_world *world) {
    const bool the_one_before_crashes = !walk_cannot_start(world, world->before) && world->apps[world->before].crashes;
    if (is_good(world, world->last)) return world->apps[world->last].ends < ROOTPLAN_TRIES || !the_one_before_crashes;
    if (is_good(world, world->before)) return true;
    return walk_cannot_start(world, world->last) && walk_cannot_start(world, world->before) && is_good(world, world->ordered);
}

static bool stays(walk_world *world) {
    for (uint8_t look = 0; look < 2 && world->process == WALK_RUNS; look++) {
        world->now_ms += look == 0 ? LOOK_MS : ROOTPLAN_KEEP_MS;
        walk_look(world, WALK_GOES);
        if (world->process != WALK_RUNS || !world->apps[world->last].crashes) continue;
        walk_dies(world, WALK_ENDED_BADLY);
    }
    return world->process == WALK_RUNS;
}

static bool comes_up(walk_world *world) {
    for (uint32_t start = 0; start < WALK_STARTS_MOST; start++) {
        if (world->process != WALK_RUNS) walk_start(world);
        if (world->process == WALK_RUNS && stays(world)) return true;
        if (world->process == WALK_STAYS_DOWN) return false;
    }
    return false;
}

void walk_judge_rest(walk_world *world) {
    const bool was_down = world->process == WALK_STAYS_DOWN;
    walk_disk_revive(&world->disk);
    world->port_taken = false;
    if (comes_up(world)) {
        if (was_down) walk_blame(world, "it stays down, and another start would have helped");
    } else if (somebody_could(world)) {
        walk_blame(world, "nobody serves, and somebody could");
    }
}
