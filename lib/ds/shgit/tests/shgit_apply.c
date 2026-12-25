#include <string.h>

#include "lib/ds/shgit/tests/shgit_kit.h"

enum { APPLY_FILES = 64, APPLY_TEXT = 16384, TEN = 10 };

typedef struct apply_file {
    bool used;
    treerows_mode mode;
    char path[TREEROWS_PATH_ROOM];
    size_t path_length;
    char text[APPLY_TEXT];
    size_t length;
} apply_file;

typedef struct apply_walk {
    const treerows_row *row;
    size_t length;
    treerows_cursor cursor;
    char path[TREEROWS_PATH_ROOM];
} apply_walk;

static apply_file g_files[APPLY_FILES];
static size_t g_file_count;
static apply_walk g_walk;
static char g_buffer[APPLY_TEXT];
static size_t g_buffer_length;

static treerows_mode mode_of(uint8_t raw) {
    if (raw == TREEROWS_PLAIN) return TREEROWS_PLAIN;
    if (raw == TREEROWS_EXECUTABLE) return TREEROWS_EXECUTABLE;
    if (raw == TREEROWS_LINK) return TREEROWS_LINK;
    if (raw == TREEROWS_REPOSITORY) return TREEROWS_REPOSITORY;
    return TREEROWS_GONE;
}

static void walk_climb(void) {
    size_t whole = g_walk.length;
    while (g_walk.length > 0 && g_walk.path[g_walk.length - 1u] != '/') g_walk.length--;
    g_walk.cursor.length = whole - g_walk.length;
    memcpy(g_walk.cursor.last, g_walk.path + g_walk.length, g_walk.cursor.length);
    if (g_walk.length > 0) g_walk.length--;
}

static bool append_entry_name(core_str_t name) {
    size_t slash = g_walk.length > 0 ? 1u : 0;
    if (g_walk.length + slash + name.len > TREEROWS_PATH_MOST) return false;
    if (slash != 0) {
        g_walk.path[g_walk.length] = '/';
        g_walk.length++;
    }
    memcpy(g_walk.path + g_walk.length, name.ptr, name.len);
    g_walk.length += name.len;
    return true;
}

static bool walk_next(const treerows_port *port) {
    treerows_entry entry = {0};
    if (g_walk.row != NULL) walk_climb();
    for (;;) {
        core_str_t folder = {g_walk.path, g_walk.length};
        if (!port->list(port->context, folder, &g_walk.cursor, &entry)) {
            if (g_walk.length == 0) return false;
            walk_climb();
            continue;
        }
        if (!append_entry_name(entry.name)) return false;
        g_walk.row = entry.row;
        if (entry.row != NULL) return true;
        g_walk.cursor.length = 0;
    }
}

static apply_file *find_copy(core_str_t path) {
    for (size_t index = 0; index < g_file_count; index++) {
        if (!g_files[index].used) continue;
        if (core_str_eq((core_str_t){g_files[index].path, g_files[index].path_length}, path)) return &g_files[index];
    }
    return NULL;
}

static apply_file *add_copy(core_str_t path, treerows_mode mode, core_str_t text) {
    apply_file *file;
    if (g_file_count >= APPLY_FILES || path.len > TREEROWS_PATH_MOST || text.len > APPLY_TEXT) return NULL;
    file = &g_files[g_file_count];
    g_file_count++;
    file->used = true;
    file->mode = mode;
    file->path_length = path.len;
    memcpy(file->path, path.ptr, path.len);
    file->length = text.len;
    if (text.len != 0) memcpy(file->text, text.ptr, text.len);
    return file;
}

static bool load_version(void) {
    const treerows_port *port = shgit_kit_port(SHGIT_KIT_VERSION);
    core_str_t bytes;
    g_file_count = 0;
    memset(&g_walk, 0, sizeof g_walk);
    while (walk_next(port)) {
        if (!port->bytes(port->context, g_walk.row, &bytes)) return false;
        if (add_copy((core_str_t){g_walk.path, g_walk.length}, mode_of(g_walk.row->mode), bytes) == NULL) return false;
    }
    return true;
}

static bool next_line(core_str_t *rest, core_str_t *line) {
    size_t pos = 0;
    if (rest->len == 0) return false;
    while (pos < rest->len && rest->ptr[pos] != '\n') pos++;
    if (pos == rest->len) return false;
    *line = (core_str_t){rest->ptr, pos};
    rest->ptr += pos + 1u;
    rest->len -= pos + 1u;
    return true;
}

static bool peek_line(core_str_t rest, core_str_t *line) {
    return next_line(&rest, line);
}

static treerows_mode parse_mode(core_str_t text) {
    if (core_str_eq(text, core_str_from_cstr("100644"))) return TREEROWS_PLAIN;
    if (core_str_eq(text, core_str_from_cstr("100755"))) return TREEROWS_EXECUTABLE;
    if (core_str_eq(text, core_str_from_cstr("120000"))) return TREEROWS_LINK;
    return TREEROWS_GONE;
}

