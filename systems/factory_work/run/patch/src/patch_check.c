#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/patch/patch.h"
#include "systems/factory_work/run/patch/src/patch_internal.h"

static patch_verdict scan_file(patch_scan *scan, const patch_line *diff) {
    patch_file file;
    memset(&file, 0, sizeof file);
    patch_verdict verdict = diff_path(diff, &file.path, &file.path_len);
    if (verdict != PATCH_GOOD) {
        return verdict;
    }
    if (!patch_path_ok_bytes(file.path, file.path_len)) {
        return PATCH_ODD_PATH;
    }
    if (patch_path_denied_bytes(file.path, file.path_len)) {
        return PATCH_DENIED;
    }
    verdict = scan_meta(scan, &file);
    if (verdict != PATCH_GOOD) {
        return verdict;
    }
    return finish_file(scan, &file);
}

static patch_verdict scan_one_line(patch_scan *scan, const patch_line *line) {
    if (!line_starts(line, patch_diff_start)) {
        return PATCH_MALFORMED;
    }
    if (scan->sum->files >= PATCH_FILES_MAX) {
        return PATCH_MANY_FILES;
    }
    return scan_file(scan, line);
}

static patch_verdict scan_all(const unsigned char *bytes, size_t len, patch_sum *sum) {
    patch_scan scan;
    scan.bytes = bytes;
    scan.len = len;
    scan.offset = 0;
    scan.sum = sum;
    scan.rows_closed = false;
    patch_line line;
    while (patch_next_line(&scan, &line)) {
        patch_verdict verdict = scan_one_line(&scan, &line);
        if (verdict != PATCH_GOOD) {
            sum->bad_file = sum->files;
            return verdict;
        }
    }
    return PATCH_GOOD;
}

uint8_t patch_check(const unsigned char *bytes, size_t len, patch_sum *sum) {
    if (sum == NULL) {
        return PATCH_MALFORMED;
    }
    memset(sum, 0, sizeof *sum);
    sum->bad_file = PATCH_NO_FILE;
    if (bytes == NULL && len > 0) {
        return PATCH_MALFORMED;
    }
    if (len == 0) {
        return PATCH_EMPTY;
    }
    if (len > PATCH_BYTES_MAX) {
        return PATCH_TOO_LARGE;
    }
    return scan_all(bytes, len, sum) & UINT8_MAX;
}
