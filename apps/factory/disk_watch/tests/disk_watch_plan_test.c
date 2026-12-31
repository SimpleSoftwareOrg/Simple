#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/factory/disk_watch/disk_watch_plan.h"
#include "ctest/ctest.h"
#include "lib/fmt/diskline/diskline.h"

enum {
    PLAN_OUT_CAP = 65536,
    PLAN_MAX_FOLDERS = 320,
    PLAN_MAX_ITEMS = 32
};

typedef struct plan_fake_folder_t {
    uint8_t root;
    char name[49];
    uint8_t name_len;
    uint64_t ino;
} plan_fake_folder_t;

typedef struct plan_fake_ctx_t {
    uint64_t now_ms;
    uint64_t step_free_delta;
    bool wander_mode;
    bool drop_mid_folder;
    bool drop_at_start;
    bool restore_after_drop;
    bool dropped_once;
    bool check_out_ok;
    int32_t hangup_after_write;
    int32_t fail_write_at;
    int32_t write_count;
    uint32_t free_calls;
    uint32_t tick_looks;
    uint32_t measure_count;
    uint32_t measure_root_idx;
    uint64_t measured_numbers[PLAN_MAX_ITEMS];
    uint64_t measured_limits[PLAN_MAX_ITEMS];
    uint64_t folder_duration_ms;
    uint64_t folder_tick_ms;
    uint64_t mid_drop_ms;
    bool mid_drop_done;
    bool mid_unmount;
    bool mid_unmount_done;
    disk_state_t folder_state;
    uint64_t root_dev[DISK_WATCH_ROOT_MAX];
    uint64_t root_ino[DISK_WATCH_ROOT_MAX];
    uint64_t root_free[DISK_WATCH_ROOT_MAX];
    uint64_t root_size[DISK_WATCH_ROOT_MAX];
    bool root_ok[DISK_WATCH_ROOT_MAX];
    uint32_t folder_count;
    plan_fake_folder_t folders[PLAN_MAX_FOLDERS];
    uint32_t out_len;
    char out_buf[PLAN_OUT_CAP];
    bool size_seen_after_free;
    uint32_t free_line_count;
    uint32_t size_line_count;
    uint32_t found_line_count;
    uint32_t end_line_count;
    uint64_t last_free_val;
    bool saw_bad_dev_state0;
    bool current_dev_wrong;
} plan_fake_ctx_t;

static const uint64_t PLAN_HUGE = 9000000000000000000ULL;
static disk_watch_args_t plan_args;
static disk_watch_state_t plan_state;
static plan_fake_ctx_t plan_ctx;
static char plan_list_str[1024];
static char plan_roots_str[DISK_WATCH_ROOT_MAX][32];
static char plan_sec_str[16];
static char plan_prog[] = "factory-disk";
static char plan_cmd[] = "watch";
static char plan_none[] = "none";
static diskline plan_parsed;

static void plan_ctx_reset(void) {
    memset(&plan_ctx, 0, sizeof plan_ctx);
    plan_ctx.check_out_ok = true;
    plan_ctx.fail_write_at = -1;
    plan_ctx.hangup_after_write = -1;
    plan_ctx.folder_state = DISK_WHOLE;
    for (uint32_t idx = 0u; idx < DISK_WATCH_ROOT_MAX; idx++) {
        plan_ctx.root_ok[idx] = true;
        plan_ctx.root_dev[idx] = 100u + idx;
        plan_ctx.root_ino[idx] = 1000u + idx;
        plan_ctx.root_size[idx] = 100ULL * 1073741824ULL;
        plan_ctx.root_free[idx] = 50ULL * 1073741824ULL;
    }
}

static uint64_t plan_fake_now(void *ctx) {
    plan_fake_ctx_t *fake = (plan_fake_ctx_t *)ctx;
    return fake->now_ms;
}

