#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "apps/factory/disk_watch/disk_watch_plan.h"
#include "ctest/ctest.h"
#include "lib/fmt/diskline/diskline.h"

extern char *mkdtemp(char *template_name);

enum {
    HOLD_OUT_CAP = 16384,
    HOLD_MAX_FOLDERS = 16,
    HOLD_MAX_ITEMS = 8,
    HOLD_GIB = 1073741824,
    HOLD_BRAKE_FILES = 400,
    HOLD_BRAKE_STEP_MS = 5,
    HOLD_BRAKE_LIMIT_MS = 600000,
    HOLD_PATH_MAX = 256
};

typedef struct hold_folder_t {
    uint8_t root;
    char name[32];
    uint8_t name_len;
    uint64_t ino;
} hold_folder_t;

typedef struct hold_ctx_t {
    uint64_t now_ms;
    uint64_t drop_at_ms;
    bool drop_done;
    uint64_t calm_at_ms;
    uint32_t pressure_high;
    uint32_t pressure_low;
    uint32_t list_calls;
    uint32_t measure_calls;
    uint32_t pressure_calls;
    uint64_t measured_nums[HOLD_MAX_ITEMS];
    uint32_t measured_high[HOLD_MAX_ITEMS];
    uint64_t root_free;
    uint64_t root_size;
    uint32_t folder_count;
    hold_folder_t folders[HOLD_MAX_FOLDERS];
    uint32_t out_len;
    char out_buf[HOLD_OUT_CAP];
    uint32_t free_lines;
    uint32_t size_lines;
    uint32_t gone_lines;
    uint32_t end_lines;
    uint8_t last_done;
} hold_ctx_t;

typedef struct hold_brake_t {
    uint64_t now_ms;
    uint64_t worked_ms;
    uint64_t rested_ms;
    uint32_t pressure;
} hold_brake_t;

static disk_watch_args_t hold_args;
static disk_watch_state_t hold_state;
static hold_ctx_t hold_ctx;
static disk_walk_room_t hold_room;
static diskline hold_line;
static char hold_list_buf[1536];
static char hold_sec_buf[16];
static char hold_root_buf[32];
static char hold_prog[] = "factory-disk";
static char hold_cmd[] = "watch";
static char hold_dir[HOLD_PATH_MAX];
static char hold_file_path[HOLD_PATH_MAX];

static void hold_reset(uint32_t high, uint32_t low, uint64_t calm_at_ms) {
    memset(&hold_ctx, 0, sizeof hold_ctx);
    hold_ctx.pressure_high = high;
    hold_ctx.pressure_low = low;
    hold_ctx.calm_at_ms = calm_at_ms;
    hold_ctx.root_size = 100ULL * HOLD_GIB;
    hold_ctx.root_free = 50ULL * HOLD_GIB;
}

static void hold_add_folder(const char *name, uint64_t ino) {
    hold_folder_t *slot = &hold_ctx.folders[hold_ctx.folder_count++];
    size_t len = strlen(name);
    slot->root = 0u;
    memcpy(slot->name, name, len);
    slot->name[len] = '\0';
    slot->name_len = len & UINT8_MAX;
    slot->ino = ino;
}

static uint64_t hold_fake_now(void *ctx) {
    const hold_ctx_t *fake = ctx;
    return fake->now_ms;
}

static void hold_fake_rest(void *ctx, uint64_t millis) {
    hold_ctx_t *fake = ctx;
    fake->now_ms += millis;
    if (fake->drop_at_ms > 0u && !fake->drop_done && fake->now_ms >= fake->drop_at_ms) {
        fake->root_free -= (uint64_t)HOLD_GIB;
        fake->drop_done = true;
    }
}

static bool hold_fake_check(void *ctx) {
    return ctx != NULL;
}

static bool hold_fake_write(void *ctx, const char *data, size_t len) {
    hold_ctx_t *fake = ctx;
    core_str_t slice = {data, len};
    if (fake->out_len + len <= HOLD_OUT_CAP) {
        memcpy(fake->out_buf + fake->out_len, data, len);
        fake->out_len += len & UINT32_MAX;
    }
    if (!diskline_read(slice, &hold_line)) {
        return false;
    }
    fake->free_lines += hold_line.kind == DISKLINE_FREE ? 1u : 0u;
    fake->size_lines += hold_line.kind == DISKLINE_SIZE ? 1u : 0u;
    fake->gone_lines += hold_line.kind == DISKLINE_GONE ? 1u : 0u;
    fake->end_lines += hold_line.kind == DISKLINE_END ? 1u : 0u;
    if (hold_line.kind == DISKLINE_END) {
        fake->last_done = hold_line.done;
    }
    return true;
}