static bool parse_number(core_str_t *text, size_t *out) {
    size_t value = 0;
    size_t used = 0;
    while (used < text->len) {
        uint8_t byte = (uint8_t)text->ptr[used];
        if (byte < '0' || byte > '9') break;
        value = value * TEN + (byte - '0');
        used++;
    }
    if (used == 0) return false;
    text->ptr += used;
    text->len -= used;
    *out = value;
    return true;
}

static bool parse_range(core_str_t *text, char sign, size_t *start, size_t *count) {
    if (text->len == 0 || text->ptr[0] != sign) return false;
    text->ptr++;
    text->len--;
    if (!parse_number(text, start)) return false;
    *count = 1u;
    if (text->len > 0 && text->ptr[0] == ',') {
        text->ptr++;
        text->len--;
        return parse_number(text, count);
    }
    return true;
}

static bool append_bytes(const char *data, size_t length) {
    if (length > APPLY_TEXT - g_buffer_length) return false;
    if (length != 0) memcpy(g_buffer + g_buffer_length, data, length);
    g_buffer_length += length;
    return true;
}

static size_t old_offset(core_str_t text, size_t line_no) {
    size_t current = 1u;
    size_t pos = 0;
    while (current < line_no && pos < text.len) {
        if (text.ptr[pos] == '\n') current++;
        pos++;
    }
    return pos;
}

static core_str_t old_line_at(core_str_t text, size_t line_no, bool *has_newline) {
    size_t start = old_offset(text, line_no);
    size_t pos = start;
    while (pos < text.len && text.ptr[pos] != '\n') pos++;
    *has_newline = pos < text.len && text.ptr[pos] == '\n';
    return (core_str_t){text.ptr + start, pos - start};
}

static bool consume_no_end(core_str_t *rest) {
    core_str_t next;
    if (peek_line(*rest, &next) && core_str_eq(next, core_str_from_cstr("\\ No newline at end of file"))) {
        (void)next_line(rest, &next);
        return true;
    }
    return false;
}

static bool check_old_line(core_str_t old_text, size_t line_no, core_str_t body, bool no_end) {
    bool has_nl = false;
    core_str_t want = old_line_at(old_text, line_no, &has_nl);
    return core_str_eq(want, body) && has_nl != no_end;
}

static bool append_new_line(core_str_t body, bool no_end) {
    if (!append_bytes(body.ptr, body.len)) return false;
    return no_end || append_bytes("\n", 1u);
}

static bool apply_hunk_line(core_str_t *rest, core_str_t old_text, size_t old_info[2], size_t seen[2]) {
    core_str_t line;
    core_str_t body;
    bool no_end;
    if (!next_line(rest, &line) || line.len == 0) return false;
    body = (core_str_t){line.ptr + 1u, line.len - 1u};
    no_end = consume_no_end(rest);
    if (line.ptr[0] == ' ' || line.ptr[0] == '-') {
        if (!check_old_line(old_text, old_info[0] + seen[0], body, no_end)) return false;
        seen[0]++;
    }
    if (line.ptr[0] == ' ' || line.ptr[0] == '+') {
        if (!append_new_line(body, no_end)) return false;
        seen[1]++;
        return true;
    }
    return line.ptr[0] == '-';
}

static bool parse_hunk_header(core_str_t line, size_t old_info[2], size_t new_info[2]) {
    core_str_t scan = {line.ptr + 3u, line.len - 3u};
    if (!parse_range(&scan, '-', &old_info[0], &old_info[1])) return false;
    if (scan.len == 0 || scan.ptr[0] != ' ') return false;
    scan.ptr++;
    scan.len--;
    return parse_range(&scan, '+', &new_info[0], &new_info[1]);
}

static bool apply_one_hunk(core_str_t *rest, core_str_t old_text, size_t *copied) {
    core_str_t line;
    size_t old_info[2] = {0, 0};
    size_t new_info[2] = {0, 0};
    size_t seen[2] = {0, 0};
    size_t target;
    (void)next_line(rest, &line);
    if (!parse_hunk_header(line, old_info, new_info)) return false;
    target = old_info[1] == 0 ? old_offset(old_text, old_info[0] + 1u) : old_offset(old_text, old_info[0]);
    if (target < *copied || !append_bytes(old_text.ptr + *copied, target - *copied)) return false;
    while (seen[0] < old_info[1] || seen[1] < new_info[1]) {
        if (!apply_hunk_line(rest, old_text, old_info, seen)) return false;
    }
    *copied = old_offset(old_text, old_info[0] + old_info[1]);
    return seen[0] == old_info[1] && seen[1] == new_info[1];
}

