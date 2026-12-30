#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/units.h"
#include "systems/factory_work/run/patch/patch.h"
#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/patch/src/patch_internal.h"

enum { PATCH_ROW_MAX = 1 + 2 + 1 + 10 + 1 + 10 + 1 + PATCH_PATH_MAX + 1 };

static const char decimal_digits[] = "0123456789";

static bool file_kind_ok(const patch_file *file) {
    if (file->new_file && (file->deleted || file->old_mode || file->new_mode)) {
        return false;
    }
    if (file->deleted && (file->old_mode || file->new_mode)) {
        return false;
    }
    return file->old_mode == file->new_mode;
}

static bool file_change_ok(const patch_file *file) {
    if (file->markers) {
        return true;
    }
    if (file->new_file || file->deleted) {
        return true;
    }
    return file->old_mode && file->new_mode;
}

static bool file_mode_known(const patch_file *file) {
    return file->new_file || file->deleted || file->old_mode || file->index_mode;
}

static bool file_headers_ended(const patch_scan *scan, const patch_file *file) {
    return file->markers || scan->bytes[scan->offset - 1u] == '\n';
}

static char row_kind(const patch_file *file) {
    if (file->new_file) {
        return 'A';
    }
    if (file->deleted) {
        return 'D';
    }
    return 'M';
}

static size_t put_mode(char *out, const patch_file *file) {
    if (!file->runnable && !file->new_mode) {
        return 0;
    }
    const char *mark = file->runnable ? "+x" : "-x";
    memcpy(out, mark, strlen(mark));
    return strlen(mark);
}

static size_t put_decimal(char *out, uint32_t value) {
    char digits[10];
    size_t count = 0;
    do {
        digits[count] = decimal_digits[value % CORE_DECIMAL_BASE];
        value /= CORE_DECIMAL_BASE;
        count += 1u;
    } while (value > 0u);
    for (size_t offset = 0; offset < count; offset++) {
        out[offset] = digits[count - 1u - offset];
    }
    return count;
}

static size_t build_row(const patch_file *file, char *row) {
    size_t offset = 0;
    row[offset] = row_kind(file);
    offset += 1u;
    offset += put_mode(row + offset, file);
    row[offset] = ' ';
    offset += 1u;
    offset += put_decimal(row + offset, file->added);
    row[offset] = ' ';
    offset += 1u;
    offset += put_decimal(row + offset, file->removed);
    row[offset] = ' ';
    offset += 1u;
    memcpy(row + offset, file->path, file->path_len);
    offset += file->path_len;
    row[offset] = '\n';
    offset += 1u;
    return offset;
}

static void append_row(patch_scan *scan, const patch_file *file) {
    char row[PATCH_ROW_MAX];
    uint32_t row_len = core_at_most_u32(build_row(file, row), PATCH_ROW_MAX);
    if (scan->rows_closed || row_len > PATCH_ROWS_BYTES - scan->sum->rows_bytes) {
        scan->rows_closed = true;
        return;
    }
    memcpy(scan->sum->rows + scan->sum->rows_bytes, row, row_len);
    scan->sum->rows_bytes += row_len;
}

patch_verdict finish_file(patch_scan *scan, const patch_file *file) {
    if (!file_kind_ok(file) || !file_change_ok(file)) {
        return PATCH_MALFORMED;
    }
    if (!file_headers_ended(scan, file)) {
        return PATCH_MALFORMED;
    }
    if (!file_mode_known(file)) {
        return PATCH_BAD_MODE;
    }
    append_row(scan, file);
    scan->sum->added += file->added;
    scan->sum->removed += file->removed;
    scan->sum->files += 1u;
    return PATCH_GOOD;
}