static bool hold_fake_stat(void *ctx, const disk_watch_root_t *root, disk_watch_root_info_t *info) {
    const hold_ctx_t *fake = ctx;
    (void)root;
    info->readable = true;
    info->dev = 42u;
    info->ino = 99u;
    info->free_bytes = fake->root_free;
    info->size_bytes = fake->root_size;
    return true;
}

static bool hold_fake_list(void *ctx, const disk_watch_list_req_t *req) {
    hold_ctx_t *fake = ctx;
    fake->list_calls++;
    for (uint32_t idx = 0u; idx < fake->folder_count; idx++) {
        disk_watch_entry_t entry = {
            fake->folders[idx].name, fake->folders[idx].name_len, 42u, fake->folders[idx].ino,
        };
        if (!req->ops->handle(req->cb_ctx, &entry)) {
            break;
        }
    }
    return true;
}

static bool hold_fake_measure(void *ctx, const disk_watch_measure_req_t *req, disk_result_t *result) {
    hold_ctx_t *fake = ctx;
    if (fake->measure_calls < HOLD_MAX_ITEMS) {
        fake->measured_nums[fake->measure_calls] = disk_watch_fnv1a(req->root->path, req->root->path_len, req->name, req->name_len);
        fake->measured_high[fake->measure_calls] = req->tick_ctx != NULL ? req->tick_ctx->active_pressure_high : 0u;
    }
    fake->measure_calls++;
    result->bytes = 8192u;
    result->rebuild = 2048u;
    result->entries = 3u;
    result->newest_us = 1700000000000000;
    result->state = DISK_WHOLE;
    return true;
}

static uint32_t hold_fake_pressure(void *ctx) {
    hold_ctx_t *fake = ctx;
    fake->pressure_calls++;
    if (fake->calm_at_ms > 0u && fake->now_ms >= fake->calm_at_ms) {
        return fake->pressure_low;
    }
    return fake->pressure_high;
}

static const disk_watch_ops_t hold_ops = {
    hold_fake_now, hold_fake_rest, hold_fake_check, hold_fake_write,
    hold_fake_stat, hold_fake_list, hold_fake_measure,
};

static int32_t hold_run(void) {
    disk_watch_cfg_t cfg = {&hold_args, &hold_ops, &hold_ctx, hold_fake_pressure};
    return disk_watch_run_held(&cfg, &hold_state);
}

static bool hold_parse(uint32_t seconds, const char *list_text) {
    char *words[] = {hold_prog, hold_cmd, hold_sec_buf, hold_list_buf, hold_root_buf};
    int sec_len = snprintf(hold_sec_buf, sizeof hold_sec_buf, "%u", seconds);
    int list_len = snprintf(hold_list_buf, sizeof hold_list_buf, "%s", list_text);
    int root_len = snprintf(hold_root_buf, sizeof hold_root_buf, "/srv/r0:0:0");
    return sec_len > 0 && list_len > 0 && root_len > 0 && disk_watch_cli_parse(5, words, &hold_args);
}

static bool hold_append_item(size_t *pos, const char *name, uint32_t limit_sec, bool urgent) {
    uint64_t num = disk_watch_fnv1a("/srv/r0", 7u, name, strlen(name));
    int wrote = snprintf(hold_list_buf + *pos, sizeof hold_list_buf - *pos, "%s0-%016llx-%u%s",
                         *pos == 0u ? "" : ".", (unsigned long long)num, limit_sec, urgent ? "-now" : "");
    if (wrote <= 0 || *pos + (size_t)wrote >= sizeof hold_list_buf) {
        return false;
    }
    *pos += (size_t)wrote;
    return true;
}

static uint64_t hold_brake_now(void *ctx) {
    hold_brake_t *clock = ctx;
    clock->now_ms += HOLD_BRAKE_STEP_MS;
    clock->worked_ms += HOLD_BRAKE_STEP_MS;
    return clock->now_ms;
}

static void hold_brake_rest(void *ctx, uint64_t millis) {
    hold_brake_t *clock = ctx;
    clock->now_ms += millis;
    clock->rested_ms += millis;
}

static uint32_t hold_brake_pressure(void *ctx) {
    const hold_brake_t *clock = ctx;
    return clock->pressure;
}

static const disk_walk_sys_t hold_brake_sys = {hold_brake_now, hold_brake_rest, hold_brake_pressure};

