#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "tools/hwmeter/hwothers.h"
#include "tools/hwmeter/hwprint.h"

enum { MOCK_MAX = 600, OUT_MAX = 16384, MOCK_KIB = 1024 };
static const int64_t mock_utc_ms = 1700000000000LL;

typedef struct mock_node {
    char path[HWOTHERS_PATH_MAX];
    bool has_cpu, has_mem, has_stat;
    bool omit_active, omit_inactive, omit_slab;
    uint64_t cpu_us, mem_bytes, active_file, inactive_file, slab_reclaimable;
} mock_node;

typedef struct mock_world {
    mock_node node[MOCK_MAX];
    uint32_t count, waits, writes, writes_limit;
    const char *own_cgroup;
    int64_t steady_ms, stop_at_ms, late_ms;
    char complaint[256];
    char output[OUT_MAX];
    size_t output_len;
    bool force_long_child;
    char long_name[300];
} mock_world;

static mock_world world;
static hwloop test_loop;
static hwothers test_others;
static char mock_group_buf[HWOTHERS_PATH_MAX];
static char mock_long_base[HWOTHERS_PATH_MAX];

static void mock_reset(void) {
    memset(&world, 0, sizeof world);
    memset(&test_loop, 0, sizeof test_loop);
    memset(&test_others, 0, sizeof test_others);
    world.own_cgroup = "0::/work/probe\n";
    world.stop_at_ms = INT64_MAX;
    world.writes_limit = 1000;
}

static mock_node *mock_add(const char *path, uint64_t cpu_us, uint64_t mem_kib) {
    mock_node *node = &world.node[world.count++];
    *node = (mock_node){.has_cpu = true, .has_mem = true, .has_stat = true, .cpu_us = cpu_us, .mem_bytes = mem_kib * MOCK_KIB};
    (void)snprintf(node->path, sizeof node->path, "%s", path);
    return node;
}

static mock_node *mock_find(const char *path) {
    for (uint32_t pos = 0; pos < world.count; pos++) {
        if (strcmp(world.node[pos].path, path) == 0) { return &world.node[pos]; }
    }
    return NULL;
}

static void mock_set_cpu(const char *path, uint64_t cpu_us) {
    mock_node *node = mock_find(path);
    if (node != NULL) { node->cpu_us = cpu_us; }
}

static void mock_drop(const char *path) {
    mock_node *node = mock_find(path);
    if (node != NULL) { *node = world.node[--world.count]; }
}

static bool mock_direct_child(const char *parent, const char *candidate, const char **name_out) {
    size_t parent_len = strcmp(parent, "/") == 0 ? 0u : strlen(parent);
    if (strncmp(candidate, parent, parent_len) != 0 || candidate[parent_len] != '/') {
        return false;
    }
    *name_out = candidate + parent_len + 1;
    return (*name_out)[0] != '\0' && strchr(*name_out, '/') == NULL;
}

static int64_t mock_list_dirs(void *ctx, const char *sys_path, hwothers_dir_take take, void *take_ctx) {
    const char *prefix = "/sys/fs/cgroup";
    size_t prefix_len = strlen(prefix);
    const char *group = sys_path[prefix_len] == '\0' ? "/" : sys_path + prefix_len;
    (void)ctx;
    if (world.force_long_child && strlen(group) > 900u) {
        (void)take(take_ctx, world.long_name);
        return 0;
    }
    for (uint32_t pos = 0; pos < world.count; pos++) {
        const char *name = NULL;
        if (mock_direct_child(group, world.node[pos].path, &name) && !take(take_ctx, name)) {
            return 0;
        }
    }
    return 0;
}

static void mock_put_stat(core_buf_t *into, bool omit, const char *key, uint64_t value) {
    if (!omit) {
        core_buf_put_str(into, core_str_from_cstr(key));
        core_buf_put_char(into, ' ');
        core_buf_put_u64(into, value);
        core_buf_put_char(into, '\n');
    }
}

