#include <string.h>

#include "lib/drv/rootplan/tests/walk.h"

static const char UNWRITTEN[] = "its answer cannot be written";
static const rootanswer_place place_of_exchange = {
    .offset = 4096, .group = 12, .crc = 77, .digest = "eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee"};

typedef rootplan_source (*walk_ladder)(const walk_world *world);

static bool is_dead(const walk_world *world) {
    return walk_disk_is_dead(&world->disk) || world->process != WALK_RUNS;
}

static rootplan_order order_of(const walk_world *world) {
    return (rootplan_order){.number = world->number, .digest = walk_digest(world->ordered)};
}

static uint8_t app_for(const walk_world *world, rootplan_source source) {
    if (source == ROOTPLAN_SERVED) return walk_app_of(world->plan.answer.served);
    if (source == ROOTPLAN_RUNNING) return walk_app_of(world->plan.answer.running);
    return source == ROOTPLAN_ORDERED ? world->ordered : WALK_NOBODY;
}

static rootplan_source first(const walk_world *world) {
    const rootplan_order order = order_of(world);
    return rootplan_first(&world->plan, &order);
}

static rootplan_source instead(const walk_world *world) {
    const rootplan_order order = order_of(world);
    return rootplan_instead(&world->plan, &order);
}

static rootplan_source climb(walk_world *world, walk_ladder next) {
    rootplan_source source = next(world);
    while (source != ROOTPLAN_NOBODY && walk_is_gone(world, app_for(world, source))) {
        rootplan_fails(&world->plan, source);
        source = next(world);
    }
    return source;
}

static void count(walk_world *world) {
    walk_disk_watch_mark(&world->disk);
    world->is_counted = rootplan_counts(&world->plan, &world->disk.port);
}

static void fail_start(walk_world *world, bool outside) {
    const bool is_told = outside ? rootplan_stops(&world->plan, &world->disk.port) : rootplan_gives_up(&world->plan, &world->disk.port);
    // A kill while the program ends by itself is a kill: whoever armed it counts the end, else a try would be missing in the count.
    if (is_dead(world)) return;
    if (outside && !is_told) walk_blame(world, "a try cannot be taken back");
    if (outside) walk_dies(world, WALK_ENDED_WELL);
    else walk_dies(world, is_told ? WALK_ENDED_BADLY : WALK_STAYS_DOWN);
}

static void begins(walk_world *world, uint8_t app) {
    world->trying = world->plan.tried_at_start ? app : WALK_NOBODY;
    world->serves = app;
    count(world);
}

static uint8_t taken(walk_world *world) {
    const rootplan_source source = climb(world, first);
    const rootplan_order order = order_of(world);
    const uint8_t app = app_for(world, source);
    if (source == ROOTPLAN_NOBODY) return WALK_NOBODY;
    rootplan_takes(&world->plan, source, &order);
    begins(world, app);
    return app;
}

static uint8_t taken_instead(walk_world *world) {
    const rootplan_source source = climb(world, instead);
    const rootplan_order order = order_of(world);
    const uint8_t app = app_for(world, source);
    if (source == ROOTPLAN_NOBODY) return WALK_NOBODY;
    rootplan_takes_instead(&world->plan, source, &order);
    begins(world, app);
    if (world->is_counted && !is_dead(world)) world->apps[app].ends = 0;
    return walk_cannot_start(world, app) ? WALK_NOBODY : app;
}

static bool puts_back(walk_world *world) {
    return !rootanswer_has_begun(&world->plan.answer.begun) || rootplan_settles(&world->plan, &world->disk.port, NULL);
}

static void go_on(walk_world *world, uint8_t app) {
    const bool outside = world->disk.is_full || (app != WALK_NOBODY && (!puts_back(world) || world->port_taken));
    if (is_dead(world)) return;
    if (outside || app == WALK_NOBODY) {
        fail_start(world, outside);
        return;
    }
}