static bool hold_brake_file(int32_t idx, bool make) {
    int wrote = snprintf(hold_file_path, sizeof hold_file_path, "%s/item%d", hold_dir, idx);
    if (wrote <= 0 || (size_t)wrote >= sizeof hold_file_path) {
        return false;
    }
    if (!make) {
        return unlink(hold_file_path) == 0;
    }
    int desc = open(hold_file_path, O_WRONLY | O_CREAT | O_EXCL, (mode_t)0600);
    return desc >= 0 && close(desc) == 0;
}

static bool hold_dir_made(void) {
    const char *base = getenv("TMPDIR");
    return snprintf(hold_dir, sizeof hold_dir, "%s/dw-hold-XXXXXX", base != NULL ? base : "/tmp") > 0 && mkdtemp(hold_dir) != NULL;
}

static void hold_brake_run(ctest_t *test, hold_brake_t *clock, uint32_t high_limit) {
    static disk_result_t result;
    disk_walk_cfg_t cfg = {&hold_room, &hold_brake_sys, clock, HOLD_BRAKE_LIMIT_MS};
    bool files_ok = true;
    CHECK(test, hold_dir_made());
    for (int32_t idx = 0; idx < HOLD_BRAKE_FILES; idx++) {
        files_ok = hold_brake_file(idx, true) && files_ok;
    }
    CHECK(test, files_ok);
    disk_walk_measure_high(&cfg, hold_dir, &result, high_limit);
    CHECK_EQ_U64(test, result.state, DISK_WHOLE);
    CHECK_EQ_U64(test, result.entries, HOLD_BRAKE_FILES + 1);
    files_ok = true;
    for (int32_t idx = 0; idx < HOLD_BRAKE_FILES; idx++) {
        files_ok = hold_brake_file(idx, false) && files_ok;
    }
    CHECK(test, files_ok && rmdir(hold_dir) == 0);
}

static void t_hold_pressure_9_and_10(ctest_t *test) {
    char spec[64];
    size_t pos = 0u;
    hold_reset(9u, 9u, 0u);
    hold_add_folder("alpha", 101u);
    CHECK(test, hold_append_item(&pos, "alpha", 60u, false));
    CHECK(test, snprintf(spec, sizeof spec, "%s", hold_list_buf) > 0 && hold_parse(0u, spec));
    CHECK_EQ_I64(test, hold_run(), 0);
    CHECK_EQ_U64(test, hold_ctx.now_ms, 0u);
    CHECK_EQ_U64(test, hold_ctx.list_calls, 1u);
    CHECK_EQ_U64(test, hold_ctx.measure_calls, 1u);
    CHECK_EQ_U64(test, hold_ctx.size_lines, 1u);
    CHECK_EQ_U64(test, hold_ctx.last_done, 1u);
    hold_reset(10u, 10u, 0u);
    hold_ctx.drop_at_ms = 120000u;
    hold_add_folder("alpha", 101u);
    CHECK(test, hold_parse(180u, spec));
    CHECK_EQ_I64(test, hold_run(), 0);
    CHECK_EQ_U64(test, hold_ctx.list_calls, 0u);
    CHECK_EQ_U64(test, hold_ctx.measure_calls, 0u);
    CHECK_EQ_U64(test, hold_ctx.size_lines, 0u);
    CHECK_EQ_U64(test, hold_ctx.free_lines, 2u);
    CHECK_EQ_U64(test, hold_ctx.last_done, 0u);
}

static void t_hold_pressure_drops_after_three_min(ctest_t *test) {
    char spec[64];
    size_t pos = 0u;
    hold_reset(40u, 0u, 180000u);
    hold_add_folder("alpha", 101u);
    CHECK(test, hold_append_item(&pos, "alpha", 60u, false));
    CHECK(test, snprintf(spec, sizeof spec, "%s", hold_list_buf) > 0 && hold_parse(600u, spec));
    CHECK_EQ_I64(test, hold_run(), 0);
    CHECK_EQ_U64(test, hold_ctx.measure_calls, 1u);
    CHECK_EQ_U64(test, hold_ctx.size_lines, 1u);
    CHECK_EQ_U64(test, hold_ctx.last_done, 1u);
    CHECK_EQ_U64(test, hold_ctx.now_ms, 600000u);
    CHECK(test, hold_ctx.pressure_calls >= 4u);
}