static int64_t mock_read_cgroup(const char *group_path, const char *leaf, char *into, size_t capacity) {
    const mock_node *node = mock_find(group_path);
    if (strcmp(leaf, "cgroup.controllers") == 0) {
        return (int64_t)snprintf(into, capacity, "cpu memory\n");
    }
    if (node == NULL) {
        return -ENOENT;
    }
    if (strcmp(leaf, "cpu.stat") == 0) {
        return node->has_cpu ? (int64_t)snprintf(into, capacity, "usage_usec %llu\n", (unsigned long long)node->cpu_us) : -ENOENT;
    }
    if (strcmp(leaf, "memory.current") == 0) {
        return node->has_mem ? (int64_t)snprintf(into, capacity, "%llu\n", (unsigned long long)node->mem_bytes) : -ENOENT;
    }
    if (strcmp(leaf, "memory.stat") == 0 && node->has_stat) {
        core_buf_t buf;
        (void)core_buf_init(&buf, into, capacity);
        mock_put_stat(&buf, node->omit_active, "active_file", node->active_file);
        mock_put_stat(&buf, node->omit_inactive, "inactive_file", node->inactive_file);
        mock_put_stat(&buf, node->omit_slab, "slab_reclaimable", node->slab_reclaimable);
        return core_buf_overflow(&buf) ? -ENOSPC : (int64_t)buf.len;
    }
    return -ENOENT;
}

static int64_t mock_read_text(void *ctx, const char *path, char *into, size_t capacity) {
    const char *rest;
    const char *slash;
    size_t group_len;
    (void)ctx;
    if (strcmp(path, "/proc/self/cgroup") == 0) {
        return world.own_cgroup == NULL ? -ENOENT : (int64_t)snprintf(into, capacity, "%s", world.own_cgroup);
    }
    rest = path + strlen("/sys/fs/cgroup");
    slash = strrchr(rest, '/');
    group_len = slash == rest ? 1u : (size_t)(slash - rest);
    memcpy(mock_group_buf, rest, group_len);
    mock_group_buf[group_len] = '\0';
    return mock_read_cgroup(mock_group_buf, slash + 1, into, capacity);
}

static bool mock_now(void *ctx, hwloop_now *now) {
    (void)ctx; *now = (hwloop_now){world.steady_ms, mock_utc_ms + world.steady_ms, 0}; return true;
}

static bool mock_wait_until(void *ctx, int64_t target_ms) {
    int64_t next_ms = target_ms + (world.waits++ == 0u ? world.late_ms : 0);
    int64_t delta_ms = next_ms - world.steady_ms;
    (void)ctx;
    world.steady_ms = next_ms;
    for (uint32_t pos = 0; delta_ms > 0 && pos < world.count; pos++) {
        world.node[pos].cpu_us += (uint64_t)delta_ms * 10u * (pos + 1u) * world.waits;
    }
    return true;
}

static bool mock_write(void *ctx, core_str_t text) {
    (void)ctx;
    if (world.writes >= world.writes_limit || world.output_len + text.len >= sizeof world.output) { return false; }
    memcpy(world.output + world.output_len, text.ptr, text.len);
    world.output_len += text.len;
    world.output[world.output_len] = '\0';
    world.writes++;
    return true;
}

static bool mock_complain(void *ctx, core_str_t text) {
    (void)ctx; (void)snprintf(world.complaint, sizeof world.complaint, "%s", text.ptr); return true;
}

static bool mock_stopping(void *ctx) { (void)ctx; return world.steady_ms >= world.stop_at_ms; }

static const hwread_ops mock_read_ops = {mock_read_text, NULL};
static const hwloop_ops mock_loop_ops = {mock_now, mock_wait_until, mock_write, mock_complain, mock_stopping};

static void mock_setup(const char *given) {
    test_loop.ops = &mock_loop_ops; test_loop.reader.ops = &mock_read_ops;
    test_others.loop = &test_loop; test_others.list_dirs = mock_list_dirs;
    (void)hwread_levels(&test_loop.reader, core_str_from_cstr(given), &test_loop.set);
}

