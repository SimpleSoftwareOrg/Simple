#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/graphask/src/graphask_internal.h"

int graphask_fail(graphask_state *state, int code, const char *reason, core_str_t subject) {
    core_buf_t buffer;
    if (state == NULL) return code;
    if (!core_buf_init(&buffer, state->error_buf, sizeof state->error_buf)) return code;
    core_buf_put_str(&buffer, core_str_from_cstr(reason));
    if (subject.len > 0u) {
        core_buf_put_str(&buffer, core_str_from_cstr(": "));
        core_buf_put_str(&buffer, subject);
    }
    return code;
}

const char *graphask_error(const graphask_state *state) {
    if (state == NULL) return "missing state";
    return state->error_buf;
}

int graphask_compare_bytes(core_str_t left, core_str_t right) {
    size_t shared = left.len < right.len ? left.len : right.len;
    int order = shared == 0u ? 0 : memcmp(left.ptr, right.ptr, shared);
    if (order != 0) return order < 0 ? -1 : 1;
    if (left.len == right.len) return 0;
    return left.len < right.len ? -1 : 1;
}

const char *graphask_kind_name(uint32_t kind) {
    static const char *const names[BUCKREAD_KINDS] = {"c_library", "c_test", "c_fuzz", "c_embed", "c_binary"};
    if (kind >= BUCKREAD_KINDS) return "unknown";
    return names[kind];
}

bool graphask_format_target(const buildgraph *graph, uint32_t target_index, core_buf_t *buffer) {
    const buildgraph_target *target;
    if (graph == NULL || buffer == NULL || target_index >= graph->target_count) return false;
    target = &graph->targets[target_index];
    core_buf_put_str(buffer, core_str_from_cstr("//"));
    core_buf_put_str(buffer, buildgraph_text(graph, graph->packages[target->package].path));
    core_buf_put_char(buffer, ':');
    core_buf_put_str(buffer, buildgraph_text(graph, target->name));
    return !core_buf_overflow(buffer);
}

bool graphask_format_use(const buildgraph *graph, uint32_t use_index, core_buf_t *buffer) {
    const buildgraph_use *use;
    if (graph == NULL || buffer == NULL || use_index >= graph->use_count) return false;
    use = &graph->uses[use_index];
    if (use->cell != 0u) core_buf_put_str(buffer, buildgraph_text(graph, use->cell));
    core_buf_put_str(buffer, core_str_from_cstr("//"));
    core_buf_put_str(buffer, buildgraph_text(graph, use->package));
    core_buf_put_char(buffer, ':');
    core_buf_put_str(buffer, buildgraph_text(graph, use->name));
    return !core_buf_overflow(buffer);
}

bool graphask_format_edge(const buildgraph *graph, graphask_edge edge, core_buf_t *buffer) {
    if (!graphask_format_target(graph, edge.from, buffer)) return false;
    core_buf_put_char(buffer, '\t');
    return graphask_format_use(graph, edge.use_index, buffer);
}

bool graphask_format_hex(const uint8_t *bytes, size_t count, core_buf_t *buffer) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < count; index++) {
        uint8_t value = bytes[index];
        core_buf_put_char(buffer, digits[value >> 4u]);
        core_buf_put_char(buffer, digits[value & 15u]);
    }
    return !core_buf_overflow(buffer);
}

bool graphask_write_buf(const graphask_writer *out, const core_buf_t *buffer) {
    if (out == NULL || out->write == NULL || core_buf_overflow(buffer)) return false;
    return out->write(out->context, core_buf_str(buffer).ptr, core_buf_len(buffer));
}

bool graphask_write_line(graphask_state *state, const graphask_writer *out, core_str_t text) {
    core_buf_t buffer;
    if (!core_buf_init(&buffer, state->line_buf, sizeof state->line_buf)) return false;
    core_buf_put_str(&buffer, text);
    core_buf_put_char(&buffer, '\n');
    return graphask_write_buf(out, &buffer);
}

static core_str_t strip_cell(core_str_t raw) {
    core_str_t simple = core_str_from_cstr("simple//");
    core_str_t local = core_str_from_cstr("//");
    if (core_str_starts_with(raw, simple)) return (core_str_t){raw.ptr + simple.len, raw.len - simple.len};
    if (core_str_starts_with(raw, local)) return (core_str_t){raw.ptr + local.len, raw.len - local.len};
    return raw;
}

static bool is_bad_segment(core_str_t segment) {
    if (segment.len == 0u) return true;
    if (segment.len == 1u && segment.ptr[0] == '.') return true;
    return segment.len == 2u && segment.ptr[0] == '.' && segment.ptr[1] == '.';
}

static bool has_bad_part(core_str_t path) {
    size_t start = 0;
    while (start < path.len) {
        size_t end = start;
        while (end < path.len && path.ptr[end] != '/') end++;
        if (is_bad_segment((core_str_t){path.ptr + start, end - start})) return true;
        start = end + 1u;
    }
    return path.len > 0u && path.ptr[path.len - 1u] == '/';
}

static bool has_bad_byte(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        uint8_t byte = (uint8_t)text.ptr[index];
        if (byte == '\0' || byte == '\\' || byte < ' ') return true;
    }
    return false;
}

bool graphask_parse_package(core_str_t raw, core_str_t *out) {
    core_str_t stripped = strip_cell(raw);
    if (out == NULL || stripped.len > GRAPHASK_MAX_PATH || has_bad_byte(stripped)) return false;
    for (size_t index = 0; index < stripped.len; index++) {
        if (stripped.ptr[index] == ':') return false;
    }
    if (stripped.len > 0u && has_bad_part(stripped)) return false;
    *out = stripped;
    return true;
}

static bool find_single_colon(core_str_t text, size_t *out) {
    size_t colon = text.len;
    for (size_t index = 0; index < text.len; index++) {
        if (text.ptr[index] != ':') continue;
        if (colon != text.len) return false;
        colon = index;
    }
    if (colon == text.len) return false;
    *out = colon;
    return true;
}

bool graphask_parse_target(core_str_t raw, core_str_t *package_out, core_str_t *name_out) {
    core_str_t stripped = strip_cell(raw);
    size_t colon = 0u;
    core_str_t package;
    core_str_t name;
    if (package_out == NULL || name_out == NULL || has_bad_byte(stripped)) return false;
    if (!find_single_colon(stripped, &colon)) return false;
    package = (core_str_t){stripped.ptr, colon};
    name = (core_str_t){stripped.ptr + colon + 1u, stripped.len - colon - 1u};
    if (name.len == 0u || name.len > GRAPHASK_MAX_PATH || !graphask_parse_package(package, package_out)) return false;
    *name_out = name;
    return true;
}

bool graphask_parse_file(core_str_t raw, core_str_t *out) {
    core_str_t prefix = core_str_from_cstr("./");
    core_str_t path = raw;
    if (core_str_starts_with(path, prefix)) {
        path = (core_str_t){path.ptr + prefix.len, path.len - prefix.len};
    }
    if (out == NULL || path.len == 0u || path.len > GRAPHASK_MAX_PATH || path.ptr[0] == '/') return false;
    if (has_bad_byte(path) || has_bad_part(path)) return false;
    *out = path;
    return true;
}