static void t_hold_pressure_never_ends(ctest_t *test) {
    char spec[64];
    size_t pos = 0u;
    hold_reset(40u, 40u, 0u);
    hold_add_folder("alpha", 101u);
    CHECK(test, hold_append_item(&pos, "alpha", 60u, false));
    CHECK(test, snprintf(spec, sizeof spec, "%s", hold_list_buf) > 0 && hold_parse(900u, spec));
    CHECK_EQ_I64(test, hold_run(), 0);
    CHECK_EQ_U64(test, hold_ctx.now_ms, 900000u);
    CHECK_EQ_U64(test, hold_ctx.measure_calls, 0u);
    CHECK_EQ_U64(test, hold_ctx.list_calls, 0u);
    CHECK_EQ_U64(test, hold_ctx.last_done, 0u);
    hold_reset(40u, 40u, 0u);
    hold_add_folder("alpha", 101u);
    CHECK(test, hold_parse(0u, spec));
    CHECK_EQ_I64(test, hold_run(), 0);
    CHECK_EQ_U64(test, hold_ctx.now_ms, 0u);
    CHECK_EQ_U64(test, hold_ctx.measure_calls, 0u);
    CHECK_EQ_U64(test, hold_ctx.list_calls, 0u);
    CHECK_EQ_U64(test, hold_ctx.last_done, 0u);
}

static void t_hold_urgent_under_pressure(ctest_t *test) {
    char spec[128];
    size_t pos = 0u;
    hold_reset(40u, 40u, 0u);
    hold_add_folder("stay", 101u);
    hold_add_folder("fast", 102u);
    CHECK(test, hold_append_item(&pos, "stay", 60u, false));
    CHECK(test, hold_append_item(&pos, "fast", 60u, true));
    CHECK(test, hold_append_item(&pos, "miss", 60u, false));
    CHECK(test, snprintf(spec, sizeof spec, "%s", hold_list_buf) > 0 && hold_parse(900u, spec));
    CHECK_EQ_I64(test, hold_run(), 0);
    CHECK_EQ_U64(test, hold_ctx.now_ms, 900000u);
    CHECK_EQ_U64(test, hold_ctx.measure_calls, 1u);
    CHECK_EQ_U64(test, hold_ctx.measured_nums[0], disk_watch_fnv1a("/srv/r0", 7u, "fast", 4u));
    CHECK_EQ_U64(test, hold_ctx.size_lines, 1u);
    CHECK_EQ_U64(test, hold_ctx.gone_lines, 0u);
    CHECK_EQ_U64(test, hold_ctx.last_done, 0u);
    CHECK_EQ_U64(test, hold_ctx.list_calls, 1u);
}

static void t_hold_urgent_order(ctest_t *test) {
    char spec[256];
    size_t pos = 0u;
    hold_reset(0u, 0u, 0u);
    hold_add_folder("one", 101u);
    hold_add_folder("two", 102u);
    hold_add_folder("three", 103u);
    hold_add_folder("four", 104u);
    CHECK(test, hold_append_item(&pos, "one", 60u, false));
    CHECK(test, hold_append_item(&pos, "two", 60u, true));
    CHECK(test, hold_append_item(&pos, "three", 60u, false));
    CHECK(test, hold_append_item(&pos, "four", 60u, true));
    CHECK(test, snprintf(spec, sizeof spec, "%s", hold_list_buf) > 0 && hold_parse(0u, spec));
    CHECK_EQ_I64(test, hold_run(), 0);
    CHECK_EQ_U64(test, hold_ctx.measure_calls, 4u);
    CHECK_EQ_U64(test, hold_ctx.measured_nums[0], disk_watch_fnv1a("/srv/r0", 7u, "two", 3u));
    CHECK_EQ_U64(test, hold_ctx.measured_nums[1], disk_watch_fnv1a("/srv/r0", 7u, "four", 4u));
    CHECK_EQ_U64(test, hold_ctx.measured_nums[2], disk_watch_fnv1a("/srv/r0", 7u, "one", 3u));
    CHECK_EQ_U64(test, hold_ctx.measured_nums[3], disk_watch_fnv1a("/srv/r0", 7u, "three", 5u));
    CHECK_EQ_U64(test, hold_ctx.last_done, 1u);
}

static void t_hold_urgent_brake_rests(ctest_t *test) {
    char spec[64];
    size_t pos = 0u;
    hold_brake_t busy = {.pressure = 10u};
    hold_brake_t calm = {.pressure = 9u};
    hold_brake_t other = {.pressure = 19u};
    hold_reset(40u, 40u, 0u);
    hold_add_folder("fast", 101u);
    CHECK(test, hold_append_item(&pos, "fast", 60u, true));
    CHECK(test, snprintf(spec, sizeof spec, "%s", hold_list_buf) > 0 && hold_parse(0u, spec));
    CHECK_EQ_I64(test, hold_run(), 0);
    CHECK_EQ_U64(test, hold_ctx.measured_high[0], 10u);
    hold_brake_run(test, &busy, hold_ctx.measured_high[0]);
    CHECK(test, busy.rested_ms * 10u >= busy.worked_ms * 28u);
    hold_brake_run(test, &calm, hold_ctx.measured_high[0]);
    CHECK(test, calm.rested_ms <= calm.worked_ms);
    hold_brake_run(test, &other, 0u);
    CHECK(test, other.rested_ms <= other.worked_ms);
}