static int mock_run_main(const char *seconds, const char *groups) {
    static char arg_prog[] = "hwmeter", arg_cmd[] = "others", arg_sec[64], arg_grp[256];
    char *arguments[4] = {arg_prog, arg_cmd, arg_sec, arg_grp};
    (void)snprintf(arg_sec, sizeof arg_sec, "%s", seconds);
    (void)snprintf(arg_grp, sizeof arg_grp, "%s", groups);
    mock_setup(groups);
    return hwothers_main(4, arguments, &test_others);
}

static void mock_expect_all(ctest_t *test, const char *const *items, size_t count) {
    for (size_t pos = 0; pos < count; pos++) { CHECK(test, strstr(world.output, items[pos]) != NULL); }
}

static void mock_expect_none(ctest_t *test, const char *const *items, size_t count) {
    for (size_t pos = 0; pos < count; pos++) { CHECK(test, strstr(world.output, items[pos]) == NULL); }
}

static void mock_add_batch(const char *parent, uint64_t cpu_us, uint64_t mem_kib, uint32_t parts) {
    char child[64];
    (void)mock_add(parent, cpu_us, mem_kib);
    for (uint32_t pos = 0; pos < parts; pos++) {
        (void)snprintf(child, sizeof child, "%s/w%u", parent, pos);
        (void)mock_add(child, cpu_us / parts, mem_kib / parts);
    }
}

static void test_each_minute_format(ctest_t *test) {
    mock_node *cached;
    mock_reset();
    (void)mock_add("/work", 0, 0);
    (void)mock_add("/work/box", 0, 0);
    (void)mock_add("/work/probe", 0, 0);
    cached = mock_add("/app", 1000, 10000);
    cached->active_file = 2048u * MOCK_KIB;
    cached->inactive_file = 1024u * MOCK_KIB;
    cached->slab_reclaimable = 512u * MOCK_KIB;
    world.late_ms = 15000;
    CHECK_EQ_I64(test, mock_run_main("60", "/work/box"), HWPRINT_DONE);
    CHECK(test, strncmp(world.output, "time\tgroup\tcpu_mille\tmem_kib\n", 28) == 0);
    CHECK(test, strstr(world.output, "1700000075000\t/app\t40\t6416\n") != NULL);
}

static void mock_reset_box(void) {
    mock_reset();
    mock_setup("/work/box");
}

typedef struct mock_pair {
    const char *path;
    uint64_t cpu_end;
    uint64_t mem;
} mock_pair;

static void mock_shoot_pairs(const mock_pair *rows, size_t count) {
    mock_reset_box();
    for (size_t pos = 0; pos < count; pos++) { (void)mock_add(rows[pos].path, 0, rows[pos].mem); }
    hwothers_take_shot(&test_others, &test_others.shots[0]);
    for (size_t pos = 0; pos < count; pos++) { mock_set_cpu(rows[pos].path, rows[pos].cpu_end); }
    hwothers_take_shot(&test_others, &test_others.shots[1]);
}

static void mock_build_forty(void) {
    char name[64];
    mock_reset_box();
    (void)mock_add("/work", 900000, 900000);
    (void)mock_add("/work/box", 900000, 900000);
    (void)mock_add("/team", 100000, 4000);
    (void)mock_add("/team/worker", 95000, 3900);
    (void)mock_add("/team/side", 5000, 100);
    mock_add_batch("/batch", 90000, 3000, 4);
    mock_add_batch("/other", 80000, 2500, 2);
    (void)mock_add("/solo", 70000, 2000);
    (void)mock_add("/fifth", 60000, 1500);
    for (uint32_t pos = 0; pos < 27u; pos++) {
        (void)snprintf(name, sizeof name, "/idle%u", pos);
        (void)mock_add(name, 1000 + pos * 10u, 100 + pos);
    }
}