static void plan_fake_rest(void *ctx, uint64_t millis) {
    plan_fake_ctx_t *fake = (plan_fake_ctx_t *)ctx;
    fake->now_ms += millis;
    if (fake->restore_after_drop && fake->mid_unmount_done && fake->now_ms >= 120000u) {
        fake->root_dev[0] = 100u;
        fake->current_dev_wrong = false;
    }
    if (fake->wander_mode) {
        uint64_t step = 644245094ULL;
        if ((fake->free_calls & 1u) == 0u) {
            fake->root_free[0] = 50ULL * 1073741824ULL + step;
        } else {
            fake->root_free[0] = 50ULL * 1073741824ULL - step;
        }
    }
    if (fake->step_free_delta > 0u) {
        for (uint32_t idx = 0u; idx < DISK_WATCH_ROOT_MAX; idx++) {
            if (fake->root_free[idx] >= fake->step_free_delta) {
                fake->root_free[idx] -= fake->step_free_delta;
            } else {
                fake->root_free[idx] = fake->root_size[idx];
            }
        }
    }
}

static bool plan_fake_check_out(void *ctx) {
    plan_fake_ctx_t *fake = (plan_fake_ctx_t *)ctx;
    return fake->check_out_ok;
}

static void plan_track_line(plan_fake_ctx_t *fake, const char *data, size_t len) {
    core_str_t slice = {data, len};
    if (!diskline_read(slice, &plan_parsed)) {
        return;
    }
    if (plan_parsed.kind == DISKLINE_FREE) {
        fake->free_line_count++;
        fake->last_free_val = plan_parsed.free_bytes;
        if (fake->current_dev_wrong && plan_parsed.state == 0u) {
            fake->saw_bad_dev_state0 = true;
        }
    } else if (plan_parsed.kind == DISKLINE_FOUND) {
        fake->found_line_count++;
    } else if (plan_parsed.kind == DISKLINE_SIZE) {
        fake->size_line_count++;
        if (fake->free_line_count >= 2u) {
            fake->size_seen_after_free = true;
        }
    } else if (plan_parsed.kind == DISKLINE_END) {
        fake->end_line_count++;
    }
}

static bool plan_fake_write(void *ctx, const char *data, size_t len) {
    plan_fake_ctx_t *fake = (plan_fake_ctx_t *)ctx;
    if (fake->fail_write_at >= 0 && fake->write_count == fake->fail_write_at) {
        return false;
    }
    if (fake->out_len + len <= PLAN_OUT_CAP) {
        memcpy(fake->out_buf + fake->out_len, data, len);
        fake->out_len += (uint32_t)len;
    }
    plan_track_line(fake, data, len);
    fake->write_count++;
    if (fake->hangup_after_write >= 0 && fake->write_count >= fake->hangup_after_write) {
        fake->check_out_ok = false;
    }
    return true;
}

static uint32_t plan_find_root(const disk_watch_root_t *root) {
    for (uint32_t idx = 0u; idx < plan_args.root_count; idx++) {
        if (strcmp(plan_args.roots[idx].path, root->path) == 0) {
            return idx;
        }
    }
    return 0u;
}

static bool plan_fake_root_stat(void *ctx, const disk_watch_root_t *root, disk_watch_root_info_t *info) {
    plan_fake_ctx_t *fake = (plan_fake_ctx_t *)ctx;
    uint32_t idx = plan_find_root(root);
    fake->free_calls++;
    info->readable = fake->root_ok[idx];
    info->dev = fake->root_dev[idx];
    info->ino = fake->root_ino[idx];
    info->free_bytes = info->readable ? fake->root_free[idx] : 0u;
    info->size_bytes = info->readable ? fake->root_size[idx] : 0u;
    return info->readable;
}

static bool plan_fake_list(void *ctx, const disk_watch_list_req_t *req) {
    plan_fake_ctx_t *fake = (plan_fake_ctx_t *)ctx;
    uint32_t ridx = plan_find_root(req->root);
    if (!fake->root_ok[ridx] || fake->root_dev[ridx] != req->root_dev) {
        return false;
    }
    for (uint32_t idx = 0u; idx < fake->folder_count; idx++) {
        if (fake->folders[idx].root != ridx) {
            continue;
        }
        disk_watch_entry_t entry = {
            fake->folders[idx].name, fake->folders[idx].name_len, fake->root_dev[ridx], fake->folders[idx].ino};
        if (!req->ops->handle(req->cb_ctx, &entry)) {
            break;
        }
    }
    return true;
}

