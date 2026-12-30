#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/ds/shrun/src/shrun_internal.h"

static bool say_error(shrun *run, const shrun_frame *frame, core_str_t name, const char *why) {
    const core_str_t parts[] = {name, core_str_from_cstr(": "), core_str_from_cstr(why), core_str_from_cstr("\n")};
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) {
        if (!shrun_write_sink(run, frame->sinks[1], parts[index])) break;
    }
    return false;
}

static bool bad_unquoted(core_str_t value) {
    if (value.len == 0) return true;
    for (size_t index = 0; index < value.len; index++) {
        char byte = value.ptr[index];
        if (byte == ' ' || byte == '\t' || byte == '\n' || byte == '*' || byte == '?' || byte == '[' || byte == '\\') return true;
    }
    return false;
}

static bool check_target_vars(shrun *run, uint16_t node) {
    const shline *line = run->call.line;
    uint16_t spot = 0;
    if (!core_narrow_u16(node + 1u, &spot) || spot > SHLINE_NODES) return shrun_other(run);
    while (spot < line->nodes[node].end) {
        if (line->nodes[spot].kind == SHLINE_VARIABLE && !line->nodes[spot].quoted) {
            core_str_t value = {0};
            if (!shrun_value_find(run, shline_text(line, spot), &value)) return shrun_other(run);
            if (bad_unquoted(value)) return shrun_other(run);
        }
        spot = line->nodes[spot].end;
    }
    return true;
}

static bool say_missing(shrun *run, const shrun_frame *frame, core_str_t name, core_str_t path) {
    for (size_t spot = 0; spot < path.len; spot++) {
        if (path.ptr[spot] != '/') continue;
        treerows_entry entry = {0};
        if (shrun_tree_look(run, (core_str_t){path.ptr, spot}, &entry) && entry.row != NULL) {
            return say_error(run, frame, name, "Not a directory");
        }
    }
    return say_error(run, frame, name, "No such file or directory");
}

static core_str_t parent_of(core_str_t path) {
    for (size_t spot = path.len; spot > 0; spot--) {
        if (path.ptr[spot - 1u] == '/') return (core_str_t){path.ptr, spot - 1u};
    }
    return (core_str_t){NULL, 0};
}

static bool save_input_path(shrun *run, shrun_frame *frame, core_str_t path) {
    if (path.len >= TREEROWS_PATH_ROOM) return shrun_other(run);
    memcpy(frame->own.path, path.ptr, path.len);
    frame->own.path[path.len] = 0;
    return true;
}

static bool redirect_input(shrun *run, shrun_frame *frame, core_str_t name, core_str_t path) {
    treerows_entry entry = {0};
    core_str_t bytes = {0};
    bool trailing = name.ptr[name.len - 1u] == '/';
    bool found = shrun_tree_find(run, path, &entry);
    if (run->answer != SHRUN_MORE) return false;
    if (trailing && (!found || entry.row != NULL)) return shrun_other(run);
    if (found && entry.row == NULL) return shrun_other(run);
    if (!found) return say_missing(run, frame, name, path);
    if (!shrun_tree_bytes(run, entry.row, &bytes)) return shrun_other(run);
    if (!shrun_take_input(run, frame, bytes, true)) return false;
    return save_input_path(run, frame, path);
}

static bool check_write_target(shrun *run, core_str_t name, core_str_t path, treerows_entry *entry) {
    treerows_entry parent_entry = {0};
    core_str_t parent = parent_of(path);
    bool trailing = name.ptr[name.len - 1u] == '/';
    bool found = shrun_tree_look(run, path, entry);
    if (trailing && (!found || entry->row != NULL)) return shrun_other(run);
    if (shrun_tree_emptied(run, path) || shrun_tree_emptied(run, parent)) return shrun_other(run);
    if (!found && parent.len != 0) {
        return shrun_tree_look(run, parent, &parent_entry) && parent_entry.row == NULL;
    }
    return true;
}

static bool open_write_slot(shrun *run, shrun_frame *frame, const shline_node *node, core_str_t path) {
    treerows_entry entry = {0};
    bool append = node->flow == SHLINE_APPEND;
    bool exists = shrun_tree_look(run, path, &entry);
    if (shrun_tree_open_has(run, path)) return shrun_other(run);
    if (run->note_count != 0) return shrun_stop_behind(run);
    if (!(append && exists)) {
        treerows_mode mode = exists ? shrun_mode_of(entry.row->mode) : TREEROWS_PLAIN;
        if (!shrun_change_file(run, path, mode, (core_str_t){NULL, 0})) return false;
    }
    if (!shrun_open_capture(run, path, append, &frame->sinks[node->channel - 1u])) return false;
    frame->captures++;
    return true;
}

static bool redirect_write(shrun *run, shrun_frame *frame, const shline_node *node, core_str_t path) {
    core_str_t name = {run->text, run->text_length};
    treerows_entry entry = {0};
    if (!check_write_target(run, name, path, &entry)) {
        return run->answer == SHRUN_MORE ? say_missing(run, frame, name, path) : false;
    }
    if (entry.row == NULL && shrun_tree_look(run, path, &entry)) return say_error(run, frame, name, "Is a directory");
    return open_write_slot(run, frame, node, path);
}

static bool redirect_special(shrun *run, shrun_frame *frame, const shline_node *node, core_str_t name) {
    if (core_str_eq(name, core_str_from_cstr("/dev/null"))) {
        if (node->flow == SHLINE_INPUT) return shrun_take_input(run, frame, (core_str_t){NULL, 0}, true);
        frame->sinks[node->channel - 1u] = -1;
        return true;
    }
    if (core_str_starts_with(name, core_str_from_cstr("/dev/"))) return shrun_other(run);
    return say_error(run, frame, name, "No such file or directory");
}

static bool redirect_file(shrun *run, shrun_frame *frame, uint16_t spot) {
    const shline_node *node = &run->call.line->nodes[spot];
    core_str_t name = {0};
    core_str_t path = {0};
    size_t path_len = 0;
    if (!check_target_vars(run, spot) || !shrun_node_text(run, spot)) return false;
    name = (core_str_t){run->text, run->text_length};
    if (name.len == 0 || core_str_starts_with(name, core_str_from_cstr("/dev/"))) {
        return redirect_special(run, frame, node, name);
    }
    if (!shrun_tree_path(run, name, run->found_path, &path_len)) return false;
    path = (core_str_t){run->found_path, path_len};
    if (node->flow == SHLINE_INPUT) return redirect_input(run, frame, name, path);
    return redirect_write(run, frame, node, path);
}

static bool do_redirect(shrun *run, shrun_frame *frame, uint16_t spot) {
    const shline_node *node = &run->call.line->nodes[spot];
    if (node->flow == SHLINE_COPY) {
        frame->sinks[node->channel - 1u] = frame->sinks[node->source - 1u];
        return true;
    }
    if (node->flow == SHLINE_HERE) {
        if (!shrun_node_text(run, node->body)) return false;
        return shrun_take_input(run, frame, (core_str_t){run->text, run->text_length}, false);
    }
    return redirect_file(run, frame, spot);
}

bool shrun_open_redirects(shrun *run, shrun_frame *frame) {
    const shline *line = run->call.line;
    uint16_t spot = 0;
    if (!core_narrow_u16(frame->node + 1u, &spot) || spot > SHLINE_NODES) return shrun_other(run);
    while (spot < line->nodes[frame->node].end) {
        if (line->nodes[spot].kind == SHLINE_REDIRECT && !do_redirect(run, frame, spot)) return false;
        spot = line->nodes[spot].end;
    }
    return true;
}
