#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/graphask/src/graphask_internal.h"

static int write_sorted_targets(graphask_state *state, uint32_t count, const graphask_writer *out) {
    core_buf_t buffer;
    graphask_sort_targets(state, count);
    for (uint32_t index = 0u; index < count; index++) {
        if (!core_buf_init(&buffer, state->line_buf, sizeof state->line_buf)) {
            return graphask_fail(state, GRAPHASK_EXIT_OUTPUT, "output buffer failed", (core_str_t){0});
        }
        if (!graphask_format_target(&state->graph, state->order[index], &buffer)) {
            return graphask_fail(state, GRAPHASK_EXIT_OUTPUT, "target label too long", (core_str_t){0});
        }
        core_buf_put_char(&buffer, '\n');
        if (!graphask_write_buf(out, &buffer)) {
            return graphask_fail(state, GRAPHASK_EXIT_OUTPUT, "cannot write output", (core_str_t){0});
        }
    }
    return GRAPHASK_OK;
}

static int write_set(graphask_state *state, const graphask_writer *out) {
    for (uint32_t index = 0u; index < state->set.count; index++) {
        state->order[index] = state->set.line[index];
    }
    return write_sorted_targets(state, state->set.count, out);
}

static int add_package_or_fail(graphask_state *state, core_str_t raw_package) {
    core_str_t package;
    uint32_t package_index;
    if (!graphask_parse_package(raw_package, &package)) {
        return graphask_fail(state, GRAPHASK_EXIT_USAGE, "invalid package name", raw_package);
    }
    package_index = buildgraph_package_at(&state->graph, package);
    if (package_index == BUILDGRAPH_NONE) {
        return graphask_fail(state, GRAPHASK_EXIT_MISSING, "package not found", raw_package);
    }
    buildgraph_add_package(&state->graph, package_index, &state->set);
    return GRAPHASK_OK;
}

int graphask_ask_touched(graphask_state *state, int count, const char *const *words, const graphask_writer *out) {
    buildgraph_start(&state->set);
    for (int index = 0; index < count; index++) {
        core_str_t raw = core_str_from_cstr(words[index]);
        core_str_t file;
        if (!graphask_parse_file(raw, &file)) {
            return graphask_fail(state, GRAPHASK_EXIT_USAGE, "invalid file path", raw);
        }
        if (!buildgraph_add_touched(&state->graph, file, &state->set)) {
            return graphask_fail(state, GRAPHASK_EXIT_MISSING, "file outside every package", raw);
        }
    }
    buildgraph_add_users(&state->graph, &state->set);
    return write_set(state, out);
}

int graphask_ask_parents(graphask_state *state, core_str_t raw_package, const graphask_writer *out) {
    int status;
    buildgraph_start(&state->set);
    status = add_package_or_fail(state, raw_package);
    if (status != GRAPHASK_OK) return status;
    buildgraph_add_parents(&state->graph, &state->set);
    return write_set(state, out);
}

int graphask_ask_users(graphask_state *state, core_str_t raw_package, const graphask_writer *out) {
    int status;
    buildgraph_start(&state->set);
    status = add_package_or_fail(state, raw_package);
    if (status != GRAPHASK_OK) return status;
    buildgraph_add_users(&state->graph, &state->set);
    return write_set(state, out);
}

int graphask_ask_tests(graphask_state *state, int count, const char *const *words, const graphask_writer *out) {
    uint32_t selected = 0u;
    buildgraph_start(&state->set);
    for (int index = 0; index < count; index++) {
        int status = add_package_or_fail(state, core_str_from_cstr(words[index]));
        if (status != GRAPHASK_OK) return status;
    }
    buildgraph_add_users(&state->graph, &state->set);
    for (uint32_t index = 0u; index < state->set.count; index++) {
        uint32_t target_index = state->set.line[index];
        if (state->graph.targets[target_index].kind == BUCKREAD_TEST) {
            state->order[selected] = target_index;
            selected++;
        }
    }
    return write_sorted_targets(state, selected, out);
}

static bool matches_mode(uint32_t kind, graphask_mode mode) {
    if (mode == GRAPHASK_MODE_ALL) return true;
    if (mode == GRAPHASK_MODE_FUZZ) return kind == BUCKREAD_FUZZ;
    return kind != BUCKREAD_FUZZ;
}

int graphask_ask_required(graphask_state *state, graphask_mode mode, const graphask_writer *out) {
    uint32_t selected = 0u;
    for (uint32_t index = 0u; index < state->graph.target_count; index++) {
        if (matches_mode(state->graph.targets[index].kind, mode)) {
            state->order[selected] = index;
            selected++;
        }
    }
    return write_sorted_targets(state, selected, out);
}

static int lookup_target(graphask_state *state, core_str_t raw_target, uint32_t *target_out) {
    core_str_t package;
    core_str_t name;
    uint32_t target_index;
    if (!graphask_parse_target(raw_target, &package, &name)) {
        return graphask_fail(state, GRAPHASK_EXIT_USAGE, "invalid target label", raw_target);
    }
    target_index = buildgraph_target_at(&state->graph, package, name);
    if (target_index == BUILDGRAPH_NONE) {
        return graphask_fail(state, GRAPHASK_EXIT_MISSING, "target not found", raw_target);
    }
    *target_out = target_index;
    return GRAPHASK_OK;
}