static void plan_apply_mid_events(plan_fake_ctx_t *fake, uint64_t elapsed) {
    if (fake->mid_drop_ms > 0u && !fake->mid_drop_done && elapsed >= fake->mid_drop_ms) {
        fake->root_free[0] -= 2ULL * 1073741824ULL;
        fake->mid_drop_done = true;
    }
    if (fake->mid_unmount && !fake->mid_unmount_done && elapsed >= fake->mid_drop_ms) {
        fake->root_dev[0] = 999u;
        fake->current_dev_wrong = true;
        fake->mid_unmount_done = true;
    }
}

static void plan_record_measure(plan_fake_ctx_t *fake, const disk_watch_measure_req_t *req) {
    if (fake->measure_count < PLAN_MAX_ITEMS) {
        fake->measured_numbers[fake->measure_count] = disk_watch_fnv1a(req->root->path, req->root->path_len, req->name, req->name_len);
        fake->measured_limits[fake->measure_count] = req->limit_ms;
    }
    fake->measure_count++;
    fake->measure_root_idx = plan_find_root(req->root);
}

static bool plan_fake_measure(void *ctx, const disk_watch_measure_req_t *req, disk_result_t *result) {
    plan_fake_ctx_t *fake = (plan_fake_ctx_t *)ctx;
    uint64_t tick_step = fake->folder_tick_ms > 0u ? fake->folder_tick_ms : 60000u;
    uint64_t elapsed = 0u;
    plan_record_measure(fake, req);
    uint64_t run_ms = fake->folder_duration_ms;
    bool hit_limit = false;
    if (run_ms >= req->limit_ms && req->limit_ms > 0u) {
        run_ms = req->limit_ms;
        hit_limit = true;
    }
    while (elapsed < run_ms) {
        uint64_t step = run_ms - elapsed < tick_step ? run_ms - elapsed : tick_step;
        fake->now_ms += step;
        elapsed += step;
        plan_apply_mid_events(fake, elapsed);
        if (req->tick_ops != NULL && !req->tick_ops->on_tick(req->tick_ctx)) {
            return false;
        }
    }
    result->bytes = 4096u;
    result->entries = 2u;
    result->rebuild = 1024u;
    result->newest_us = 1700000000123456;
    result->state = hit_limit ? DISK_LEAST_TIME : fake->folder_state;
    return true;
}

static const disk_watch_ops_t plan_ops = {
    plan_fake_now,
    plan_fake_rest,
    plan_fake_check_out,
    plan_fake_write,
    plan_fake_root_stat,
    plan_fake_list,
    plan_fake_measure,
};

static void plan_add_folder(uint8_t root, const char *name, uint64_t ino) {
    plan_fake_folder_t *slot = &plan_ctx.folders[plan_ctx.folder_count++];
    size_t len = strlen(name);
    if (len > 48u) {
        len = 48u;
    }
    slot->root = root;
    memcpy(slot->name, name, len);
    slot->name[len] = '\0';
    slot->name_len = (uint8_t)len;
    slot->ino = ino;
}

static bool plan_parse_one_root(uint32_t seconds, char *list_word, const char *root_word) {
    (void)snprintf(plan_sec_str, sizeof plan_sec_str, "%u", seconds);
    (void)snprintf(plan_roots_str[0], sizeof plan_roots_str[0], "%s", root_word);
    char *words[] = {plan_prog, plan_cmd, plan_sec_str, list_word, plan_roots_str[0]};
    return disk_watch_cli_parse(5, words, &plan_args);
}

static bool plan_read_last_end(diskline *out) {
    core_str_t rest = {plan_ctx.out_buf, plan_ctx.out_len};
    core_str_t line;
    bool got = false;
    while (rest.len > 0u && diskline_next(&rest, &line)) {
        if (!diskline_read(line, out)) {
            return false;
        }
        got = true;
    }
    return got && out->kind == DISKLINE_END;
}

