#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/factory/disk_watch/disk_watch_plan.h"
#include "ctest/ctest.h"

enum {
    STATE_LIFE_MS = 3600000,
    STATE_FIRST_MS = 100000,
    STATE_WORDS = 5,
    STATE_LIST_MAX = 128,
    STATE_CAP_BUF = 65536
};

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
static char state_cap_buf[STATE_CAP_BUF];
static char state_long_args[DISK_WATCH_ROOT_MAX][80];
static char state_long_paths[DISK_WATCH_ROOT_MAX][DISK_WATCH_PATH_MAX + 1];
static uint32_t state_cap_len;
static uint64_t state_cap_now;
static uint64_t state_cap_free[DISK_WATCH_ROOT_MAX];
static bool state_cap_ok[DISK_WATCH_ROOT_MAX];
static uint32_t state_cap_looks;
static diskline state_cap_line;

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
        more = req->ops->handle(req->cb_ctx, &entry);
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
    if (req->ops->handle(req->cb_ctx, &first)) {
        (void)req->ops->handle(req->cb_ctx, &second);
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

static bool state_cap_write(void *ctx, const char *data, size_t len) {
    (void)ctx;
    if (state_cap_len + len > STATE_CAP_BUF) {
        return false;
    }
    memcpy(state_cap_buf + state_cap_len, data, len);
    state_cap_len += len & UINT32_MAX;
    return true;
}

static uint64_t state_cap_now_fn(void *ctx) {
    (void)ctx;
    return state_cap_now;
}

static void state_cap_rest_fn(void *ctx, uint64_t millis) {
    (void)ctx;
    state_cap_now += millis;
    state_cap_looks++;
    for (uint32_t idx = 0u; idx < DISK_WATCH_ROOT_MAX; idx++) {
        uint64_t step = 2ULL * 1073741824ULL;
        state_cap_free[idx] = state_cap_free[idx] >= step ? state_cap_free[idx] - step : 9000000000000000000ULL;
    }
}

static bool state_cap_root_fn(void *ctx, const disk_watch_root_t *root, disk_watch_root_info_t *info) {
    uint32_t idx = (uint32_t)(root - state_args.roots);
    (void)ctx;
    if (idx >= state_args.root_count || !state_cap_ok[idx]) {
        *info = (disk_watch_root_info_t){.readable = false};
        return false;
    }
    *info = (disk_watch_root_info_t){
        .readable = true,
        .dev = 10u + idx,
        .ino = 20u + idx,
        .free_bytes = state_cap_free[idx],
        .size_bytes = 9000000000000000000ULL,
    };
    return true;
}

static const disk_watch_ops_t state_cap_ops = {
    state_cap_now_fn, state_cap_rest_fn, state_listener, state_cap_write, state_cap_root_fn, state_folders, state_measure,
};

static void state_cap_reset(void) {
    state_cap_len = 0u;
    state_cap_now = 0u;
    state_cap_looks = 0u;
    for (uint32_t idx = 0u; idx < DISK_WATCH_ROOT_MAX; idx++) {
        state_cap_free[idx] = 9000000000000000000ULL;
        state_cap_ok[idx] = true;
    }
}

static bool state_cap_match_path(const diskline *line, const char *want, size_t len) {
    return line->path_len == len && memcmp(line->path, want, len) == 0;
}

static uint32_t state_cap_check_two_free(ctest_t *test, const diskline *line) {
    if (line->kind != DISKLINE_FREE) {
        return 0u;
    }
    if (line->root == 0u) {
        CHECK_EQ_U64(test, line->state, DISKLINE_STATE_WHOLE);
        CHECK(test, state_cap_match_path(line, "/srv/r0", 7u));
        return 1u;
    }
    if (line->root == 1u) {
        CHECK_EQ_U64(test, line->state, DISKLINE_STATE_UNREAD);
        CHECK(test, state_cap_match_path(line, "/srv/r1", 7u));
        return 1u;
    }
    return 0u;
}

static void t_state_free_paths_two_roots(ctest_t *test) {
    static char program[] = "factory-disk";
    static char command[] = "watch";
    static char seconds[] = "0";
    static char none[] = "none";
    static char first[] = "/srv/r0:0:0";
    static char second[] = "/srv/r1:0:0";
    char *words[] = {program, command, seconds, none, first, second};
    core_str_t rest;
    core_str_t piece;
    uint32_t seen_free = 0u;
    state_cap_reset();
    state_cap_ok[1] = false;
    CHECK(test, disk_watch_cli_parse(6, words, &state_args));
    CHECK_EQ_I64(test, disk_watch_run(&state_args, &state_cap_ops, &world, &state_plan), DISK_WATCH_EXIT_OK);
    rest = (core_str_t){state_cap_buf, state_cap_len};
    while (rest.len > 0u && diskline_next(&rest, &piece)) {
        CHECK(test, diskline_read(piece, &state_cap_line));
        seen_free += state_cap_check_two_free(test, &state_cap_line);
    }
    CHECK_EQ_U64(test, seen_free, 2u);
}

static void t_state_the_top_of_a_disk_is_a_place(ctest_t *test) {
    static char program[] = "factory-disk";
    static char command[] = "watch";
    static char seconds[] = "0";
    static char none[] = "none";
    static char top[] = "/:20:0";
    char *words[] = {program, command, seconds, none, top};
    core_str_t rest;
    core_str_t piece;
    state_cap_reset();
    CHECK(test, disk_watch_cli_parse(5, words, &state_args));
    CHECK_EQ_I64(test, disk_watch_run(&state_args, &state_cap_ops, &world, &state_plan), DISK_WATCH_EXIT_OK);
    rest = (core_str_t){state_cap_buf, state_cap_len};
    CHECK(test, diskline_next(&rest, &piece) && diskline_read(piece, &state_cap_line));
    CHECK_EQ_I64(test, state_cap_line.kind, DISKLINE_FREE);
    CHECK(test, state_cap_match_path(&state_cap_line, "/", 1u));
}

static bool state_cap_prepare_eight(char *words[]) {
    static char program[] = "factory-disk";
    static char command[] = "watch";
    static char seconds[] = "3600";
    static char none[] = "none";
    words[0] = program;
    words[1] = command;
    words[2] = seconds;
    words[3] = none;
    for (uint32_t idx = 0u; idx < DISK_WATCH_ROOT_MAX; idx++) {
        memset(state_long_paths[idx], ' ', DISK_WATCH_PATH_MAX);
        state_long_paths[idx][0] = '/';
        state_long_paths[idx][1] = (char)('a' + idx);
        state_long_paths[idx][DISK_WATCH_PATH_MAX] = '\0';
        (void)snprintf(state_long_args[idx], sizeof state_long_args[idx], "%s:100000:0", state_long_paths[idx]);
        words[4u + idx] = state_long_args[idx];
    }
    return disk_watch_cli_parse(12, words, &state_args);
}

static void t_state_cap_eight_roots_64(ctest_t *test) {
    char *words[12];
    core_str_t rest;
    core_str_t piece;
    uint32_t free_seen = 0u;
    diskline_kind last_kind = DISKLINE_NONE;
    state_cap_reset();
    CHECK(test, state_cap_prepare_eight(words));
    CHECK_EQ_I64(test, disk_watch_run(&state_args, &state_cap_ops, &world, &state_plan), DISK_WATCH_EXIT_OK);
    CHECK(test, state_cap_len <= DISK_WATCH_OUT_HARD_MAX - DISKLINE_LONGEST_FREE && state_cap_len > 59000u);
    rest = (core_str_t){state_cap_buf, state_cap_len};
    while (rest.len > 0u && diskline_next(&rest, &piece)) {
        CHECK(test, diskline_read(piece, &state_cap_line));
        last_kind = state_cap_line.kind;
        if (state_cap_line.kind == DISKLINE_FREE) {
            CHECK(test, state_cap_match_path(&state_cap_line, state_long_paths[state_cap_line.root], DISK_WATCH_PATH_MAX));
            free_seen++;
        }
    }
    CHECK(test, free_seen >= DISK_WATCH_ROOT_MAX);
    CHECK_EQ_I64(test, last_kind, DISKLINE_END);
    CHECK_EQ_U64(test, state_cap_line.root, DISK_WATCH_ROOT_MAX - 1u);
    CHECK_EQ_U64(test, state_cap_line.done, 0u);
}

CTEST_SUITE("disk_watch_state",
            {"more_folders_than_lines", t_state_more_folders_than_lines},
            {"left_out_is_never_measured", t_state_left_out_is_never_measured},
            {"of_a_walk_is_carried", t_state_of_a_walk_is_carried},
            {"cut_by_the_end_of_the_life", t_state_cut_by_the_end_of_the_life},
            {"of_no_measurement_is_no_size", t_state_of_no_measurement_is_no_size},
            {"free_paths_two_roots", t_state_free_paths_two_roots},
            {"the_top_of_a_disk_is_a_place", t_state_the_top_of_a_disk_is_a_place},
            {"cap_eight_roots_64", t_state_cap_eight_roots_64})