static void test_forty_groups(ctest_t *test) {
    static const char *const want[] = {"\t/team/worker\t95\t3900\n", "\t/batch\t90\t3000\n", "\t/other\t80\t2500\n",
                                       "\t/solo\t70\t2000\n", "\t/fifth\t60\t1500\n"};
    static const char *const hide[] = {"\t/team\t", "\t/batch/w0\t", "\t/idle0\t", "\t/work\t"};
    mock_build_forty();
    hwothers_take_shot(&test_others, &test_others.shots[0]);
    CHECK_EQ_U64(test, test_others.shots[0].count, 40u);
    for (uint32_t pos = 0; pos < world.count; pos++) {
        world.node[pos].cpu_us *= 61u;
    }
    hwothers_take_shot(&test_others, &test_others.shots[1]);
    CHECK(test, hwothers_report(&test_others, &test_others.shots[0], &test_others.shots[1], 60000));
    mock_expect_all(test, want, 5u);
    mock_expect_none(test, hide, 4u);
}

static void mock_add_many(const char *const *paths, const uint64_t *mems, size_t count) {
    for (size_t pos = 0; pos < count; pos++) {
        (void)mock_add(paths[pos], 0, mems[pos]);
    }
}

static void test_eighty_percent_strict(ctest_t *test) {
    static const char *const paths[] = {"/exact", "/exact/big", "/exact/small", "/above", "/above/big", "/above/small",
                                        "/tiny", "/tiny/six", "/seven", "/seven/five"};
    static const uint64_t mems[] = {1000, 800, 200, 1000, 801, 199, 7, 6, 7, 5};
    static const char *const want[] = {"\t/exact\t0\t1000\n", "\t/above/big\t0\t801\n", "\t/tiny/six\t0\t6\n", "\t/seven\t0\t7\n"};
    static const char *const hide[] = {"\t/exact/big\t", "\t/above\t", "\t/tiny\t", "\t/seven/five\t"};
    mock_reset_box();
    mock_add_many(paths, mems, 10u);
    hwothers_take_shot(&test_others, &test_others.shots[0]);
    CHECK(test, hwothers_report(&test_others, &test_others.shots[0], &test_others.shots[0], 60000));
    mock_expect_all(test, want, 4u);
    mock_expect_none(test, hide, 4u);
}

static void test_deep_chain_and_independent_fold(ctest_t *test) {
    static const mock_pair rows[] = {{"/d1", 0, 1000}, {"/d1/d2", 0, 980}, {"/d1/d2/d3", 0, 950}, {"/d1/d2/d3/a", 0, 500},
                                     {"/d1/d2/d3/b", 0, 450}, {"/svc", 60000000u, 2000}, {"/svc/hot", 57000000u, 1000}, {"/svc/cold", 3000000u, 1000}};
    static const char *const want[] = {"\t/d1/d2/d3\t0\t950\n", "\t/svc/hot\t950\t1000\n", "\t/svc\t1000\t2000\n"};
    static const char *const hide[] = {"\t/d1\t", "\t/d1/d2\t"};
    mock_shoot_pairs(rows, 8u);
    CHECK(test, hwothers_report(&test_others, &test_others.shots[0], &test_others.shots[1], 60000));
    mock_expect_all(test, want, 3u);
    mock_expect_none(test, hide, 2u);
}

static void test_top_five_no_duplicates(ctest_t *test) {
    static const mock_pair rows[] = {{"/g0", 700000u, 7000}, {"/g1", 600000u, 6000}, {"/g2", 500000u, 1000},
                                     {"/g3", 400000u, 2000}, {"/g4", 300000u, 3000}, {"/g5", 200000u, 5000}, {"/g6", 100000u, 4000}};
    static const char exact[] = "0\t/g0\t700\t7000\n0\t/g1\t600\t6000\n0\t/g2\t500\t1000\n"
                                "0\t/g3\t400\t2000\n0\t/g4\t300\t3000\n0\t/g5\t200\t5000\n0\t/g6\t100\t4000\n";
    mock_shoot_pairs(rows, 7u);
    CHECK(test, hwothers_report(&test_others, &test_others.shots[0], &test_others.shots[1], 1000));
    CHECK_EQ_U64(test, world.writes, 7u);
    CHECK_EQ_I64(test, strcmp(world.output, exact), 0);
}

