#include <string.h>

#include "lib/base/core/parse.h"
#include "tools/landmove/landmove.h"

enum { ROW_MODE = 6, ROW_BEFORE = 15, ROW_AFTER = 56, ROW_WORD = 97, ROW_HEAD = 98 };

static bool take_number(core_str_t *rest, uint32_t *number) {
    size_t count = 0u;
    uint64_t value = 0u;
    while (count < rest->len && rest->ptr[count] >= '0' && rest->ptr[count] <= '9') count++;
    if (!core_parse_u64((core_str_t){rest->ptr, count}, &value) || value >= LANDMOVE_VERSION_PART) return false;
    *number = value & UINT32_MAX;
    rest->ptr += count;
    rest->len -= count;
    return true;
}

bool landmove_parse_version(core_str_t text, uint32_t *version) {
    core_str_t head;
    core_str_t rest;
    uint32_t major = 0u;
    uint32_t minor = 0u;
    *version = 0u;
    if (!core_str_split_once(text, core_str_from_cstr("git version "), &head, &rest) || head.len != 0u) return false;
    if (!take_number(&rest, &major) || rest.len == 0u || rest.ptr[0] != '.') return false;
    rest.ptr += 1u;
    rest.len -= 1u;
    if (!take_number(&rest, &minor)) return false;
    *version = major * LANDMOVE_VERSION_PART + minor;
    return true;
}

static bool take_side(const char *mode, core_str_t hex, bool *there, bool *plain) {
    core_str_t word = {mode, ROW_MODE};
    gitrun_id parsed;
    *there = !core_str_eq(word, core_str_from_cstr("000000"));
    *plain = core_str_eq(word, core_str_from_cstr("100644")) || core_str_eq(word, core_str_from_cstr("100755"));
    return gitrun_id_from(hex, &parsed);
}

static bool row_has_form(core_str_t rows) {
    if (rows.len <= ROW_HEAD + 1u || rows.ptr[0] != ':' || rows.ptr[ROW_HEAD] != '\0') return false;
    return rows.ptr[ROW_MODE + 1] == ' ' && rows.ptr[ROW_BEFORE - 1] == ' ' && rows.ptr[ROW_AFTER - 1] == ' ' && rows.ptr[ROW_WORD - 1] == ' ';
}

bool landmove_parse_row(core_str_t *rows, landmove_row *row) {
    memset(row, 0, sizeof *row);
    if (!row_has_form(*rows)) return false;
    core_str_t before = {rows->ptr + ROW_BEFORE, GITRUN_ID_BYTES};
    core_str_t after = {rows->ptr + ROW_AFTER, GITRUN_ID_BYTES};
    if (!take_side(rows->ptr + 1u, before, &row->before_there, &row->before_plain)) return false;
    if (!take_side(rows->ptr + ROW_MODE + 2u, after, &row->after_there, &row->after_plain)) return false;
    const char *path = rows->ptr + ROW_HEAD + 1u;
    size_t room = rows->len - ROW_HEAD - 1u;
    const char *ends = memchr(path, '\0', room);
    if (ends == NULL || ends == path) return false;
    (void)gitrun_id_from(before, &row->before);
    (void)gitrun_id_from(after, &row->after);
    row->path = (core_str_t){path, (size_t)(ends - path)};
    rows->len = room - row->path.len - 1u;
    rows->ptr = ends + 1u;
    return true;
}

bool landmove_parse_newest(core_str_t text, landmark_mark *room, uint32_t *landing) {
    uint32_t seen = 0u;
    uint32_t read = 0u;
    *landing = 0u;
    while (text.len > 0u) {
        const char *ends = memchr(text.ptr, '\0', text.len);
        size_t length = ends == NULL ? text.len : (size_t)(ends - text.ptr);
        seen += 1u;
        if (landmark_read((core_str_t){text.ptr, length}, room).fault == LANDMARK_FINE) {
            read += 1u;
            if (room->landing > *landing) *landing = room->landing;
        }
        size_t used = ends == NULL ? length : length + 1u;
        text.ptr += used;
        text.len -= used;
    }
    return read != 0u || seen < LANDMOVE_LANDINGS_READ;
}
