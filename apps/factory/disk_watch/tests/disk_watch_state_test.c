#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/factory/disk_watch/disk_watch_plan.h"
#include "ctest/ctest.h"

enum { STATE_LIFE_MS = 3600000, STATE_FIRST_MS = 100000, STATE_WORDS = 5, STATE_LIST_MAX = 128 };

typedef struct state_world {
    uint64_t now_ms;
    uint32_t measured;
    uint32_t sizes;
    uint32_t found;
    uint32_t found_in[2];
    uint32_t many[2];
    uint32_t gone;
    uint8_t last_state;
    uint8_t done;
    bool refuse;
    disk_state_t states[2];
} state_world;

static state_world world;
static disk_watch_args_t state_args;
static disk_watch_state_t state_plan;
static diskline state_line;
static char state_list[STATE_LIST_MAX];

static uint64_t state_now(void *ctx) {
    const state_world *seen = ctx;
    return seen->now_ms;
}

static void state_rest(void *ctx, uint64_t millis) {
    state_world *seen = ctx;
    seen->now_ms += millis;
}

static bool state_listener(void *ctx) {
    return ctx != NULL;
}

static bool state_write(void *ctx, const char *data, size_t len) {
    state_world *seen = ctx;
    if (!diskline_read((core_str_t){data, len}, &state_line)) {
        return false;
    }
    if (state_line.kind == DISKLINE_SIZE) {
        seen->sizes++;
        seen->last_state = state_line.state;
    }
    seen->found += state_line.kind == DISKLINE_FOUND ? 1u : 0u;
    seen->found_in[state_line.root & 1u] += state_line.kind == DISKLINE_FOUND ? 1u : 0u;
    seen->gone += state_line.kind == DISKLINE_GONE ? 1u : 0u;
    if (state_line.kind == DISKLINE_END) {
        seen->done = state_line.done;
    }
    return true;
}

static bool state_root(void *ctx, const disk_watch_root_t *root, disk_watch_root_info_t *info) {
    (void)ctx;
    *info = (disk_watch_root_info_t){.readable = root != NULL, .dev = 7u, .ino = 8u, .free_bytes = 50u, .size_bytes = 100u};
    return true;
}

static bool state_many(const state_world *seen, const disk_watch_list_req_t *req) {
    char name[8];
    uint32_t count = seen->many[req->root->path[6] == '1' ? 1u : 0u];
    bool more = true;
    for (uint32_t idx = 0u; idx < count && more; idx++) {
        disk_watch_entry_t entry = {.name = name, .dev = 7u, .ino = 100u + idx};
        entry.name_len = (uint8_t)snprintf(name, sizeof name, "f%03u", idx);
        more = req->callback(req->cb_ctx, &entry);
    }
    return true;
}

static bool state_folders(void *ctx, const disk_watch_list_req_t *req) {
    disk_watch_entry_t first = {.name = "one", .name_len = 3u, .dev = 7u, .ino = 11u};
    disk_watch_entry_t second = {.name = "two", .name_len = 3u, .dev = 7u, .ino = 12u};
    const state_world *seen = ctx;
    if (seen->many[0] != 0u) {
        return state_many(seen, req);
    }
    if (req->callback(req->cb_ctx, &first)) {
        (void)req->callback(req->cb_ctx, &second);
    }
    return true;
}

static bool state_measure(void *ctx, const disk_watch_measure_req_t *req, disk_result_t *result) {
    state_world *seen = ctx;
    uint32_t turn = seen->measured;
    seen->measured++;
    seen->now_ms += turn == 0u ? STATE_FIRST_MS : req->limit_ms;
    if (seen->refuse) {
        return false;
    }
    *result = (disk_result_t){.bytes = 4096u, .entries = 1u, .state = seen->states[turn & 1u]};
    return true;
}

static const disk_watch_ops_t state_ops = {
    state_now, state_rest, state_listener, state_write, state_root, state_folders, state_measure,
};

static bool state_run_root(char *root, uint32_t second_limit) {
    static char program[] = "factory-disk";
    static char command[] = "watch";
    static char seconds[] = "0";
    char *words[STATE_WORDS] = {program, command, seconds, state_list, root};
    unsigned long long first = disk_watch_fnv1a("/srv/r0", 7u, "one", 3u);
    unsigned long long second = disk_watch_fnv1a("/srv/r0", 7u, "two", 3u);
    int wrote = snprintf(state_list, sizeof state_list, "0-%016llx-200.0-%016llx-%u", first, second, second_limit);
    return wrote > 0 && disk_watch_cli_parse(STATE_WORDS, words, &state_args) &&
           disk_watch_run(&state_args, &state_ops, &world, &state_plan) == DISK_WATCH_EXIT_OK;
}