static void test_unsplit_parent_hides_grandchild(ctest_t *test) {
    static const mock_pair rows[] = {{"/tri", 100000u, 100}, {"/tri/left", 50000u, 50}, {"/tri/right", 50000u, 50}, {"/tri/left/deep", 45000u, 45}};
    mock_shoot_pairs(rows, 4u);
    CHECK(test, hwothers_report(&test_others, &test_others.shots[0], &test_others.shots[1], 1000));
    CHECK_EQ_I64(test, strcmp(world.output, "0\t/tri\t100\t100\n"), 0);
}

static void test_missing_cache_key_empty_mem(ctest_t *test) {
    static const char exact[] = "0\t/noactive\t500\t\n0\t/noinactive\t400\t\n0\t/noslab\t300\t\n0\t/okmem\t200\t1500\n";
    mock_reset_box();
    mock_add("/noactive", 0, 5000)->omit_active = true;
    mock_add("/noinactive", 0, 4000)->omit_inactive = true;
    mock_add("/noslab", 0, 3000)->omit_slab = true;
    mock_add("/okmem", 0, 2000)->active_file = 500u * MOCK_KIB;
    hwothers_take_shot(&test_others, &test_others.shots[0]);
    mock_set_cpu("/noactive", 500000u);
    mock_set_cpu("/noinactive", 400000u);
    mock_set_cpu("/noslab", 300000u);
    mock_set_cpu("/okmem", 200000u);
    hwothers_take_shot(&test_others, &test_others.shots[1]);
    CHECK(test, hwothers_report(&test_others, &test_others.shots[0], &test_others.shots[1], 1000));
    CHECK_EQ_I64(test, strcmp(world.output, exact), 0);
}

static void test_ordering_and_ties(ctest_t *test) {
    static const mock_pair rows[] = {{"/ctie_b", 500000u, 100}, {"/ctop", 900000u, 100}, {"/ctie_a", 500000u, 100},
                                     {"/mtie_b", 0, 4000}, {"/mtop", 0, 9000}, {"/mtie_a", 0, 4000}};
    static const char exact[] = "0\t/ctop\t900\t100\n0\t/ctie_a\t500\t100\n0\t/ctie_b\t500\t100\n0\t/mtop\t0\t9000\n0\t/mtie_a\t0\t4000\n0\t/mtie_b\t0\t4000\n";
    mock_shoot_pairs(rows, 6u);
    CHECK(test, hwothers_report(&test_others, &test_others.shots[0], &test_others.shots[1], 1000));
    CHECK_EQ_I64(test, strcmp(world.output, exact), 0);
}

static void test_vanishes_no_huge_number(ctest_t *test) {
    static const char *const want[] = {"\t/appeared\t\t50000\n", "\t/reset\t\t40000\n", "\t/steady\t0\t30000\n", "\t/nomem\t500\t\n", "\t/nocpu\t\t20000\n"};
    static const char *const hide[] = {"\t/gone\t", "\t/nostat\t"};
    mock_reset_box();
    (void)mock_add("/gone", 900000000ULL, 80000);
    (void)mock_add("/reset", 900000000ULL, 40000);
    (void)mock_add("/steady", 500000, 30000);
    mock_add("/nomem", 1000, 0)->has_mem = false;
    mock_add("/nocpu", 0, 20000)->has_cpu = false;
    mock_add("/nostat", 0, 10000)->has_stat = false;
    hwothers_take_shot(&test_others, &test_others.shots[0]);
    mock_drop("/gone");
    mock_set_cpu("/reset", 100000);
    mock_set_cpu("/nomem", 501000);
    (void)mock_add("/appeared", 999999999ULL, 50000);
    hwothers_take_shot(&test_others, &test_others.shots[1]);
    CHECK(test, hwothers_report(&test_others, &test_others.shots[0], &test_others.shots[1], 1000));
    mock_expect_all(test, want, 5u);
    mock_expect_none(test, hide, 2u);
}