static void hold_check_thirty_two_now(ctest_t *test) {
    size_t pos = 0u;
    for (uint32_t idx = 0u; idx < 32u; idx++) {
        int wrote = snprintf(hold_list_buf + pos, sizeof hold_list_buf - pos, "%s0-%016x-10-now", idx == 0u ? "" : ".", idx + 1u);
        CHECK(test, wrote > 0);
        pos += (size_t)wrote;
    }
    char *words[] = {hold_prog, hold_cmd, hold_sec_buf, hold_list_buf, hold_root_buf};
    CHECK(test, disk_watch_cli_parse(5, words, &hold_args));
    CHECK_EQ_U64(test, hold_args.item_count, 32u);
    CHECK(test, hold_args.items[31].urgent);
}

static void t_hold_parse_now_suffix(ctest_t *test) {
    static const char *const bad_items[] = {
        "0-0000000000000001-10-NOW",
        "0-0000000000000001-10-now-now",
        "0-0000000000000001-10-",
        "0-0000000000000001-10-no",
        "0-0000000000000001--now",
        "0-0000000000000001-10-other",
    };
    CHECK(test, hold_parse(0u, "0-0000000000000001-10-now"));
    CHECK(test, hold_args.items[0].urgent);
    CHECK_EQ_U64(test, hold_args.items[0].limit_sec, 10u);
    CHECK(test, hold_parse(0u, "0-0000000000000001-10"));
    CHECK(test, !hold_args.items[0].urgent);
    for (uint32_t idx = 0u; idx < sizeof bad_items / sizeof bad_items[0]; idx++) {
        CHECK(test, !hold_parse(0u, bad_items[idx]));
    }
    hold_check_thirty_two_now(test);
}

static uint32_t hold_parse_avg60(const char *text) {
    if (text == NULL) {
        return disk_pace_parse_pressure_avg60(NULL, 0u);
    }
    return disk_pace_parse_pressure_avg60(text, strlen(text));
}

static void t_hold_parse_pressure_avg60(ctest_t *test) {
    const char *normal =
        "some avg10=12.34 avg60=5.67 avg300=1.23 total=987654\n"
        "full avg10=99.00 avg60=88.00 avg300=77.00 total=123456\n";
    const char *only_full = "full avg10=50.00 avg60=42.00 avg300=10.00 total=10\n";
    const char *no_avg60 = "some avg10=12.34 avg300=1.23 total=99\nfull avg60=50.00\n";
    const char *exact_100 = "some avg10=0.00 avg60=100.00 avg300=0.00 total=1\n";
    const char *over_100 = "some avg10=0.00 avg60=100.01 avg300=0.00 total=1\n";
    CHECK_EQ_U64(test, hold_parse_avg60(normal), 5u);
    CHECK_EQ_U64(test, hold_parse_avg60(only_full), 0u);
    CHECK_EQ_U64(test, hold_parse_avg60(no_avg60), 0u);
    CHECK_EQ_U64(test, hold_parse_avg60(exact_100), 100u);
    CHECK_EQ_U64(test, hold_parse_avg60(over_100), 0u);
    CHECK_EQ_U64(test, hold_parse_avg60("some avg10=1.00 avg60=42"), 0u);
    CHECK_EQ_U64(test, hold_parse_avg60("some avg10=1.00 avg60=42."), 0u);
    CHECK_EQ_U64(test, hold_parse_avg60("some avg10=1.00 avg60="), 0u);
    CHECK_EQ_U64(test, hold_parse_avg60(""), 0u);
    CHECK_EQ_U64(test, hold_parse_avg60(NULL), 0u);
    CHECK_EQ_U64(test, disk_pace_parse_pressure(normal, strlen(normal)), 12u);
}

CTEST_SUITE("disk_watch_hold",
            {"pressure_9_and_10", t_hold_pressure_9_and_10},
            {"pressure_drops_after_three_min", t_hold_pressure_drops_after_three_min},
            {"pressure_never_ends", t_hold_pressure_never_ends},
            {"urgent_under_pressure", t_hold_urgent_under_pressure},
            {"urgent_order", t_hold_urgent_order},
            {"urgent_brake_rests", t_hold_urgent_brake_rests},
            {"parse_now_suffix", t_hold_parse_now_suffix},
            {"parse_pressure_avg60", t_hold_parse_pressure_avg60})