static void t_plan_free_threshold_and_wander(ctest_t *test) {
    diskline end_line;
    plan_ctx_reset();
    CHECK(test, plan_parse_one_root(120u, plan_none, "/srv/r0:0:0"));
    plan_ctx.step_free_delta = 1073741823ULL;
    CHECK_EQ_I64(test, disk_watch_run(&plan_args, &plan_ops, &plan_ctx, &plan_state), 0);
    CHECK_EQ_U64(test, plan_ctx.free_line_count, 1u);
    plan_ctx_reset();
    plan_ctx.step_free_delta = 1073741824ULL;
    CHECK_EQ_I64(test, disk_watch_run(&plan_args, &plan_ops, &plan_ctx, &plan_state), 0);
    CHECK_EQ_U64(test, plan_ctx.free_line_count, 2u);
    plan_ctx_reset();
    CHECK(test, plan_parse_one_root(3600u, plan_none, "/srv/r0:0:0"));
    plan_ctx.wander_mode = true;
    CHECK_EQ_I64(test, disk_watch_run(&plan_args, &plan_ops, &plan_ctx, &plan_state), 0);
    CHECK_EQ_U64(test, plan_ctx.free_line_count, 1u);
    CHECK(test, plan_read_last_end(&end_line) && end_line.done == 1u);
}

static void t_plan_long_folder_looks(ctest_t *test) {
    uint64_t num = disk_watch_fnv1a("/srv/r0", 7u, "big", 3u);
    plan_ctx_reset();
    plan_add_folder(0u, "big", 2001u);
    CHECK(test, snprintf(plan_list_str, sizeof plan_list_str, "0-%016llx-900", (unsigned long long)num) > 0);
    CHECK(test, plan_parse_one_root(0u, plan_list_str, "/srv/r0:0:0"));
    plan_ctx.folder_duration_ms = 600000u;
    plan_ctx.folder_tick_ms = 60000u;
    plan_ctx.mid_drop_ms = 300000u;
    CHECK_EQ_I64(test, disk_watch_run(&plan_args, &plan_ops, &plan_ctx, &plan_state), 0);
    CHECK(test, plan_ctx.free_calls >= 9u && plan_ctx.free_calls <= 13u);
    CHECK_EQ_U64(test, plan_ctx.free_line_count, 2u);
    CHECK_EQ_U64(test, plan_ctx.size_line_count, 1u);
    CHECK(test, plan_ctx.size_seen_after_free);
}

static void t_plan_list_order_and_limits(ctest_t *test) {
    uint64_t first = disk_watch_fnv1a("/srv/r0", 7u, "one", 3u);
    uint64_t second = disk_watch_fnv1a("/srv/r0", 7u, "two", 3u);
    diskline end_line;
    plan_ctx_reset();
    plan_add_folder(0u, "one", 2001u);
    plan_add_folder(0u, "two", 2002u);
    CHECK(test, snprintf(plan_list_str, sizeof plan_list_str, "0-%016llx-120.0-%016llx-240",
                         (unsigned long long)second, (unsigned long long)first) > 0);
    CHECK(test, plan_parse_one_root(0u, plan_list_str, "/srv/r0:0:1"));
    CHECK_EQ_I64(test, disk_watch_run(&plan_args, &plan_ops, &plan_ctx, &plan_state), 0);
    CHECK_EQ_U64(test, plan_ctx.measure_count, 2u);
    CHECK_EQ_U64(test, plan_ctx.measured_numbers[0], second);
    CHECK_EQ_U64(test, plan_ctx.measured_limits[0], 120000u);
    CHECK_EQ_U64(test, plan_ctx.measured_numbers[1], first);
    CHECK_EQ_U64(test, plan_ctx.measured_limits[1], 240000u);
    plan_ctx_reset();
    plan_add_folder(0u, "one", 2001u);
    CHECK(test, plan_parse_one_root(0u, plan_none, "/srv/r0:0:1"));
    CHECK_EQ_I64(test, disk_watch_run(&plan_args, &plan_ops, &plan_ctx, &plan_state), 0);
    CHECK_EQ_U64(test, plan_ctx.now_ms, 0u);
    CHECK_EQ_U64(test, plan_ctx.found_line_count, 1u);
    CHECK(test, plan_read_last_end(&end_line) && end_line.done == 1u);
    plan_ctx_reset();
    CHECK(test, plan_parse_one_root(3600u, plan_none, "/srv/r0:0:0"));
    CHECK_EQ_I64(test, disk_watch_run(&plan_args, &plan_ops, &plan_ctx, &plan_state), 0);
    CHECK_EQ_U64(test, plan_ctx.now_ms, 3600000u);
}