static void test_given_never_appear(ctest_t *test) {
    static const char *const paths[] = {"/work", "/work/box", "/work/box/child", "/work/other", "/work/other/sub", "/work/box2", "/work/extra", "/stray"};
    static const uint64_t mems[] = {900000, 900000, 900000, 900000, 900000, 200, 300, 400};
    static const char *const want[] = {"\t/work/box2\t", "\t/work/extra\t", "\t/stray\t"};
    static const char *const hide[] = {"\t/work\t", "\t/work/box\t", "\t/work/box/child\t", "\t/work/other\t", "\t/work/other/sub\t"};
    mock_reset();
    mock_setup("/work/box,/work/other");
    mock_add_many(paths, mems, 8u);
    hwothers_take_shot(&test_others, &test_others.shots[0]);
    CHECK_EQ_U64(test, test_others.shots[0].count, 3u);
    CHECK(test, hwothers_report(&test_others, &test_others.shots[0], &test_others.shots[0], 1000));
    mock_expect_all(test, want, 3u);
    mock_expect_none(test, hide, 5u);
    mock_setup("/");
    hwothers_take_shot(&test_others, &test_others.shots[0]);
    CHECK_EQ_U64(test, test_others.shots[0].count, 0u);
    CHECK(test, !test_others.shots[0].truncated);
}

static void mock_fill_groups(uint32_t total) {
    char name[64];
    mock_reset_box();
    (void)mock_add("/work", 0, 0);
    (void)mock_add("/work/box", 0, 0);
    for (uint32_t pos = 0; pos < total; pos++) {
        (void)snprintf(name, sizeof name, "/grp%03u", pos);
        (void)mock_add(name, 0, pos + 1u);
    }
}

static void test_limit_512_exact_and_above(ctest_t *test) {
    mock_fill_groups(512u);
    hwothers_take_shot(&test_others, &test_others.shots[0]);
    CHECK_EQ_U64(test, test_others.shots[0].count, 512u);
    CHECK(test, !test_others.shots[0].truncated);
    CHECK(test, hwothers_report(&test_others, &test_others.shots[0], &test_others.shots[0], 1000));
    CHECK(test, strstr(world.output, "more than 512") == NULL);
    CHECK(test, strstr(world.output, "\t/grp511\t0\t512\n") != NULL);
    mock_fill_groups(513u);
    hwothers_take_shot(&test_others, &test_others.shots[0]);
    CHECK_EQ_U64(test, test_others.shots[0].count, 512u);
    CHECK(test, test_others.shots[0].truncated);
    CHECK(test, hwothers_report(&test_others, &test_others.shots[0], &test_others.shots[0], 1000));
    CHECK(test, strstr(world.output, "more than 512 groups; only 512 read") != NULL);
}

static void test_long_path_warns(ctest_t *test) {
    size_t length = 0;
    mock_reset_box();
    memset(world.long_name, 'a', 250);
    world.long_name[250] = '\0';
    world.force_long_child = true;
    length = (size_t)snprintf(mock_long_base, sizeof mock_long_base, "/deep");
    (void)mock_add(mock_long_base, 0, 10);
    for (uint32_t step = 0; step < 4u; step++) {
        (void)snprintf(mock_long_base + length, sizeof mock_long_base - length, "/%s", world.long_name);
        length = strlen(mock_long_base);
        (void)mock_add(mock_long_base, 0, 10);
    }
    hwothers_take_shot(&test_others, &test_others.shots[0]);
    CHECK(test, test_others.shots[0].too_long);
    CHECK(test, hwothers_report(&test_others, &test_others.shots[0], &test_others.shots[0], 1000));
    CHECK(test, strstr(world.output, "a group path was too long; output incomplete") != NULL);
}

