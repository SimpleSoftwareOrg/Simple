#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/collect/src/usage_collect_parts.h"

static const core_str_t usage_table_names[USAGE_TABLES] = {{"answers.tsv", 11}, {"refusals.tsv", 12}};

static usage_collect_rc take_row(usage_collect *collect, usage_table table, core_str_t row) {
    usage_seen_rc seen;
    if (table == USAGE_REFUSALS) {
        return usage_limit_read(&collect->reading.limit, row) ? USAGE_COLLECT_OK : USAGE_COLLECT_DAMAGED;
    }
    if (!usage_answer_read(&collect->reading.answer, row)) return USAGE_COLLECT_DAMAGED;
    seen = usage_seen_add(&collect->seen, &collect->reading.answer);
    if (seen == USAGE_SEEN_NEW) return USAGE_COLLECT_OK;
    return seen == USAGE_SEEN_FULL ? USAGE_COLLECT_FULL : USAGE_COLLECT_DAMAGED;
}

static usage_collect_rc take_rows(usage_collect *collect, usage_table table, usage_lines *lines) {
    usage_collect_rc result = USAGE_COLLECT_OK;
    core_str_t row;
    if (!usage_file_size(&collect->state, lines->path, &lines->size)) return USAGE_COLLECT_DAMAGED;
    if (!usage_lines_start(lines, collect->window, collect->window_bytes)) return USAGE_COLLECT_USAGE;
    while (result == USAGE_COLLECT_OK && usage_lines_next(lines, &row)) result = take_row(collect, table, row);
    if (result != USAGE_COLLECT_OK) return result;
    return lines->failed || lines->too_long > 0 ? USAGE_COLLECT_DAMAGED : USAGE_COLLECT_OK;
}

static usage_collect_rc load(usage_collect *collect, usage_table table) {
    usage_block *block = &collect->tables[table];
    usage_lines lines;
    usage_collect_rc result;
    if (!core_buf_init(&block->rows, block->bytes, block->capacity)) return USAGE_COLLECT_USAGE;
    memset(&lines, 0, sizeof lines);
    lines.files = usage_files_of(&collect->state);
    lines.path = usage_table_names[table];
    result = take_rows(collect, table, &lines);
    if (result != USAGE_COLLECT_OK || lines.whole == lines.size) return result;
    if (collect->state.ops->truncate(collect->state.ctx, lines.path, lines.whole) == PORTS_KFS_OK) return result;
    return USAGE_COLLECT_OUTPUT;
}

bool usage_tables_size(const usage_collect *collect, usage_table table, uint64_t *bytes) {
    return usage_file_size(&collect->state, usage_table_names[table], bytes);
}

usage_collect_rc usage_tables_load(usage_collect *collect) {
    usage_collect_rc result = load(collect, USAGE_ANSWERS);
    return result == USAGE_COLLECT_OK ? load(collect, USAGE_REFUSALS) : result;
}

static bool flush(usage_collect *collect, usage_table table) {
    usage_block *block = &collect->tables[table];
    core_str_t rows = core_buf_str(&block->rows);
    const ports_kfs_t *state = &collect->state;
    if (rows.len == 0) return true;
    if (state->ops->append_sync(state->ctx, usage_table_names[table], rows.ptr, rows.len) != PORTS_KFS_OK) return false;
    return core_buf_init(&block->rows, block->bytes, block->capacity);
}

usage_collect_rc usage_tables_flush(usage_collect *collect) {
    return flush(collect, USAGE_ANSWERS) && flush(collect, USAGE_REFUSALS) ? USAGE_COLLECT_OK : USAGE_COLLECT_OUTPUT;
}

static bool put_row(usage_collect *collect, usage_table table) {
    core_buf_t *rows = &collect->tables[table].rows;
    size_t start = core_buf_len(rows);
    bool written = table == USAGE_ANSWERS ? usage_answer_write(&collect->reading.answer, rows)
                                          : usage_limit_write(&collect->reading.limit, rows);
    core_buf_put_char(rows, '\n');
    if (written && !core_buf_overflow(rows)) return true;
    core_buf_truncate(rows, start);
    return false;
}

usage_collect_rc usage_tables_put(usage_collect *collect, usage_table table) {
    if (put_row(collect, table)) return USAGE_COLLECT_OK;
    return flush(collect, table) && put_row(collect, table) ? USAGE_COLLECT_OK : USAGE_COLLECT_OUTPUT;
}
