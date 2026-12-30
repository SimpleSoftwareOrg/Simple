#ifndef FACTORY_WORK_RUN_PATCH_SRC_PATCH_INTERNAL_H
#define FACTORY_WORK_RUN_PATCH_SRC_PATCH_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/patch/patch.h"

typedef struct patch_line {
    const unsigned char *ptr;
    size_t len;
} patch_line;

typedef struct patch_scan {
    const unsigned char *bytes;
    size_t len;
    size_t offset;
    patch_sum *sum;
    bool rows_closed;
} patch_scan;

typedef struct patch_file {
    const unsigned char *path;
    size_t path_len;
    uint32_t added;
    uint32_t removed;
    bool new_file;
    bool deleted;
    bool old_mode;
    bool new_mode;
    bool index_mode;
    bool runnable;
    bool markers;
} patch_file;

typedef struct hunk_counts {
    size_t old_lines;
    size_t new_lines;
    unsigned char last;
} hunk_counts;

__attribute__((warn_unused_result)) bool patch_path_ok_bytes(const unsigned char *path, size_t len);
__attribute__((warn_unused_result)) bool patch_path_denied_bytes(const unsigned char *path, size_t len);
__attribute__((warn_unused_result)) bool patch_next_line(patch_scan *scan, patch_line *line);
__attribute__((warn_unused_result)) bool patch_line_is_text(const patch_line *line);
__attribute__((warn_unused_result)) bool line_starts(const patch_line *line, const char *start);
extern const char patch_diff_start[];
__attribute__((warn_unused_result)) patch_verdict diff_path(const patch_line *line, const unsigned char **path, size_t *path_len);
__attribute__((warn_unused_result)) patch_verdict scan_meta(patch_scan *scan, patch_file *file);
__attribute__((warn_unused_result)) patch_verdict finish_file(patch_scan *scan, const patch_file *file);

#endif