static void test_bad_arguments(ctest_t *test) {
    static const char *const cases[4][3] = {{"-1", "/work/box", "SECONDS"}, {"60", "work", "a group is a path"},
                                            {"60", "/a,/b,/c,/d,/e", "at most four"}, {"60", "/work,/work/box", "inside another"}};
    static char arg_prog[] = "hwmeter", arg_cmd[] = "others", arg_sec[] = "60";
    char *few[] = {arg_prog, arg_cmd, arg_sec};
    mock_reset_box();
    CHECK_EQ_I64(test, hwothers_main(3, few, &test_others), HWPRINT_REFUSED);
    CHECK(test, strstr(world.complaint, "usage: hwmeter others") != NULL);
    for (size_t pos = 0; pos < 4u; pos++) {
        CHECK_EQ_I64(test, mock_run_main(cases[pos][0], cases[pos][1]), HWPRINT_REFUSED);
        CHECK(test, strstr(world.complaint, cases[pos][2]) != NULL);
    }
    world.own_cgroup = NULL;
    CHECK_EQ_I64(test, mock_run_main("60", "/work/box"), HWPRINT_REFUSED);
    CHECK(test, strstr(world.complaint, "own group") != NULL);
}

static void mock_reset_with_app(void) {
    mock_reset(); (void)mock_add("/work", 0, 0); (void)mock_add("/work/probe", 0, 0); (void)mock_add("/app", 1000, 5000);
}

static void test_stop_and_output_fail(ctest_t *test) {
    mock_reset_with_app(); world.stop_at_ms = 60000;
    CHECK_EQ_I64(test, mock_run_main("0", "/work/box"), HWPRINT_DONE);
    CHECK_EQ_U64(test, world.waits, 1u); CHECK_EQ_U64(test, world.writes, 1u);
    mock_reset_with_app(); world.writes_limit = 0;
    CHECK_EQ_I64(test, mock_run_main("60", "/work/box"), HWPRINT_BROKEN);
    mock_reset_with_app(); world.writes_limit = 1;
    CHECK_EQ_I64(test, mock_run_main("60", "/work/box"), HWPRINT_BROKEN);
}

static void test_reports_cover_a_minute(ctest_t *test) {
    static const char exact[] = "time\tgroup\tcpu_mille\tmem_kib\n"
                                "1700000120005\t/app\t30\t5000\n1700000120005\t/work/probe\t20\t0\n"
                                "1700000180005\t/app\t60\t5000\n1700000180005\t/work/probe\t40\t0\n";
    mock_reset_with_app();
    world.steady_ms = 59990;
    world.late_ms = 15;
    CHECK_EQ_I64(test, mock_run_main("61", "/work/box"), HWPRINT_DONE);
    CHECK_EQ_I64(test, strcmp(world.output, exact), 0);
    CHECK_EQ_U64(test, world.waits, 2u);
}

CTEST_SUITE(
    "hwothers",
    {"each_minute_format", test_each_minute_format}, {"tree_of_forty_groups", test_forty_groups},
    {"eighty_percent_strict", test_eighty_percent_strict}, {"deep_chain_and_independent_fold", test_deep_chain_and_independent_fold},
    {"unsplit_parent_hides_grandchild", test_unsplit_parent_hides_grandchild}, {"top_five_no_duplicates", test_top_five_no_duplicates},
    {"ordering_and_ties", test_ordering_and_ties}, {"missing_cache_key_empty_mem", test_missing_cache_key_empty_mem},
    {"a_group_that_vanishes_is_no_huge_number", test_vanishes_no_huge_number}, {"given_groups_never_appear", test_given_never_appear},
    {"exactly_512_and_513_groups", test_limit_512_exact_and_above}, {"long_path_warns", test_long_path_warns},
    {"bad_arguments", test_bad_arguments}, {"stop_and_output_fail", test_stop_and_output_fail},
    {"every_report_covers_a_minute", test_reports_cover_a_minute})