static bool state_run(uint32_t second_limit) {
    static char root[] = "/srv/r0:0:0";
    return state_run_root(root, second_limit);
}

static void t_state_left_out_is_never_measured(ctest_t *test) {
    static char root[] = "/srv/r0:0:1:!two";
    world = (state_world){.states = {DISK_WHOLE, DISK_WHOLE}};
    CHECK(test, state_run_root(root, 10u));
    CHECK_EQ_U64(test, world.measured, 1u);
    CHECK_EQ_U64(test, world.found, 1u);
    CHECK_EQ_U64(test, world.gone, 1u);
    CHECK_EQ_U64(test, world.done, 1u);
}

static void t_state_of_a_walk_is_carried(ctest_t *test) {
    static const struct {
        disk_state_t walk;
        uint8_t line;
    } pairs[] = {{DISK_WHOLE, 0u}, {DISK_LEAST_TIME, 1u}, {DISK_LEAST_UNREADABLE, 2u}, {DISK_LEAST_DEPTH, 3u}};
    for (uint32_t idx = 0u; idx < sizeof pairs / sizeof pairs[0]; idx++) {
        world = (state_world){.states = {DISK_WHOLE, pairs[idx].walk}};
        CHECK(test, state_run(10u));
        CHECK_EQ_U64(test, world.sizes, 2u);
        CHECK_EQ_U64(test, world.last_state, pairs[idx].line);
        CHECK_EQ_U64(test, world.done, 1u);
    }
}

static void t_state_cut_by_the_end_of_the_life(ctest_t *test) {
    world = (state_world){.states = {DISK_WHOLE, DISK_LEAST_TIME}};
    CHECK(test, state_run(3600u));
    CHECK_EQ_U64(test, world.measured, 2u);
    CHECK_EQ_U64(test, world.now_ms, STATE_LIFE_MS);
    CHECK_EQ_U64(test, world.sizes, 1u);
    CHECK_EQ_U64(test, world.done, 0u);
    world = (state_world){.states = {DISK_WHOLE, DISK_WHOLE}};
    CHECK(test, state_run(3600u));
    CHECK_EQ_U64(test, world.sizes, 2u);
    CHECK_EQ_U64(test, world.done, 1u);
}

static void t_state_of_no_measurement_is_no_size(ctest_t *test) {
    world = (state_world){.refuse = true};
    CHECK(test, state_run(3600u));
    CHECK_EQ_U64(test, world.measured, 2u);
    CHECK_EQ_U64(test, world.sizes, 0u);
    CHECK_EQ_U64(test, world.done, 0u);
}

static bool state_two_roots(uint32_t in_first, uint32_t in_second) {
    static char program[] = "factory-disk";
    static char command[] = "watch";
    static char seconds[] = "0";
    static char none[] = "none";
    static char first[] = "/srv/r0:0:1";
    static char second[] = "/srv/r1:0:1";
    char *words[] = {program, command, seconds, none, first, second};
    world = (state_world){.many = {in_first, in_second}};
    return disk_watch_cli_parse(6, words, &state_args) &&
           disk_watch_run(&state_args, &state_ops, &world, &state_plan) == DISK_WATCH_EXIT_OK;
}

static void t_state_more_folders_than_lines(ctest_t *test) {
    CHECK(test, state_two_roots(200u, 56u));
    CHECK_EQ_U64(test, world.found, 256u);
    CHECK_EQ_U64(test, world.done, 1u);
    CHECK(test, state_two_roots(200u, 57u));
    CHECK_EQ_U64(test, world.found_in[0], 200u);
    CHECK_EQ_U64(test, world.found_in[1], 56u);
    CHECK_EQ_U64(test, world.done, 0u);
}

CTEST_SUITE("disk_watch_state",
            {"more_folders_than_lines", t_state_more_folders_than_lines},
            {"left_out_is_never_measured", t_state_left_out_is_never_measured},
            {"of_a_walk_is_carried", t_state_of_a_walk_is_carried},
            {"cut_by_the_end_of_the_life", t_state_cut_by_the_end_of_the_life},
            {"of_no_measurement_is_no_size", t_state_of_no_measurement_is_no_size})
