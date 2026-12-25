#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/buildgraph/tests/buildgraph_kit.h"
#include "lib/ds/buildgraph/tests/buildgraph_model.h"

enum { MAX_FUZZ_TARGETS = 12, MAX_FUZZ_PACKAGES = 4 };

static buildgraph_kit_tree g_tree;
static buildgraph g_first;
static buildgraph g_second;
static buildgraph g_fresh;
static buildgraph g_corrupt;
static buildgraph_work g_work;
static buildgraph_set g_set;
static buildgraph_model g_model;
static core_buf_t g_bufs[MAX_FUZZ_PACKAGES];
static char g_texts[MAX_FUZZ_PACKAGES][1024];
static char g_names[4096];
static char g_outside[4096];
static buildgraph_fault g_faults[8];
static uint32_t g_ring[16];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t take_byte(const uint8_t *data, size_t size, size_t *cursor) {
    if (*cursor >= size) return 0u;
    return data[(*cursor)++];
}

typedef struct fuzz_shape {
    uint32_t targets;
    uint32_t packages;
    uint32_t faults;
} fuzz_shape;

static void put_fuzz_dep(uint32_t from, uint32_t dep, fuzz_shape *shape) {
    core_buf_t *buffer = &g_bufs[from % shape->packages];
    core_buf_put_str(buffer, core_str_from_cstr("\"//p"));
    if (dep < shape->targets) {
        buildgraph_model_use(&g_model, from, dep);
        core_buf_put_u64(buffer, dep % shape->packages);
        core_buf_put_str(buffer, core_str_from_cstr(":t"));
        core_buf_put_u64(buffer, dep);
    } else {
        core_buf_put_str(buffer, core_str_from_cstr("0:none"));
        shape->faults++;
    }
    core_buf_put_char(buffer, '"');
}

