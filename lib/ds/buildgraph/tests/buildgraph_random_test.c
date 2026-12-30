#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/buildgraph/tests/buildgraph_kit.h"
#include "lib/ds/buildgraph/tests/buildgraph_model.h"
#include "lib/sim/simrng/simrng.h"

enum { RANDOM_STEPS = 500, RANDOM_FOLDERS = 6, RANDOM_NAMES = 3 };

static buildgraph_kit_tree g_tree;
static buildgraph g_one;
static buildgraph g_two;
static buildgraph g_fresh;
static buildgraph_work g_work;
static buildgraph_set g_set;
static char g_buck[4096];
static char g_deps[96];
static char g_setting[32];
static char g_slot_text[6][5][1024];
static char g_slot_path[6][5][32];
static buildgraph_model g_model;

static void model_folder(uint32_t folder, uint32_t targets) {
    static const char *const packages[] = {"lib/p0", "lib/p1", "lib/p2", "lib/p3", "lib/p4", "lib/p5"};
    static const char *const names[] = {"t0", "t1", "t2"};
    for (uint32_t index = 0; index < RANDOM_NAMES; index++) {
        uint32_t slot = folder * RANDOM_NAMES + index;
        if (index < targets) buildgraph_model_put(&g_model, slot, packages[folder], names[index]);
        else buildgraph_model_drop(&g_model, slot);
    }
}

static void put_shuffled_words(core_buf_t *buffer, simrng_t *rng, const char *const *words, uint32_t count) {
    uint32_t order[3] = {0, 1, 2};
    for (uint32_t index = count; index > 1u; index--) {
        uint32_t swap = (uint32_t)simrng_below(rng, index);
        uint32_t held = order[index - 1u];
        order[index - 1u] = order[swap];
        order[swap] = held;
    }
    for (uint32_t index = 0; index < count; index++) {
        core_buf_put_str(buffer, core_str_from_cstr(", "));
        core_buf_put_str(buffer, core_str_from_cstr(words[order[index]]));
    }
}

static void make_deps(simrng_t *rng, uint32_t from) {
    core_buf_t buffer;
    uint32_t count = (uint32_t)simrng_below(rng, 3u);
    (void)core_buf_init(&buffer, g_deps, sizeof g_deps);
    core_buf_put_str(&buffer, core_str_from_cstr("deps = ["));
    for (uint32_t index = 0; index < count; index++) {
        uint32_t folder = (uint32_t)simrng_below(rng, RANDOM_FOLDERS);
        uint32_t name = (uint32_t)simrng_below(rng, RANDOM_NAMES);
        buildgraph_model_use(&g_model, from, folder * RANDOM_NAMES + name);
        if (index > 0u) core_buf_put_str(&buffer, core_str_from_cstr(", "));
        core_buf_put_str(&buffer, core_str_from_cstr("\"//lib/p"));
        core_buf_put_u64(&buffer, folder);
        core_buf_put_str(&buffer, core_str_from_cstr(":t"));
        core_buf_put_u64(&buffer, name);
        core_buf_put_char(&buffer, '"');
    }
    core_buf_put_char(&buffer, ']');
}

static void make_buck(simrng_t *rng, uint32_t folder, core_buf_t *buffer) {
    static const char *const kinds[] = {"c_library", "c_test", "c_fuzz"};
    static const char *const srcs[] = {"srcs = [\"a.c\"]", "srcs = glob([\"*.c\"])", "srcs = [\"a.c\", \"b.c\"]"};
    uint32_t targets = 1u + (uint32_t)simrng_below(rng, RANDOM_NAMES);
    model_folder(folder, targets);
    (void)core_buf_init(buffer, g_buck, sizeof g_buck);
    core_buf_put_str(buffer, core_str_from_cstr(buildgraph_kit_load));
    for (uint32_t index = 0; index < targets; index++) {
        const char *words[3];
        core_buf_t setting_buf;
        make_deps(rng, folder * RANDOM_NAMES + index);
        (void)core_buf_init(&setting_buf, g_setting, sizeof g_setting);
        core_buf_put_str(&setting_buf, core_str_from_cstr("x"));
        core_buf_put_u64(&setting_buf, simrng_below(rng, 3u));
        core_buf_put_str(&setting_buf, core_str_from_cstr(" = [\"y"));
        core_buf_put_u64(&setting_buf, simrng_below(rng, 3u));
        core_buf_put_str(&setting_buf, core_str_from_cstr("\"]"));
        words[0] = srcs[simrng_below(rng, 3u)];
        words[1] = g_deps;
        words[2] = g_setting;
        core_buf_put_str(buffer, core_str_from_cstr(kinds[simrng_below(rng, 3u)]));
        core_buf_put_str(buffer, core_str_from_cstr("(name = \"t"));
        core_buf_put_u64(buffer, index);
        core_buf_put_char(buffer, '"');
        put_shuffled_words(buffer, rng, words, 2u + (uint32_t)simrng_below(rng, 2u));
        core_buf_put_str(buffer, core_str_from_cstr(")\n"));
    }
}

