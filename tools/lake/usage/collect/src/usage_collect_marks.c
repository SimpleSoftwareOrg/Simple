#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/lake/usage/collect/src/usage_collect_parts.h"

enum { USAGE_MARKS_MODE = 0600 };

static const core_str_t usage_marks_name = {"marks", 5};

static bool read_old(usage_collect *collect, core_str_t text, uint64_t answers_bytes) {
    return usage_marks_read(&collect->marks, text, usage_collect_kinds()) && collect->marks.answers_bytes <= answers_bytes;
}

usage_collect_rc usage_collect_marks_load(usage_collect *collect) {
    const ports_kfs_t *state = &collect->state;
    usage_block *old = &collect->marks_old;
    uint64_t answers_bytes = 0;
    size_t length = 0;
    ports_kfs_err_t found = state->ops->read_all(state->ctx, usage_marks_name, (ports_room_t){old->bytes, old->capacity}, &length);
    core_str_t text = {old->bytes, length};
    if (!core_buf_init(&collect->marks_new.rows, collect->marks_new.bytes, collect->marks_new.capacity)) {
        return USAGE_COLLECT_USAGE;
    }
    if (!usage_tables_size(collect, USAGE_ANSWERS, &answers_bytes)) return USAGE_COLLECT_DAMAGED;
    if (found == PORTS_KFS_OK && read_old(collect, text, answers_bytes)) return USAGE_COLLECT_OK;
    usage_list_start(&collect->marks.files);
    if (found == PORTS_KFS_E_NOT_FOUND) return USAGE_COLLECT_OK;
    collect->counts.marks_ignored++;
    return state->ops->remove(state->ctx, usage_marks_name) == PORTS_KFS_OK ? USAGE_COLLECT_OK : USAGE_COLLECT_OUTPUT;
}

usage_mark_use usage_collect_marks_rule(usage_collect *collect, const usage_source *source, usage_mark *mark) {
    usage_mark_use use = usage_marks_rule(&collect->marks, source, &collect->sources, mark);
    if (use == USAGE_MARK_SKIP) {
        collect->counts.unchanged++;
        usage_mark_write(mark, source, usage_collect_kinds(), &collect->marks_new.rows);
    }
    if (use == USAGE_MARK_CONTINUE && !usage_file_kind_of(source->kind)->continues) mark->offset = 0;
    return use;
}

void usage_collect_marks_put(usage_collect *collect, const usage_source *source, uint64_t offset) {
    usage_mark mark = {offset, 0};
    if (!usage_mark_seal(&mark, &collect->sources, source->path)) return;
    usage_mark_write(&mark, source, usage_collect_kinds(), &collect->marks_new.rows);
}

usage_collect_rc usage_collect_marks_save(usage_collect *collect) {
    const ports_kfs_t *state = &collect->state;
    core_buf_t *rows = &collect->marks_new.rows;
    uint64_t answers_bytes = 0;
    core_str_t text;
    if (!usage_tables_size(collect, USAGE_ANSWERS, &answers_bytes)) return USAGE_COLLECT_OUTPUT;
    usage_marks_end(answers_bytes, rows);
    if (core_buf_overflow(rows)) return USAGE_COLLECT_FULL;
    text = core_buf_str(rows);
    if (state->ops->replace(state->ctx, usage_marks_name, (ports_bytes_t){text.ptr, text.len}, USAGE_MARKS_MODE) == PORTS_KFS_OK) {
        return USAGE_COLLECT_OK;
    }
    return USAGE_COLLECT_OUTPUT;
}
