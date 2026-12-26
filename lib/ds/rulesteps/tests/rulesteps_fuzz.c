#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/rulesteps/tests/rulesteps_kit.h"

enum { FUZZ_TARGETS = 12, FUZZ_STEPS = 128 };

static rulesteps_kit_tree g_tree;
static buildgraph g_graph;
static buildgraph_work g_graph_work;
static buildgraph_set g_set;
static rulesteps g_steps;
static rulesteps_work g_work;
static rulesteps_words g_words;
static char g_buck[FUZZ_TARGETS][1024];
static char g_src[FUZZ_TARGETS][512];
static char g_hdr[FUZZ_TARGETS][512];
static char g_buck_path[FUZZ_TARGETS][32];
static char g_src_path[FUZZ_TARGETS][32];
static char g_hdr_path[FUZZ_TARGETS][32];
static char g_outputs[FUZZ_STEPS][RULESTEPS_OUTPUTS][160];
static uint32_t g_output_counts[FUZZ_STEPS];
static bool g_seen[RULESTEPS_NODES];
static bool g_public[BUILDGRAPH_FILES];
static bool g_files[BUILDGRAPH_FILES];
static bool g_all_nodes[RULESTEPS_NODES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool has_slice(const core_str_t *list, uint32_t count, core_str_t wanted) {
    for (uint32_t index = 0u; index < count; index++) {
        if (core_str_eq(list[index], wanted)) return true;
    }
    return false;
}

static uint8_t take_byte(const uint8_t *data, size_t size, size_t *cursor) {
    uint8_t value = *cursor < size ? data[*cursor] : 0u;
    (*cursor)++;
    return value;
}

static void put_dep_list(core_buf_t *buffer, const char *field, uint32_t mask, uint32_t self) {
    bool first = true;
    core_buf_put_str(buffer, core_str_from_cstr(", "));
    core_buf_put_str(buffer, core_str_from_cstr(field));
    core_buf_put_str(buffer, core_str_from_cstr(" = ["));
    for (uint32_t other = 0u; other < FUZZ_TARGETS; other++) {
        if (other == self || (mask & (1u << other)) == 0u) continue;
        if (!first) core_buf_put_str(buffer, core_str_from_cstr(", "));
        first = false;
        core_buf_put_str(buffer, core_str_from_cstr("\"//p"));
        core_buf_put_u64(buffer, other);
        core_buf_put_str(buffer, core_str_from_cstr(":t"));
        core_buf_put_u64(buffer, other);
        core_buf_put_char(buffer, '"');
    }
    core_buf_put_char(buffer, ']');
}

static void write_target_body(core_buf_t *buffer, uint32_t index, uint32_t kind, uint32_t masks[2]) {
    if (kind == BUCKREAD_EMBED) {
        core_buf_put_str(buffer, core_str_from_cstr(", src = \"d.txt\", symbol = \"sym\""));
        return;
    }
    core_buf_put_str(buffer, core_str_from_cstr(", srcs = [\"s.c\"]"));
    if (kind == BUCKREAD_LIBRARY) core_buf_put_str(buffer, core_str_from_cstr(", headers = [\"h.h\"]"));
    if (masks[0] != 0u) put_dep_list(buffer, "deps", masks[0], index);
    if (kind == BUCKREAD_LIBRARY && masks[1] != 0u) put_dep_list(buffer, "exported_deps", masks[1], index);
}

static void write_target_buck(uint32_t index, uint32_t kind, uint32_t deps, uint32_t exported) {
    static const char *const rules[] = {"c_library", "c_test", "c_fuzz", "c_embed", "c_binary"};
    uint32_t masks[2] = {deps, exported};
    core_buf_t buffer = {0};
    core_buf_t pbuf = {0};
    (void)core_buf_init(&buffer, g_buck[index], sizeof g_buck[index]);
    core_buf_put_str(&buffer, core_str_from_cstr("load(\"@gate//rules:c.bzl\", \"c_binary\", \"c_embed\", \"c_fuzz\", \"c_library\", \"c_test\")\n"));
    core_buf_put_str(&buffer, core_str_from_cstr(rules[kind]));
    core_buf_put_str(&buffer, core_str_from_cstr("(name = \"t"));
    core_buf_put_u64(&buffer, index);
    core_buf_put_char(&buffer, '"');
    write_target_body(&buffer, index, kind, masks);
    core_buf_put_str(&buffer, core_str_from_cstr(")\n"));
    (void)core_buf_init(&pbuf, g_buck_path[index], sizeof g_buck_path[index]);
    core_buf_put_str(&pbuf, core_str_from_cstr("p"));
    core_buf_put_u64(&pbuf, index);
    core_buf_put_str(&pbuf, core_str_from_cstr("/BUCK"));
    rulesteps_kit_set(&g_tree, core_buf_cstr(&pbuf), core_buf_cstr(&buffer));
}

static void write_includes(char *storage, size_t cap, uint32_t mask, uint32_t embed_pick) {
    core_buf_t buffer = {0};
    (void)core_buf_init(&buffer, storage, cap);
    for (uint32_t other = 0u; other < FUZZ_TARGETS; other++) {
        if ((mask & (1u << other)) == 0u) continue;
        core_buf_put_str(&buffer, core_str_from_cstr("#include \"p"));
        core_buf_put_u64(&buffer, other);
        if (other == embed_pick) {
            core_buf_put_str(&buffer, core_str_from_cstr("/t"));
            core_buf_put_u64(&buffer, other);
            core_buf_put_str(&buffer, core_str_from_cstr(".h\"\n"));
        } else {
            core_buf_put_str(&buffer, core_str_from_cstr("/h.h\"\n"));
        }
    }
    if (buffer.len == 0u) core_buf_put_char(&buffer, '\n');
}

static void write_target_files(uint32_t index, uint32_t kind, uint32_t inc, uint32_t embed_pick) {
    core_buf_t sbuf = {0};
    core_buf_t hbuf = {0};
    (void)core_buf_init(&sbuf, g_src_path[index], sizeof g_src_path[index]);
    core_buf_put_str(&sbuf, core_str_from_cstr("p"));
    core_buf_put_u64(&sbuf, index);
    if (kind == BUCKREAD_EMBED) {
        core_buf_put_str(&sbuf, core_str_from_cstr("/d.txt"));
        rulesteps_kit_set(&g_tree, core_buf_cstr(&sbuf), "data");
        return;
    }
    write_includes(g_src[index], sizeof g_src[index], inc, embed_pick);
    core_buf_put_str(&sbuf, core_str_from_cstr("/s.c"));
    rulesteps_kit_set(&g_tree, core_buf_cstr(&sbuf), g_src[index]);
    if (kind != BUCKREAD_LIBRARY) return;
    write_includes(g_hdr[index], sizeof g_hdr[index], inc & ~(1u << index), FUZZ_TARGETS);
    (void)core_buf_init(&hbuf, g_hdr_path[index], sizeof g_hdr_path[index]);
    core_buf_put_str(&hbuf, core_str_from_cstr("p"));
    core_buf_put_u64(&hbuf, index);
    core_buf_put_str(&hbuf, core_str_from_cstr("/h.h"));
    rulesteps_kit_set(&g_tree, core_buf_cstr(&hbuf), g_hdr[index]);
}

static uint32_t dep_mask_for(const uint32_t *kinds, uint32_t count) {
    uint32_t allowed = 0u;
    for (uint32_t index = 0u; index < count; index++) {
        if (kinds[index] == BUCKREAD_LIBRARY || kinds[index] == BUCKREAD_EMBED) allowed |= 1u << index;
    }
    return allowed;
}

static void build_random_tree(const uint8_t *data, size_t size) {
    size_t cursor = 0u;
    uint32_t count = (uint32_t)(take_byte(data, size, &cursor) % (FUZZ_TARGETS - 1u)) + 2u;
    uint32_t kinds[FUZZ_TARGETS];
    uint32_t all_mask = (1u << count) - 1u;
    uint32_t dep_mask;
    rulesteps_kit_clear(&g_tree);
    for (uint32_t index = 0u; index < count; index++) kinds[index] = take_byte(data, size, &cursor) % 5u;
    dep_mask = dep_mask_for(kinds, count);
    for (uint32_t index = 0u; index < count; index++) {
        uint32_t deps = ((uint32_t)take_byte(data, size, &cursor) | ((uint32_t)take_byte(data, size, &cursor) << 8u)) & dep_mask;
        uint32_t exp = ((uint32_t)take_byte(data, size, &cursor) | ((uint32_t)take_byte(data, size, &cursor) << 8u)) & dep_mask;
        uint32_t inc = ((uint32_t)take_byte(data, size, &cursor) | ((uint32_t)take_byte(data, size, &cursor) << 8u)) & all_mask;
        uint32_t pick = (uint32_t)(take_byte(data, size, &cursor) % count);
        write_target_buck(index, kinds[index], deps, exp);
        write_target_files(index, kinds[index], inc, kinds[pick] == BUCKREAD_EMBED ? pick : FUZZ_TARGETS);
    }
}

static void check_unique_output(uint32_t step, const char *path) {
    for (uint32_t prev = 0u; prev < step; prev++) {
        for (uint32_t old = 0u; old < g_output_counts[prev]; old++) {
            require(strcmp(g_outputs[prev][old], path) != 0);
        }
    }
}

static void record_outputs(uint32_t step) {
    require(step < FUZZ_STEPS);
    g_output_counts[step] = g_words.output_count;
    for (uint32_t out = 0u; out < g_words.output_count; out++) {
        core_str_t text = g_words.outputs[out];
        require(text.len < sizeof g_outputs[step][out]);
        memcpy(g_outputs[step][out], text.ptr, text.len);
        g_outputs[step][out][text.len] = '\0';
        check_unique_output(step, g_outputs[step][out]);
    }
}

static bool has_output_in_befores(const rulesteps_step *row, core_str_t text) {
    for (uint32_t bef = 0u; bef < row->before_count; bef++) {
        uint32_t prior = g_steps.befores[row->first_before + bef];
        for (uint32_t out = 0u; out < g_output_counts[prior]; out++) {
            if (core_str_eq(text, core_str_from_cstr(g_outputs[prior][out]))) return true;
        }
    }
    return false;
}

static void check_inputs_from_befores(uint32_t step) {
    const rulesteps_step *row = &g_steps.steps[step];
    for (uint32_t inp = 0u; inp < g_words.input_count; inp++) {
        core_str_t text = g_words.inputs[inp];
        if (!core_str_starts_with(text, core_str_from_cstr("out/"))) continue;
        if (core_str_starts_with(text, core_str_from_cstr("out/given/"))) continue;
        require(has_output_in_befores(row, text));
    }
}

static bool expand_seen_node(uint32_t node) {
    const buildgraph_target *row = &g_graph.targets[node];
    bool changed = false;
    for (uint32_t off = 0u; off < row->use_count; off++) {
        const buildgraph_use *use = &g_graph.uses[row->first_use + off];
        if (use->exported == 0u || use->target == BUILDGRAPH_NONE || g_seen[use->target]) continue;
        g_seen[use->target] = true;
        changed = true;
    }
    return changed;
}

static void mark_seen_public(void) {
    for (uint32_t node = 0u; node < g_graph.target_count; node++) {
        const buildgraph_target *row = &g_graph.targets[node];
        if (!g_seen[node]) continue;
        for (uint32_t off = 0u; off < row->own_count; off++) {
            const buildgraph_own *own = &g_graph.owns[row->first_own + off];
            if (own->field == BUCKREAD_HEADERS) g_public[own->file] = true;
        }
    }
}

static void close_seen_sets(uint32_t start) {
    bool changed = true;
    memset(g_seen, 0, sizeof g_seen);
    memset(g_public, 0, sizeof g_public);
    g_seen[start] = true;
    for (uint32_t off = 0u; off < g_graph.targets[start].use_count; off++) {
        uint32_t used = g_graph.uses[g_graph.targets[start].first_use + off].target;
        if (used != BUILDGRAPH_NONE) g_seen[used] = true;
    }
    while (changed) {
        changed = false;
        for (uint32_t node = 0u; node < g_graph.target_count; node++) {
            if (g_seen[node] && expand_seen_node(node)) changed = true;
        }
    }
    mark_seen_public();
}

static bool expand_file_includes(uint32_t index) {
    const buildgraph_file *current = &g_graph.files[index];
    bool changed = false;
    for (uint32_t off = 0u; off < current->include_count; off++) {
        uint32_t inc = g_graph.includes[current->first_include + off].file;
        if (inc == BUILDGRAPH_NONE || !g_public[inc] || g_files[inc]) continue;
        g_files[inc] = true;
        changed = true;
    }
    return changed;
}

static void check_compile_model(uint32_t step) {
    const rulesteps_step *row = &g_steps.steps[step];
    bool changed = true;
    uint32_t expected = 0u;
    if (row->target >= RULESTEPS_CTEST || row->file == BUILDGRAPH_NONE) return;
    close_seen_sets(row->target);
    memset(g_files, 0, sizeof g_files);
    g_files[row->file] = true;
    while (changed) {
        changed = false;
        for (uint32_t index = 0u; index < g_graph.file_count; index++) {
            if (g_files[index] && expand_file_includes(index)) changed = true;
        }
    }
    for (uint32_t index = 0u; index < g_graph.file_count; index++) {
        if (!g_files[index]) continue;
        expected++;
        require(has_slice(g_words.inputs, g_words.input_count, buildgraph_text(&g_graph, g_graph.files[index].path)));
    }
    require(g_words.input_count >= expected);
}

static bool expand_all_node(uint32_t node) {
    const buildgraph_target *row = &g_graph.targets[node];
    bool changed = false;
    if (row->kind == BUCKREAD_TEST && !g_all_nodes[RULESTEPS_CTEST]) {
        g_all_nodes[RULESTEPS_CTEST] = true;
        changed = true;
    }
    for (uint32_t off = 0u; off < row->use_count; off++) {
        uint32_t used = g_graph.uses[row->first_use + off].target;
        if (used == BUILDGRAPH_NONE || g_all_nodes[used]) continue;
        g_all_nodes[used] = true;
        changed = true;
    }
    return changed;
}

static void check_link_model(uint32_t start) {
    bool changed = true;
    uint32_t expected = 1u;
    memset(g_all_nodes, 0, sizeof g_all_nodes);
    g_all_nodes[start] = true;
    while (changed) {
        changed = false;
        for (uint32_t node = 0u; node < g_graph.target_count; node++) {
            if (g_all_nodes[node] && expand_all_node(node)) changed = true;
        }
    }
    g_all_nodes[start] = false;
    for (uint32_t node = 0u; node < RULESTEPS_NODES; node++) {
        if (g_all_nodes[node] && g_steps.last[node] != BUILDGRAPH_NONE) expected++;
    }
    for (uint32_t idx = 0u; idx < g_words.input_count; idx++) {
        for (uint32_t other = idx + 1u; other < g_words.input_count; other++) {
            require(!core_str_eq(g_words.inputs[idx], g_words.inputs[other]));
        }
    }
    require(g_words.input_count == expected + 1u);
}

static void check_refusals(void) {
    for (uint32_t target = 0u; target < g_graph.target_count; target++) {
        const rulesteps_why *why = &g_steps.why[target];
        if (!g_set.has[target] || why->reason == RULESTEPS_FINE) continue;
        require(g_steps.last[target] == BUILDGRAPH_NONE);
        if (why->reason == RULESTEPS_BELOW) require(g_steps.why[why->below].reason != RULESTEPS_FINE);
    }
}

static void check_mode(buildgraph_mode mode) {
    rulesteps_kit_close(&g_graph, mode, &g_set);
    require(rulesteps_kit_steps(&g_steps, &g_graph, &g_set, mode) == RULESTEPS_MADE);
    check_refusals();
    for (uint32_t step = 0u; step < g_steps.step_count; step++) {
        const rulesteps_step *row = &g_steps.steps[step];
        for (uint32_t bef = 0u; bef < row->before_count; bef++) {
            require(g_steps.befores[row->first_before + bef] < g_steps.step_count);
        }
        require(rulesteps_spell(&g_steps, step, &g_work, &g_words));
        record_outputs(step);
    }
    for (uint32_t step = 0u; step < g_steps.step_count; step++) {
        require(rulesteps_spell(&g_steps, step, &g_work, &g_words));
        check_inputs_from_befores(step);
        if (g_steps.steps[step].kind == RULESTEPS_COMPILE) check_compile_model(step);
        if (g_steps.steps[step].kind >= RULESTEPS_LINK) check_link_model(g_steps.steps[step].target);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 4u) return 0;
    build_random_tree(data, size);
    if (rulesteps_kit_make(&g_graph, &g_tree, &g_graph_work).code != BUILDGRAPH_MADE) return 0;
    check_mode(BUILDGRAPH_RELEASE);
    check_mode(BUILDGRAPH_SANITIZER);
    check_mode(BUILDGRAPH_FUZZ);
    return 0;
}
