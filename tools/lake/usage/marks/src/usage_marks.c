#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/sha256/sha256.h"
#include "tools/lake/usage/marks/usage_marks.h"

enum { USAGE_MARK_CHECK_BYTES = 8, USAGE_MARK_BYTE_BITS = 8 };

static const core_str_t usage_marks_last = {"answers\t", 8};
static const core_str_t usage_marks_tab = {"\t", 1};
static const core_str_t usage_marks_line_end = {"\n", 1};

static bool number_from(core_str_t text, uint64_t *number) {
    return (text.len < 2 || text.ptr[0] != '0') && core_parse_u64(text, number);
}

static bool take_number(core_str_t *rest, uint64_t *number) {
    core_str_t line = *rest;
    core_str_t field;
    return core_str_split_once(line, usage_marks_tab, &field, rest) && number_from(field, number);
}

static bool add_mark(usage_marks *marks, core_str_t line, const usage_list_kinds *kinds) {
    usage_mark *mark = &marks->marks[marks->files.count];
    const usage_source *source = &marks->files.sources[marks->files.count];
    usage_mark found = {0, 0};
    if (!take_number(&line, &found.offset) || !take_number(&line, &found.check)) return false;
    if (usage_list_add(&marks->files, line, kinds) != USAGE_LIST_OK) return false;
    *mark = found;
    return found.offset <= source->size;
}

static bool read_marks(usage_marks *marks, core_str_t text, const usage_list_kinds *kinds) {
    core_str_t line;
    core_str_t rest;
    while (core_str_split_once(text, usage_marks_line_end, &line, &rest)) {
        if (core_str_starts_with(line, usage_marks_last)) {
            line.ptr += usage_marks_last.len;
            line.len -= usage_marks_last.len;
            return rest.len == 0 && number_from(line, &marks->answers_bytes);
        }
        if (!add_mark(marks, line, kinds)) return false;
        text = rest;
    }
    return false;
}

bool usage_marks_read(usage_marks *marks, core_str_t text, const usage_list_kinds *kinds) {
    usage_list_start(&marks->files);
    marks->answers_bytes = 0;
    if (read_marks(marks, text, kinds)) return true;
    usage_list_start(&marks->files);
    return false;
}

bool usage_mark_seal(usage_mark *mark, const usage_files *files, core_str_t path) {
    char tail[USAGE_MARK_TAIL_BYTES];
    uint8_t hash[SHA256_BYTES];
    usage_piece piece = {0, tail, sizeof tail, 0};
    uint32_t index;
    if (mark->offset < sizeof tail) piece.capacity = (size_t)mark->offset;
    piece.offset = mark->offset - piece.capacity;
    if (piece.capacity > 0 && !files->read_at(files->context, path, &piece)) return false;
    if (piece.length != piece.capacity || !sha256_of(tail, piece.length, hash)) return false;
    mark->check = 0;
    for (index = 0; index < USAGE_MARK_CHECK_BYTES; index++) {
        mark->check = (mark->check << USAGE_MARK_BYTE_BITS) | hash[index];
    }
    return true;
}

usage_mark_use usage_marks_rule(const usage_marks *marks, const usage_source *now, const usage_files *files,
                                usage_mark *mark) {
    const usage_source *old = usage_list_find(&marks->files, now->path);
    usage_mark found;
    *mark = (usage_mark){0, 0};
    if (old == NULL || old->kind != now->kind || old->inode != now->inode) return USAGE_MARK_WHOLE;
    found = marks->marks[old - marks->files.sources];
    if (old->size == now->size && old->changed_us == now->changed_us) {
        *mark = found;
        return USAGE_MARK_SKIP;
    }
    if (now->size <= old->size) return USAGE_MARK_WHOLE;
    mark->offset = found.offset;
    if (usage_mark_seal(mark, files, now->path) && mark->check == found.check) return USAGE_MARK_CONTINUE;
    *mark = (usage_mark){0, 0};
    return USAGE_MARK_WHOLE;
}

void usage_mark_write(const usage_mark *mark, const usage_source *source, const usage_list_kinds *kinds,
                      core_buf_t *text) {
    core_buf_put_u64(text, mark->offset);
    core_buf_put_str(text, usage_marks_tab);
    core_buf_put_u64(text, mark->check);
    core_buf_put_str(text, usage_marks_tab);
    usage_source_write(source, kinds, text);
    core_buf_put_str(text, usage_marks_line_end);
}

void usage_marks_end(uint64_t answers_bytes, core_buf_t *text) {
    core_buf_put_str(text, usage_marks_last);
    core_buf_put_u64(text, answers_bytes);
    core_buf_put_str(text, usage_marks_line_end);
}
