#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/rootplan/tests/walk.h"

enum { LOOK_MS = 1000 };

static const char *const digests[WALK_APPS] = {
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
    "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb",
    "cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc",
};

static const char *const names[WALK_STEPS] = {
    [WALK_ORDER_A] = "order A",
    [WALK_ORDER_B] = "order B",
    [WALK_ORDER_C] = "order C",
    [WALK_LOOK] = "look",
    [WALK_LOOK_REFUSED] = "look, refused",
    [WALK_LOOK_KILLED_1] = "look, killed at 1",
    [WALK_LOOK_KILLED_2] = "look, killed at 2",
    [WALK_LOOK_KILLED_3] = "look, killed at 3",
    [WALK_LOOK_KILLED_4] = "look, killed at 4",
    [WALK_LOOK_KILLED_5] = "look, killed at 5",
    [WALK_MINUTE] = "60 seconds",
    [WALK_STOP] = "stop",
    [WALK_CRASH] = "crash",
    [WALK_FULL] = "full disk",
    [WALK_PORT] = "port in use",
    [WALK_START_KILLED_1] = "start, killed at 1",
    [WALK_START_KILLED_2] = "start, killed at 2",
    [WALK_START_KILLED_3] = "start, killed at 3",
    [WALK_FAILS] = "the new one cannot start",
    [WALK_CRASHES] = "the new one crashes",
    [WALK_GONE] = "the new file is gone",
    [WALK_LAST_GONE] = "the last file is gone",
    [WALK_MARK_STUCK] = "the mark cannot be written",
    [WALK_READS] = "who can read changes",
    [WALK_LOOK_LEFT] = "look, left to a start",
    [WALK_LOOK_NO_PLACE] = "look, the place cannot be written",
    [WALK_LOOK_NO_ROOM] = "look, the disk is full at the place",
};

const char *walk_step_name(walk_step step) {
    return names[step];
}

const char *walk_digest(uint8_t app) {
    return app < WALK_APPS ? digests[app] : "";
}

uint8_t walk_app_of(const char *digest) {
    for (uint8_t app = 0; app < WALK_APPS; app++) {
        if (strcmp(digest, digests[app]) == 0) return app;
    }
    return WALK_NOBODY;
}

static void calm(walk_world *world) {
    walk_disk_revive(&world->disk);
    if (world->disk.is_broken) walk_blame(world, "the made-up disk is broken");
}

static void order(walk_world *world, uint8_t app) {
    world->number++;
    world->ordered = app;
    world->apps[app].gone = false;
}

static void is_up(walk_world *world) {
    if (world->process != WALK_RUNS && world->process != WALK_STAYS_DOWN) walk_start(world);
}

static void look_at(walk_world *world, uint64_t after_ms, walk_way way) {
    is_up(world);
    if (world->process != WALK_RUNS) return;
    world->now_ms += after_ms;
    walk_look(world, way);
}

static void look_killed(walk_world *world, uint32_t write) {
    is_up(world);
    if (world->process != WALK_RUNS) return;
    walk_disk_dies_at(&world->disk, (uint64_t)write * WALK_STEPS_PER_WRITE);
    world->now_ms += LOOK_MS;
    walk_look(world, WALK_GOES);
    if (world->process == WALK_RUNS) walk_dies(world, WALK_ENDED_BADLY);
    calm(world);
}

static void stop(walk_world *world) {
    is_up(world);
    if (world->process != WALK_RUNS) return;
    if (rootplan_stops(&world->plan, &world->disk.port)) {
        walk_dies(world, WALK_ENDED_WELL);
        return;
    }
    if (!world->disk.is_full) walk_blame(world, "a stop cannot be written");
    walk_dies(world, WALK_ENDED_BADLY);
}

static void crash(walk_world *world) {
    is_up(world);
    if (world->process == WALK_RUNS) walk_dies(world, WALK_ENDED_BADLY);
}