void walk_start(walk_world *world) {
    uint8_t app;
    world->process = WALK_RUNS;
    world->trying = WALK_NOBODY;
    world->now_ms = 1;
    if (rootplan_load(&world->plan, &world->disk.port) != ROOTPLAN_LOADED) walk_blame(world, "the answer is damaged");
    walk_judge_refused(world);
    world->was_left = world->plan.answer.state == ROOTANSWER_WAITS;
    app = taken(world);
    if (is_dead(world)) return;
    if (app != WALK_NOBODY) walk_judge_start(world, app);
    if (app != WALK_NOBODY && walk_cannot_start(world, app)) app = world->disk.is_full ? WALK_NOBODY : taken_instead(world);
    if (!is_dead(world)) go_on(world, app);
}

static void settled(walk_world *world, uint8_t app) {
    walk_now_last(world, app);
    world->serves = app;
    world->wrote |= (uint8_t)(1u << app);
    world->apps[app].ends = world->order_ends[world->plan.answer.number];
}

static bool settle(walk_world *world, uint8_t app, bool switched) {
    const rootplan_ended how = {.end = switched ? ROOTPLAN_SWITCHED : ROOTPLAN_REFUSED, .digest = walk_digest(app), .sentence = ""};
    const uint64_t steps = simfs_steps(&world->disk.files);
    const bool is_told = rootplan_settles(&world->plan, &world->disk.port, &how);
    if (switched && simfs_steps(&world->disk.files) == steps + WALK_STEPS_PER_WRITE) settled(world, app);
    return is_told;
}

static void switch_to(walk_world *world, uint8_t app) {
    if (!rootplan_begins(&world->plan, &world->disk.port, &place_of_exchange)) {
        if (is_dead(world)) return;
        rootplan_refuses(&world->plan, UNWRITTEN);
        return;
    }
    if (!world->apps[app].fails && settle(world, app, true)) return;
    if (!is_dead(world) && !settle(world, app, false)) fail_start(world, true);
}

static void exchange(walk_world *world, walk_way way) {
    const uint8_t app = world->ordered;
    world->trying = app;
    count(world);
    if (is_dead(world)) return;
    if (!world->is_counted || way == WALK_IS_REFUSED || walk_is_gone(world, app) || !walk_can_read(world, app)) rootplan_refuses(&world->plan, "it is refused");
    else if (way == WALK_IS_LEFT) rootplan_ends(&world->plan, &(rootplan_ended){.end = ROOTPLAN_AT_START, .digest = walk_digest(app), .sentence = "left"});
    else switch_to(world, app);
    if (!is_dead(world)) world->trying = WALK_NOBODY;
}

static void see_order(walk_world *world, walk_way way) {
    const rootplan_order order = order_of(world);
    const bool is_another = order.number != world->plan.answer.number;
    rootplan_sight sight;
    if (order.number <= world->plan.after) return;
    sight = rootplan_sees(&world->plan, &order, world->now_ms);
    if (sight == ROOTPLAN_TRIES_IT) exchange(world, way);
    if (sight != ROOTPLAN_HAS_IT) return;
    if (is_another) world->apps[world->serves].ends = 0;
    count(world);
}

static void keep(walk_world *world) {
    if (world->plan.unwritten && !rootplan_keep(&world->plan, &world->disk.port) && !is_dead(world)) walk_blame(world, UNWRITTEN);
}

static void has_served(walk_world *world) {
    if (world->last != world->serves) world->apps[world->serves].ends = world->order_ends[world->plan.answer.number];
    walk_now_last(world, world->serves);
}

void walk_look(walk_world *world, walk_way way) {
    const uint64_t steps = simfs_steps(&world->disk.files);
    rootplan_serves(&world->plan, world->now_ms);
    world->trying = WALK_NOBODY;
    if (walk_app_of(world->plan.answer.running) == world->last) world->before = WALK_NOBODY;
    see_order(world, way);
    if (!is_dead(world)) keep(world);
    if (!is_dead(world)) walk_judge_told(world);
    if (!is_dead(world) || simfs_steps(&world->disk.files) >= steps + WALK_STEPS_PER_WRITE) has_served(world);
}