static void write_fuzz_target(uint32_t index, fuzz_shape *shape, const uint8_t *spec) {
    static const char *const kinds[] = {"c_library", "c_test", "c_fuzz"};
    static const char *const packages[] = {"p0", "p1", "p2", "p3"};
    static const char *const names[] = {"t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "t10", "t11"};
    core_buf_t *buffer = &g_bufs[index % shape->packages];
    buildgraph_model_put(&g_model, index, packages[index % shape->packages], names[index]);
    core_buf_put_str(buffer, core_str_from_cstr(kinds[spec[0] % 3u]));
    core_buf_put_str(buffer, core_str_from_cstr("(name = \"t"));
    core_buf_put_u64(buffer, index);
    core_buf_put_str(buffer, core_str_from_cstr("\", deps = ["));
    put_fuzz_dep(index, spec[1] % (shape->targets + 2u), shape);
    core_buf_put_str(buffer, core_str_from_cstr(", "));
    put_fuzz_dep(index, spec[2] % (shape->targets + 2u), shape);
    core_buf_put_str(buffer, core_str_from_cstr("])\n"));
}

static size_t build_fuzz_tree(const uint8_t *data, size_t size, size_t cursor, uint32_t *out_faults) {
    static const char *const paths[] = {"p0/BUCK", "p1/BUCK", "p2/BUCK", "p3/BUCK"};
    fuzz_shape shape = {0};
    shape.targets = 1u + (take_byte(data, size, &cursor) % MAX_FUZZ_TARGETS);
    shape.packages = 1u + (take_byte(data, size, &cursor) % MAX_FUZZ_PACKAGES);
    buildgraph_kit_clear(&g_tree);
    buildgraph_model_clear(&g_model);
    for (uint32_t pkg = 0; pkg < shape.packages; pkg++) {
        require(core_buf_init(&g_bufs[pkg], g_texts[pkg], sizeof g_texts[pkg]));
        core_buf_put_str(&g_bufs[pkg], core_str_from_cstr(buildgraph_kit_load));
    }
    for (uint32_t index = 0; index < shape.targets; index++) {
        uint8_t spec[3];
        spec[0] = take_byte(data, size, &cursor);
        spec[1] = take_byte(data, size, &cursor);
        spec[2] = take_byte(data, size, &cursor);
        write_fuzz_target(index, &shape, spec);
    }
    for (uint32_t pkg = 0; pkg < shape.packages; pkg++) {
        (void)buildgraph_kit_write(&g_tree, paths[pkg], core_buf_str(&g_bufs[pkg]));
    }
    *out_faults = shape.faults;
    return cursor;
}

static void check_fuzz_graph(const buildgraph *graph, uint32_t expected_faults) {
    require(buildgraph_sound(graph));
    require(buildgraph_faults(graph, NULL, 0u) == expected_faults);
    require(buildgraph_model_place(&g_model, graph));
    require(buildgraph_model_users_hold(&g_model, graph, &g_set));
    require(buildgraph_model_needs_hold(&g_model, graph, &g_set));
    require(buildgraph_model_parents_hold(&g_model, graph, &g_set));
    require(buildgraph_model_marks_hold(&g_model, graph));
    require(buildgraph_model_circle_holds(&g_model, graph));
}

static void query_corrupt_table(void) {
    core_buf_t names;
    core_buf_t outside;
    buildgraph_list list = {0};
    (void)buildgraph_circle(&g_corrupt, g_ring, 16u);
    (void)buildgraph_faults(&g_corrupt, g_faults, 8u);
    (void)buildgraph_package_of(&g_corrupt, core_str_from_cstr("p0/x.c"));
    (void)buildgraph_file_at(&g_corrupt, core_str_from_cstr("p0/BUCK"));
    (void)buildgraph_package_at(&g_corrupt, core_str_from_cstr("p0"));
    (void)buildgraph_target_at(&g_corrupt, core_str_from_cstr("p0"), core_str_from_cstr("t0"));
    buildgraph_start(&g_set);
    if (g_corrupt.target_count > 0u) buildgraph_add(&g_set, 0u);
    buildgraph_add_parents(&g_corrupt, &g_set);
    buildgraph_add_users(&g_corrupt, &g_set);
    buildgraph_add_needs(&g_corrupt, &g_set);
    (void)buildgraph_add_touched(&g_corrupt, core_str_from_cstr("p0/BUCK"), &g_set);
    if (core_buf_init(&names, g_names, sizeof g_names) && core_buf_init(&outside, g_outside, sizeof g_outside)) {
        list.names = &names;
        list.outside = &outside;
        (void)buildgraph_required(&g_corrupt, NULL, &list);
    }
}

static void fuzz_corrupt_table(const uint8_t *data, size_t size) {
    uint32_t raw;
    size_t offset;
    size_t copy_len;
    if (size < 8u) return;
    memcpy(&g_corrupt, &g_first, sizeof g_corrupt);
    raw = ((uint32_t)data[0] << 24u) | ((uint32_t)data[1] << 16u) | ((uint32_t)data[2] << 8u) | (uint32_t)data[3];
    offset = (size_t)raw % (sizeof g_corrupt - 1u);
    copy_len = size - 4u;
    if (copy_len > sizeof g_corrupt - offset) copy_len = sizeof g_corrupt - offset;
    memcpy(((uint8_t *)&g_corrupt) + offset, data + 4u, copy_len);
    if (buildgraph_sound(&g_corrupt)) query_corrupt_table();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t faults_one = 0;
    uint32_t faults_two = 0;
    size_t cursor;
    if (size < 8u) return 0;
    cursor = build_fuzz_tree(data, size, 0u, &faults_one);
    require(buildgraph_kit_make(&g_first, NULL, &g_tree, &g_work).code == BUILDGRAPH_MADE);
    check_fuzz_graph(&g_first, faults_one);
    if (cursor + 4u <= size) {
        (void)build_fuzz_tree(data, size, cursor, &faults_two);
        require(buildgraph_kit_make(&g_second, &g_first, &g_tree, &g_work).code == BUILDGRAPH_MADE);
        require(buildgraph_kit_make(&g_fresh, NULL, &g_tree, &g_work).code == BUILDGRAPH_MADE);
        require(memcmp(&g_second, &g_fresh, sizeof g_second) == 0);
        check_fuzz_graph(&g_second, faults_two);
    }
    fuzz_corrupt_table(data, size);
    return 0;
}
