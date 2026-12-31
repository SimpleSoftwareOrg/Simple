#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/rootplan/tests/walk.h"

enum { DEPTH = 5, SEEN_SLOTS = 1 << 20, PATHS_MOST = 1 << 19, FOUND_BYTES = 512, LEAST_STATES = 1000 };

typedef struct walk_path {
    uint8_t steps[DEPTH];
    uint8_t length;
} walk_path;

static uint64_t seen[SEEN_SLOTS];
static walk_path paths[PATHS_MOST];
static uint32_t path_count;
static bool is_too_wide;
static char found[FOUND_BYTES];
static walk_world world;
static char held[ROOTANSWER_TEXT_BYTES];

static uint64_t mixed(uint64_t sum, const void *bytes, size_t length) {
    const unsigned char *each = bytes;
    for (size_t index = 0; index < length; index++) sum = (sum ^ each[index]) * 1099511628211u;
    return sum;
}

static uint64_t file_print(uint64_t sum, const char *name) {
    size_t length = 0;
    if (world.disk.port.ops->read_all(world.disk.port.ctx, core_str_from_cstr(name), (ports_room_t){held, sizeof held}, &length) != PORTS_KFS_OK) length = 0;
    return mixed(mixed(sum, held, length), &length, sizeof length);
}

static uint64_t disk_print(void) {
    const uint64_t sum = file_print(file_print(14695981039346656037u, "application"), "application.try");
    return mixed(sum, &world.disk.mark_fails, sizeof world.disk.mark_fails);
}

static uint64_t text_print(uint64_t sum, const char *text) {
    return mixed(sum, text, strlen(text) + 1u);
}

static uint64_t place_print(uint64_t sum, const rootanswer_place *place) {
    sum = mixed(sum, &place->offset, sizeof place->offset);
    sum = mixed(sum, &place->group, sizeof place->group);
    sum = mixed(sum, &place->crc, sizeof place->crc);
    return text_print(sum, place->digest);
}

static uint64_t answer_print(uint64_t sum, const rootanswer *answer) {
    const uint64_t numbers[] = {answer->number, answer->tries, answer->ends, answer->skipped, (uint64_t)answer->state};
    sum = place_print(place_print(mixed(sum, numbers, sizeof numbers), &answer->begun), &answer->place);
    return text_print(text_print(text_print(sum, answer->running), answer->served), answer->sentence);
}

static uint64_t plan_print(uint64_t sum) {
    const rootplan *plan = &world.plan;
    const bool is_kept = world.now_ms < plan->keep_ms;
    const bool flags[] = {plan->used_up,   plan->begins_anew,    plan->tried_at_start, plan->tries_it,
                          plan->owes_mark, plan->own_end_booked, plan->unwritten,      is_kept};
    if (world.process != WALK_RUNS) return sum;
    sum = text_print(answer_print(sum, &plan->answer), plan->serving);
    sum = mixed(sum, &plan->after, sizeof plan->after);
    sum = mixed(sum, &plan->book, sizeof plan->book);
    sum = mixed(sum, &plan->why, sizeof plan->why);
    sum = mixed(sum, plan->failed, sizeof plan->failed);
    sum = mixed(sum, (const uint8_t[]){world.serves, world.trying}, 2);
    return mixed(sum, flags, sizeof flags);
}

static uint64_t print_of_world(void) {
    uint64_t sum = plan_print(disk_print());
    sum = mixed(sum, world.apps, sizeof world.apps);
    sum = mixed(sum, world.order_ends, sizeof world.order_ends);
    sum = mixed(sum, &world.number, sizeof world.number);
    sum = mixed(sum, &world.process, sizeof world.process);
    sum = mixed(sum, (const uint8_t[]){world.ordered, world.wrote, world.last, world.before, world.reads_on, world.nobody_started}, 6);
    return sum == 0 ? 1 : sum;
}

static bool is_new(uint64_t print) {
    size_t slot = print % SEEN_SLOTS;
    while (seen[slot] != 0 && seen[slot] != print) slot = (slot + 1u) % SEEN_SLOTS;
    if (seen[slot] == print) return false;
    seen[slot] = print;
    return true;
}

static void say_found(const walk_path *path, const char *fault) {
    const int first = snprintf(found, sizeof found, "%s:", fault);
    size_t used = first > 0 ? (size_t)first : 0;
    for (uint8_t index = 0; index < path->length && used < sizeof found; index++) {
        const int wrote = snprintf(found + used, sizeof found - used, " %s;", walk_step_name((walk_step)path->steps[index]));
        used += wrote > 0 ? (size_t)wrote : 0;
    }
}

static bool is_right(const walk_path *path) {
    if (world.fault == NULL) walk_judge_rest(&world);
    if (world.fault == NULL) return true;
    say_found(path, world.fault);
    return false;
}

static void follow(const walk_path *path, bool reads_on) {
    walk_begin(&world, reads_on);
    for (uint8_t index = 0; index < path->length; index++) walk_take(&world, (walk_step)path->steps[index]);
}

static bool try_step(const walk_path *path, uint8_t step, bool reads_on) {
    walk_path longer = *path;
    longer.steps[longer.length++] = step;
    follow(&longer, reads_on);
    if (!is_new(print_of_world())) return true;
    if (!is_right(&longer)) return false;
    if (longer.length == DEPTH) return true;
    is_too_wide = path_count == PATHS_MOST;
    if (!is_too_wide) paths[path_count++] = longer;
    return !is_too_wide;
}

static const char *walked(bool reads_on) {
    memset(seen, 0, sizeof seen);
    path_count = 1;
    paths[0] = (walk_path){.length = 0};
    found[0] = '\0';
    for (uint32_t path = 0; path < path_count; path++) {
        for (uint8_t step = 0; step < WALK_STEPS; step++) {
            if (!try_step(&paths[path], step, reads_on)) return is_too_wide ? "too many states" : found;
        }
    }
    return NULL;
}

static void check_walk(ctest_t *test, const char *fault) {
    ctest_check(test, fault == NULL, __FILE__, __LINE__, fault == NULL ? "nothing was found" : fault);
}

static void t_somebody_serves_and_it_is_the_right_one(ctest_t *test) {
    check_walk(test, walked(true));
    CHECK(test, path_count > LEAST_STATES);
}

static void t_the_same_when_the_one_before_cannot_read_on(ctest_t *test) {
    check_walk(test, walked(false));
    CHECK(test, path_count > LEAST_STATES);
}

CTEST_SUITE("rootplan_walk", {"somebody_serves_and_it_is_the_right_one", t_somebody_serves_and_it_is_the_right_one},
            {"the_same_when_the_one_before_cannot_read_on", t_the_same_when_the_one_before_cannot_read_on})