static bool apply_hunks(core_str_t *rest, apply_file *file) {
    core_str_t old_text = {file->text, file->length};
    core_str_t line;
    size_t copied = 0;
    g_buffer_length = 0;
    while (peek_line(*rest, &line) && core_str_starts_with(line, core_str_from_cstr("@@ "))) {
        if (!apply_one_hunk(rest, old_text, &copied)) return false;
    }
    if (!append_bytes(old_text.ptr + copied, old_text.len - copied)) return false;
    memcpy(file->text, g_buffer, g_buffer_length);
    file->length = g_buffer_length;
    return true;
}

static bool apply_section_body(core_str_t *rest, apply_file *file, bool is_delete) {
    core_str_t line;
    if (!peek_line(*rest, &line) || !core_str_starts_with(line, core_str_from_cstr("--- "))) {
        if (is_delete) file->used = false;
        return true;
    }
    (void)next_line(rest, &line);
    if (!next_line(rest, &line) || !core_str_starts_with(line, core_str_from_cstr("+++ "))) return false;
    if (!apply_hunks(rest, file)) return false;
    if (is_delete) file->used = false;
    return true;
}

static bool parse_diff_git(core_str_t line, core_str_t *path) {
    core_str_t rest;
    size_t half;
    if (!core_str_starts_with(line, core_str_from_cstr("diff --git a/"))) return false;
    rest = (core_str_t){line.ptr + 11u, line.len - 11u};
    if (rest.len < 5u || (rest.len % 2u) == 0) return false;
    half = (rest.len - 1u) / 2u;
    if (rest.ptr[half] != ' ' || rest.ptr[0] != 'a' || rest.ptr[half + 1u] != 'b') return false;
    if (memcmp(rest.ptr + 2u, rest.ptr + half + 3u, half - 2u) != 0) return false;
    *path = (core_str_t){rest.ptr + 2u, half - 2u};
    return true;
}

static bool apply_new_mode(core_str_t *rest, core_str_t path, apply_file **slot) {
    core_str_t line;
    treerows_mode mode;
    (void)next_line(rest, &line);
    mode = parse_mode((core_str_t){line.ptr + 14u, line.len - 14u});
    if (*slot != NULL || mode == TREEROWS_GONE) return false;
    *slot = add_copy(path, mode, (core_str_t){"", 0});
    return *slot != NULL;
}

static bool apply_mode_change(core_str_t *rest, apply_file *slot, treerows_mode old_mode) {
    core_str_t line;
    treerows_mode new_mode;
    if (!next_line(rest, &line) || !core_str_starts_with(line, core_str_from_cstr("new mode "))) return false;
    new_mode = parse_mode((core_str_t){line.ptr + 9u, line.len - 9u});
    if (slot == NULL || slot->mode != old_mode || new_mode == TREEROWS_GONE) return false;
    slot->mode = new_mode;
    return true;
}

static bool apply_mode_header(core_str_t *rest, core_str_t path, apply_file **slot, bool *is_delete) {
    core_str_t line;
    *is_delete = false;
    *slot = find_copy(path);
    if (!peek_line(*rest, &line)) return *slot != NULL;
    if (core_str_starts_with(line, core_str_from_cstr("new file mode "))) return apply_new_mode(rest, path, slot);
    if (core_str_starts_with(line, core_str_from_cstr("deleted file mode "))) {
        (void)next_line(rest, &line);
        treerows_mode mode = parse_mode((core_str_t){line.ptr + 18u, line.len - 18u});
        if (*slot == NULL || (*slot)->mode != mode) return false;
        *is_delete = true;
        return true;
    }
    if (!core_str_starts_with(line, core_str_from_cstr("old mode "))) return *slot != NULL;
    (void)next_line(rest, &line);
    return apply_mode_change(rest, *slot, parse_mode((core_str_t){line.ptr + 9u, line.len - 9u}));
}

static bool matches_work(void) {
    const treerows_port *work = shgit_kit_port(SHGIT_KIT_WORK);
    core_str_t bytes;
    size_t work_count = 0;
    size_t live_count = 0;
    memset(&g_walk, 0, sizeof g_walk);
    while (walk_next(work)) {
        apply_file *file = find_copy((core_str_t){g_walk.path, g_walk.length});
        if (file == NULL || file->mode != g_walk.row->mode) return false;
        if (!work->bytes(work->context, g_walk.row, &bytes)) return false;
        if (!core_str_eq((core_str_t){file->text, file->length}, bytes)) return false;
        work_count++;
    }
    for (size_t index = 0; index < g_file_count; index++) {
        if (g_files[index].used) live_count++;
    }
    return live_count == work_count;
}

bool shgit_kit_apply(core_str_t patch) {
    core_str_t rest = patch;
    core_str_t line;
    core_str_t path;
    apply_file *file;
    bool is_delete;
    if (!load_version()) return false;
    while (next_line(&rest, &line)) {
        if (!parse_diff_git(line, &path)) return false;
        if (!apply_mode_header(&rest, path, &file, &is_delete)) return false;
        if (!apply_section_body(&rest, file, is_delete)) return false;
    }
    return matches_work();
}