static void t_plan_life_vs_item_limit(ctest_t *test) {
    uint64_t num_a = disk_watch_fnv1a("/srv/r0", 7u, "fast", 4u);
    uint64_t num_b = disk_watch_fnv1a("/srv/r0", 7u, "slow", 4u);
    diskline end_line;
    plan_ctx_reset();
    plan_add_folder(0u, "fast", 2001u);
    plan_add_folder(0u, "slow", 2002u);
    CHECK(test, snprintf(plan_list_str, sizeof plan_list_str, "0-%016llx-3600.0-%016llx-3600",
                         (unsigned long long)num_a, (unsigned long long)num_b) > 0);
    CHECK(test, plan_parse_one_root(0u, plan_list_str, "/srv/r0:0:0"));
    plan_ctx.folder_duration_ms = 3500000u;
    CHECK_EQ_I64(test, disk_watch_run(&plan_args, &plan_ops, &plan_ctx, &plan_state), 0);
    CHECK_EQ_U64(test, plan_ctx.size_line_count, 1u);
    CHECK(test, plan_read_last_end(&end_line) && end_line.done == 0u);
    plan_ctx_reset();
    plan_add_folder(0u, "slow", 2001u);
    CHECK(test, snprintf(plan_list_str, sizeof plan_list_str, "0-%016llx-60", (unsigned long long)num_b) > 0);
    CHECK(test, plan_parse_one_root(0u, plan_list_str, "/srv/r0:0:0"));
    plan_ctx.folder_duration_ms = 90000u;
    CHECK_EQ_I64(test, disk_watch_run(&plan_args, &plan_ops, &plan_ctx, &plan_state), 0);
    CHECK_EQ_U64(test, plan_ctx.size_line_count, 1u);
    CHECK(test, plan_read_last_end(&end_line) && end_line.done == 1u);
}

static void t_plan_unmounted_transitions(ctest_t *test) {
    uint64_t num = disk_watch_fnv1a("/srv/r0", 7u, "dir", 3u);
    diskline end_line;
    plan_ctx_reset();
    plan_add_folder(0u, "dir", 2001u);
    plan_ctx.root_ok[0] = false;
    CHECK(test, snprintf(plan_list_str, sizeof plan_list_str, "0-%016llx-300", (unsigned long long)num) > 0);
    CHECK(test, plan_parse_one_root(0u, plan_list_str, "/srv/r0:0:1:mount"));
    CHECK_EQ_I64(test, disk_watch_run(&plan_args, &plan_ops, &plan_ctx, &plan_state), 0);
    CHECK_EQ_U64(test, plan_ctx.free_line_count, 1u);
    CHECK_EQ_U64(test, plan_ctx.found_line_count, 0u);
    CHECK_EQ_U64(test, plan_ctx.size_line_count, 0u);
    CHECK(test, plan_read_last_end(&end_line) && end_line.done == 0u);
    plan_ctx_reset();
    plan_add_folder(0u, "dir", 2001u);
    plan_ctx.folder_duration_ms = 90000u;
    plan_ctx.mid_drop_ms = 60000u;
    plan_ctx.mid_unmount = true;
    plan_ctx.restore_after_drop = true;
    CHECK(test, plan_parse_one_root(180u, plan_list_str, "/srv/r0:0:0:mount"));
    CHECK_EQ_I64(test, disk_watch_run(&plan_args, &plan_ops, &plan_ctx, &plan_state), 0);
    CHECK_EQ_U64(test, plan_ctx.size_line_count, 0u);
    CHECK(test, !plan_ctx.saw_bad_dev_state0);
    CHECK_EQ_U64(test, plan_ctx.free_line_count, 3u);
    CHECK(test, plan_read_last_end(&end_line) && end_line.done == 0u);
}