static void check_against_model(ctest_t *test, const buildgraph *graph) {
    bool placed = buildgraph_model_place(&g_model, graph);
    CHECK(test, placed);
    if (!placed) return;
    CHECK(test, buildgraph_model_users_hold(&g_model, graph, &g_set));
    CHECK(test, buildgraph_model_needs_hold(&g_model, graph, &g_set));
    CHECK(test, buildgraph_model_parents_hold(&g_model, graph, &g_set));
    CHECK(test, buildgraph_model_marks_hold(&g_model, graph));
    CHECK(test, buildgraph_model_circle_holds(&g_model, graph));
}

static void save_slot(uint32_t folder, uint32_t slot, core_str_t text) {
    static const char *const names[] = {"/BUCK", "/a.c", "/b.c", "/c.c", "/a.h"};
    core_buf_t path_buf;
    core_buf_t text_buf;
    (void)core_buf_init(&path_buf, g_slot_path[folder][slot], sizeof g_slot_path[folder][slot]);
    core_buf_put_str(&path_buf, core_str_from_cstr("lib/p"));
    core_buf_put_u64(&path_buf, folder);
    core_buf_put_str(&path_buf, core_str_from_cstr(names[slot]));
    (void)core_buf_init(&text_buf, g_slot_text[folder][slot], sizeof g_slot_text[folder][slot]);
    core_buf_put_str(&text_buf, text);
    buildgraph_kit_set(&g_tree, g_slot_path[folder][slot], g_slot_text[folder][slot]);
}

static void apply_include_step(simrng_t *rng, uint32_t folder, uint32_t slot) {
    core_buf_t text_buf;
    (void)core_buf_init(&text_buf, g_buck, sizeof g_buck);
    core_buf_put_str(&text_buf, core_str_from_cstr("#include \"lib/p"));
    core_buf_put_u64(&text_buf, simrng_below(rng, 6u));
    core_buf_put_str(&text_buf, core_str_from_cstr("/a.h\"\n"));
    save_slot(folder, slot, core_buf_str(&text_buf));
}

static void apply_step(simrng_t *rng) {
    uint32_t folder = (uint32_t)simrng_below(rng, RANDOM_FOLDERS);
    uint32_t action = (uint32_t)simrng_below(rng, 5u);
    if (action < 2u) {
        core_buf_t text_buf;
        make_buck(rng, folder, &text_buf);
        save_slot(folder, 0u, core_buf_str(&text_buf));
    } else if (action == 2u) {
        apply_include_step(rng, folder, 1u + (uint32_t)simrng_below(rng, 3u));
    } else if (action == 3u) {
        apply_include_step(rng, folder, 4u);
    } else {
        core_buf_t path_buf;
        char path[32];
        (void)core_buf_init(&path_buf, path, sizeof path);
        core_buf_put_str(&path_buf, core_str_from_cstr("lib/p"));
        core_buf_put_u64(&path_buf, folder);
        core_buf_put_str(&path_buf, core_str_from_cstr("/BUCK"));
        (void)buildgraph_kit_drop(&g_tree, path);
        model_folder(folder, 0u);
    }
}

static void t_one_changed_package_gives_the_same_graph_as_a_new_start(ctest_t *test) {
    simrng_t rng;
    buildgraph *old = &g_one;
    buildgraph *next = &g_two;
    uint32_t circles = 0;
    simrng_seed(&rng, 1264u);
    buildgraph_kit_clear(&g_tree);
    buildgraph_model_clear(&g_model);
    CHECK_EQ_U64(test, buildgraph_kit_make(old, NULL, &g_tree, &g_work).code, BUILDGRAPH_MADE);
    for (uint32_t step = 0; step < RANDOM_STEPS; step++) {
        buildgraph *swap;
        apply_step(&rng);
        CHECK_EQ_U64(test, buildgraph_kit_make(next, old, &g_tree, &g_work).code, BUILDGRAPH_MADE);
        CHECK_EQ_U64(test, buildgraph_kit_make(&g_fresh, NULL, &g_tree, &g_work).code, BUILDGRAPH_MADE);
        CHECK_EQ_U64(test, memcmp(next, &g_fresh, sizeof *next), 0u);
        check_against_model(test, next);
        if (buildgraph_model_in_circle(&g_model)) circles++;
        swap = old;
        old = next;
        next = swap;
    }
    CHECK(test, circles >= 50u);
}

CTEST_SUITE("buildgraph_random",
            {"one_changed_package_gives_the_same_graph_as_a_new_start",
             t_one_changed_package_gives_the_same_graph_as_a_new_start})