static void start_killed(walk_world *world, uint32_t write) {
    crash(world);
    if (world->process == WALK_STAYS_DOWN) return;
    walk_disk_dies_at(&world->disk, (uint64_t)write * WALK_STEPS_PER_WRITE);
    walk_start(world);
    if (world->process == WALK_RUNS) walk_dies(world, WALK_ENDED_BADLY);
    calm(world);
}

static void full(walk_world *world) {
    walk_disk_full(&world->disk, true);
    stop(world);
    if (world->process != WALK_STAYS_DOWN) walk_start(world);
    walk_disk_full(&world->disk, false);
}

static void port(walk_world *world) {
    stop(world);
    world->port_taken = true;
    if (world->process != WALK_STAYS_DOWN) walk_start(world);
    world->port_taken = false;
}

static bool took_order(walk_world *world, walk_step step) {
    if (step > WALK_ORDER_C) return false;
    order(world, core_at_most_u8(step, WALK_ORDER_C));
    return true;
}

static bool took_harm(walk_world *world, walk_step step) {
    walk_app *app = &world->apps[world->ordered];
    if (step == WALK_FAILS) app->fails = true;
    else if (step == WALK_CRASHES) app->crashes = true;
    else if (step == WALK_GONE) app->gone = true;
    else if (step == WALK_LAST_GONE) world->apps[world->last].gone = true;
    else if (step == WALK_MARK_STUCK) world->disk.mark_fails = true;
    else if (step == WALK_READS) world->reads_on = !world->reads_on;
    else return false;
    return true;
}

static bool took_kill(walk_world *world, walk_step step) {
    if (step >= WALK_LOOK_KILLED_1 && step <= WALK_LOOK_KILLED_5) look_killed(world, (uint32_t)step - WALK_LOOK_KILLED_1 + 1u);
    else if (step >= WALK_START_KILLED_1 && step <= WALK_START_KILLED_3) start_killed(world, (uint32_t)step - WALK_START_KILLED_1 + 1u);
    else return false;
    return true;
}

static walk_way way_of(walk_step step) {
    if (step == WALK_LOOK_LEFT) return WALK_IS_LEFT;
    if (step == WALK_LOOK_NO_PLACE) return WALK_NO_PLACE;
    if (step == WALK_LOOK_NO_ROOM) return WALK_NO_ROOM;
    return step == WALK_LOOK_REFUSED ? WALK_IS_REFUSED : WALK_GOES;
}

static bool took_look(walk_world *world, walk_step step) {
    if (step < WALK_LOOK_LEFT && step != WALK_LOOK && step != WALK_LOOK_REFUSED && step != WALK_MINUTE) return false;
    look_at(world, step == WALK_MINUTE ? ROOTPLAN_KEEP_MS : LOOK_MS, way_of(step));
    return true;
}

void walk_take(walk_world *world, walk_step step) {
    calm(world);
    if (took_order(world, step) || took_harm(world, step)) {
        if (world->process == WALK_STAYS_DOWN) world->process = WALK_ENDED_WELL;
        return;
    }
    if (took_kill(world, step) || took_look(world, step)) return;
    if (step == WALK_STOP) stop(world);
    else if (step == WALK_CRASH) crash(world);
    else if (step == WALK_FULL) full(world);
    else if (step == WALK_PORT) port(world);
}

void walk_begin(walk_world *world, bool reads_on) {
    memset(world, 0, sizeof *world);
    if (!walk_disk_begin(&world->disk)) walk_blame(world, "the made-up disk is broken");
    world->reads_on = reads_on;
    world->last = WALK_NOBODY;
    world->before = WALK_NOBODY;
    world->serves = WALK_NOBODY;
    world->trying = WALK_NOBODY;
    calm(world);
    order(world, 0);
    walk_start(world);
    world->now_ms += LOOK_MS;
    walk_look(world, WALK_GOES);
}