static void t_plan_write_failures_and_hangup(ctest_t *test) {
    plan_ctx_reset();
    plan_add_folder(0u, "one", 2001u);
    CHECK(test, plan_parse_one_root(0u, plan_none, "/srv/r0:0:1"));
    plan_ctx.fail_write_at = 0;
    CHECK_EQ_I64(test, disk_watch_run(&plan_args, &plan_ops, &plan_ctx, &plan_state), 1);
    plan_ctx_reset();
    plan_add_folder(0u, "one", 2001u);
    plan_ctx.fail_write_at = 1;
    CHECK_EQ_I64(test, disk_watch_run(&plan_args, &plan_ops, &plan_ctx, &plan_state), 1);
    plan_ctx_reset();
    plan_add_folder(0u, "one", 2001u);
    plan_ctx.fail_write_at = 2;
    CHECK_EQ_I64(test, disk_watch_run(&plan_args, &plan_ops, &plan_ctx, &plan_state), 1);
    plan_ctx_reset();
    CHECK(test, plan_parse_one_root(300u, plan_none, "/srv/r0:0:0"));
    plan_ctx.hangup_after_write = 1;
    CHECK_EQ_I64(test, disk_watch_run(&plan_args, &plan_ops, &plan_ctx, &plan_state), 1);
    CHECK(test, plan_ctx.now_ms <= 60000u);
}

static void plan_setup_stress(void) {
    char escaped[49];
    size_t pos = 0u;
    plan_ctx_reset();
    memset(escaped, ' ', 48u);
    escaped[48] = '\0';
    for (uint32_t ridx = 0u; ridx < 8u; ridx++) {
        (void)snprintf(plan_roots_str[ridx], sizeof plan_roots_str[ridx], "/srv/r%u:100000:1", ridx);
        plan_ctx.root_size[ridx] = PLAN_HUGE;
        plan_ctx.root_free[ridx] = PLAN_HUGE;
    }
    for (uint32_t fidx = 0u; fidx < 300u; fidx++) {
        escaped[0] = (char)('a' + (fidx % 26u));
        escaped[1] = (char)('a' + ((fidx / 26u) % 26u));
        plan_add_folder((uint8_t)(fidx % 8u), escaped, 5000u + fidx);
    }
    for (uint32_t idx = 0u; idx < 32u; idx++) {
        uint8_t ridx = (uint8_t)(idx % 8u);
        uint64_t num = disk_watch_fnv1a(plan_roots_str[ridx], 7u, plan_ctx.folders[idx].name, 48u);
        pos += (size_t)snprintf(plan_list_str + pos, sizeof plan_list_str - pos, "%s%u-%016llx-10",
                                idx == 0u ? "" : ".", ridx, (unsigned long long)num);
    }
    (void)snprintf(plan_sec_str, sizeof plan_sec_str, "3600");
}

static void t_plan_byte_cap_and_roundtrip(ctest_t *test) {
    char *words[12];
    diskline end_line;
    plan_setup_stress();
    words[0] = plan_prog;
    words[1] = plan_cmd;
    words[2] = plan_sec_str;
    words[3] = plan_list_str;
    for (uint32_t ridx = 0u; ridx < 8u; ridx++) {
        words[4u + ridx] = plan_roots_str[ridx];
    }
    CHECK(test, disk_watch_cli_parse(12, words, &plan_args));
    plan_ctx.step_free_delta = 1073741824ULL;
    CHECK_EQ_I64(test, disk_watch_run(&plan_args, &plan_ops, &plan_ctx, &plan_state), 0);
    CHECK(test, plan_ctx.out_len <= 60000u && plan_ctx.out_len > 59000u);
    CHECK(test, plan_ctx.found_line_count <= 256u);
    CHECK(test, plan_read_last_end(&end_line) && end_line.done == 0u);
}

CTEST_SUITE("disk_watch_plan",
            {"free_threshold_and_wander", t_plan_free_threshold_and_wander},
            {"long_folder_looks", t_plan_long_folder_looks},
            {"list_order_and_limits", t_plan_list_order_and_limits},
            {"life_vs_item_limit", t_plan_life_vs_item_limit},
            {"unmounted_transitions", t_plan_unmounted_transitions},
            {"write_failures_and_hangup", t_plan_write_failures_and_hangup},
            {"byte_cap_and_roundtrip", t_plan_byte_cap_and_roundtrip})