int graphask_ask_digest(graphask_state *state, core_str_t raw_target, const graphask_writer *out) {
    uint32_t target_index = 0u;
    const buildgraph_target *target;
    core_buf_t buffer;
    int status = lookup_target(state, raw_target, &target_index);
    if (status != GRAPHASK_OK) return status;
    target = &state->graph.targets[target_index];
    (void)core_buf_init(&buffer, state->line_buf, sizeof state->line_buf);
    if (!graphask_format_hex(target->digest.bytes, BUILDGRAPH_DIGEST_BYTES, &buffer)) {
        return graphask_fail(state, GRAPHASK_EXIT_OUTPUT, "output buffer failed", (core_str_t){0});
    }
    core_buf_put_char(&buffer, '\n');
    if (!graphask_write_buf(out, &buffer)) {
        return graphask_fail(state, GRAPHASK_EXIT_OUTPUT, "cannot write output", (core_str_t){0});
    }
    if (target->unsure != BUILDGRAPH_SURE) {
        return graphask_fail(state, GRAPHASK_EXIT_GRAPH, "target digest is not known", raw_target);
    }
    return GRAPHASK_OK;
}

int graphask_ask_targets(graphask_state *state, const graphask_writer *out) {
    uint32_t count = state->graph.target_count;
    core_buf_t buffer;
    for (uint32_t index = 0u; index < count; index++) state->order[index] = index;
    graphask_sort_targets(state, count);
    for (uint32_t index = 0u; index < count; index++) {
        uint32_t target_index = state->order[index];
        (void)core_buf_init(&buffer, state->line_buf, sizeof state->line_buf);
        if (!graphask_format_target(&state->graph, target_index, &buffer)) {
            return graphask_fail(state, GRAPHASK_EXIT_OUTPUT, "target label too long", (core_str_t){0});
        }
        core_buf_put_char(&buffer, '\t');
        core_buf_put_str(&buffer, core_str_from_cstr(graphask_kind_name(state->graph.targets[target_index].kind)));
        core_buf_put_char(&buffer, '\n');
        if (!graphask_write_buf(out, &buffer)) {
            return graphask_fail(state, GRAPHASK_EXIT_OUTPUT, "cannot write output", (core_str_t){0});
        }
    }
    return GRAPHASK_OK;
}

static bool write_if_new(graphask_state *state, core_str_t line, size_t *prev_len, const graphask_writer *out) {
    if (*prev_len == line.len && (*prev_len == 0u || memcmp(state->prev_buf, line.ptr, line.len) == 0)) {
        return true;
    }
    memcpy(state->prev_buf, line.ptr, line.len);
    *prev_len = line.len;
    return out->write(out->context, line.ptr, line.len);
}

static int write_sorted_uses(graphask_state *state, uint32_t count, const graphask_writer *out) {
    core_buf_t buffer;
    size_t prev_len = 0u;
    graphask_sort_uses(state, count);
    for (uint32_t offset = 0u; offset < count; offset++) {
        (void)core_buf_init(&buffer, state->line_buf, sizeof state->line_buf);
        if (!graphask_format_use(&state->graph, state->order[offset], &buffer)) {
            return graphask_fail(state, GRAPHASK_EXIT_OUTPUT, "dep label too long", (core_str_t){0});
        }
        core_buf_put_char(&buffer, '\n');
        if (core_buf_overflow(&buffer) || !write_if_new(state, core_buf_str(&buffer), &prev_len, out)) {
            return graphask_fail(state, GRAPHASK_EXIT_OUTPUT, "cannot write output", (core_str_t){0});
        }
    }
    return GRAPHASK_OK;
}

static int write_single_deps(graphask_state *state, core_str_t raw_target, const graphask_writer *out) {
    uint32_t target_index = 0u;
    const buildgraph_target *target;
    int status = lookup_target(state, raw_target, &target_index);
    if (status != GRAPHASK_OK) return status;
    target = &state->graph.targets[target_index];
    for (uint32_t offset = 0u; offset < target->use_count; offset++) {
        state->order[offset] = target->first_use + offset;
    }
    return write_sorted_uses(state, target->use_count, out);
}

static uint32_t gather_edges(graphask_state *state) {
    uint32_t total = 0u;
    for (uint32_t target_index = 0u; target_index < state->graph.target_count; target_index++) {
        const buildgraph_target *target = &state->graph.targets[target_index];
        for (uint32_t offset = 0u; offset < target->use_count; offset++) {
            state->edges[total] = (graphask_edge){target_index, target->first_use + offset};
            total++;
        }
    }
    return total;
}

static int write_all_deps(graphask_state *state, const graphask_writer *out) {
    uint32_t total = gather_edges(state);
    core_buf_t buffer;
    size_t prev_len = 0u;
    graphask_sort_edges(state, total);
    for (uint32_t index = 0u; index < total; index++) {
        (void)core_buf_init(&buffer, state->line_buf, sizeof state->line_buf);
        if (!graphask_format_edge(&state->graph, state->edges[index], &buffer)) {
            return graphask_fail(state, GRAPHASK_EXIT_OUTPUT, "edge line too long", (core_str_t){0});
        }
        core_buf_put_char(&buffer, '\n');
        if (core_buf_overflow(&buffer) || !write_if_new(state, core_buf_str(&buffer), &prev_len, out)) {
            return graphask_fail(state, GRAPHASK_EXIT_OUTPUT, "cannot write output", (core_str_t){0});
        }
    }
    return GRAPHASK_OK;
}

int graphask_ask_deps(graphask_state *state, int count, const char *const *words, const graphask_writer *out) {
    if (count == 0) return write_all_deps(state, out);
    if (count == 1) return write_single_deps(state, core_str_from_cstr(words[0]), out);
    return graphask_fail(state, GRAPHASK_EXIT_USAGE, "deps takes zero or one target", (core_str_t){0});
}
