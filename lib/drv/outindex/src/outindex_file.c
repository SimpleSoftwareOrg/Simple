#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/outindex/src/outindex_parts.h"

enum { ROW_BYTES = sizeof(outindex_row), FILE_MODE = 0600 };

static const uint64_t COMPACT_FACTOR = 2u;

static core_str_t file_name(void) {
    return core_str_from_cstr("index");
}

outindex_rc outindex_said(ports_kfs_err_t said) {
    if (said == PORTS_KFS_OK) return OUTINDEX_OK;
    return said == PORTS_KFS_E_NO_SPACE ? OUTINDEX_NO_ROOM : OUTINDEX_FAILED;
}

static uint64_t next_generation(const outindex *index) {
    const uint64_t now = index->ports.clock.ops->now_ms(index->ports.clock.ctx);
    return now > index->generation ? now : index->generation + 1u;
}

static outindex_rc write_anew(outindex *index) {
    const ports_kfs_t files = index->ports.files;
    const uint64_t generation = next_generation(index);
    const uint64_t rows = OUTINDEX_FIXED_ROWS + index->count;
    index->rows[0] = outindex_head(generation);
    const outindex_rc said = outindex_said(files.ops->replace(files.ctx, file_name(), (ports_bytes_t){index->rows, rows * ROW_BYTES}, FILE_MODE));
    if (said != OUTINDEX_OK) return said;
    index->generation = generation;
    index->file_rows = rows;
    return OUTINDEX_OK;
}

static size_t take_rows(outindex *index, size_t whole) {
    size_t taken = 0;
    while (taken < whole && outindex_table_apply(index, &index->window[taken])) taken++;
    index->file_rows += taken;
    return taken;
}

static outindex_rc write_without_the_rest(outindex *index) {
    const ports_kfs_t files = index->ports.files;
    const outindex_rc said = write_anew(index);
    if (said != OUTINDEX_NO_ROOM) return said;
    const outindex_rc emptied = outindex_said(files.ops->truncate(files.ctx, file_name(), 0));
    return emptied == OUTINDEX_OK ? write_anew(index) : emptied;
}

static outindex_rc read_rows(outindex *index) {
    const ports_kfs_t files = index->ports.files;
    size_t whole = OUTINDEX_WINDOW;
    while (whole == OUTINDEX_WINDOW) {
        size_t bytes = 0;
        const uint64_t offset = index->file_rows * ROW_BYTES;
        const ports_kfs_err_t said = files.ops->read_at(files.ctx, file_name(), (ports_kfs_window_t){offset, index->window, sizeof index->window}, &bytes);
        if (said != PORTS_KFS_OK) return outindex_said(said);
        whole = bytes / ROW_BYTES;
        if (take_rows(index, whole) < whole) return write_without_the_rest(index);
        if (bytes % ROW_BYTES != 0u) return outindex_said(files.ops->truncate(files.ctx, file_name(), index->file_rows * ROW_BYTES));
    }
    return OUTINDEX_OK;
}

outindex_rc outindex_catch_up(outindex *index) {
    const ports_kfs_t files = index->ports.files;
    outindex_row head = {0};
    size_t bytes = 0;
    const ports_kfs_err_t said = files.ops->read_at(files.ctx, file_name(), (ports_kfs_window_t){0, &head, sizeof head}, &bytes);
    if (said != PORTS_KFS_OK && said != PORTS_KFS_E_NOT_FOUND) return outindex_said(said);
    const bool begun = bytes == sizeof head && outindex_is_head(&head);
    if (!begun || head.first != index->generation) outindex_table_clear(index);
    if (begun) index->generation = head.first;
    const outindex_rc done = begun ? read_rows(index) : write_anew(index);
    if (done == OUTINDEX_OK) index->doubtful = false;
    return done;
}

static void tidy(outindex *index) {
    const uint64_t live = OUTINDEX_FIXED_ROWS + index->count;
    if (index->file_rows > COMPACT_FACTOR * live && write_anew(index) != OUTINDEX_OK) index->doubtful = true;
}

outindex_rc outindex_flush(outindex *index) {
    const ports_kfs_t files = index->ports.files;
    const size_t count = index->waiting;
    index->waiting = 0;
    if (count == 0u) return OUTINDEX_OK;
    const outindex_rc said = outindex_said(files.ops->append_sync(files.ctx, file_name(), index->window, count * ROW_BYTES));
    if (said != OUTINDEX_OK) {
        outindex_table_clear(index);
        index->doubtful = outindex_catch_up(index) != OUTINDEX_OK;
        return said;
    }
    index->file_rows += count;
    tidy(index);
    return OUTINDEX_OK;
}

outindex_rc outindex_push(outindex *index, outindex_row row) {
    outindex_seal(&row);
    if (!outindex_table_apply(index, &row)) return OUTINDEX_FULL;
    index->window[index->waiting] = row;
    index->waiting++;
    return index->waiting == OUTINDEX_WINDOW ? outindex_flush(index) : OUTINDEX_OK;
}
