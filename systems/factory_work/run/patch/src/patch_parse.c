#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/units.h"
#include "systems/factory_work/run/patch/patch.h"
#include "systems/factory_work/run/patch/src/patch_internal.h"

enum {
    PATCH_HASH_MAX = 40,
    DIFF_PATHS = 2,
    OLD_SIDE_BYTES = sizeof "a/" - 1,
    NEW_SIDE_BYTES = sizeof " b/" - 1,
    DIFF_SIDES_BYTES = OLD_SIDE_BYTES + NEW_SIDE_BYTES,
    MODE_BYTES = sizeof "100755" - 1,
    HASH_DOTS_BYTES = sizeof ".." - 1
};

const char patch_diff_start[] = "diff --git ";
static const char old_side[] = "a/";
static const char new_side[] = " b/";
static const char minus_start[] = "--- ";
static const char no_file[] = "/dev/null";
static const char runnable_mode[] = "100755";

static const char patch_no_newline[] = "\\ No newline at end of file";

bool patch_next_line(patch_scan *scan, patch_line *line) {
    if (scan->offset >= scan->len) {
        return false;
    }
    size_t start = scan->offset;
    const unsigned char *newline = memchr(scan->bytes + start, '\n', scan->len - start);
    size_t end = newline == NULL ? scan->len : (size_t)(newline - scan->bytes);
    scan->offset = newline == NULL ? scan->len : end + 1u;
    line->ptr = scan->bytes + start;
    line->len = end - start;
    return true;
}

bool line_starts(const patch_line *line, const char *start) {
    size_t length = strlen(start);
    return line->len >= length && memcmp(line->ptr, start, length) == 0;
}

static patch_line line_behind(const patch_line *line, const char *start) {
    size_t length = strlen(start);
    return (patch_line){line->ptr + length, line->len - length};
}

static bool line_is(const patch_line *line, const char *text) {
    return line->len == strlen(text) && line_starts(line, text);
}

static bool binary_line(const patch_line *line) {
    if (line_is(line, "GIT binary patch")) {
        return true;
    }
    return line_starts(line, "Binary files ");
}

static bool diff_shape(const patch_line *names, size_t *path_len) {
    if (names->len < DIFF_SIDES_BYTES || (names->len - DIFF_SIDES_BYTES) % DIFF_PATHS != 0u) {
        return false;
    }
    size_t size = (names->len - DIFF_SIDES_BYTES) / DIFF_PATHS;
    const unsigned char *old_path = names->ptr + OLD_SIDE_BYTES;
    if (!line_starts(names, old_side) || memcmp(old_path + size, new_side, NEW_SIDE_BYTES) != 0) {
        return false;
    }
    if (size > 0 && memcmp(old_path, old_path + size + NEW_SIDE_BYTES, size) != 0) {
        return false;
    }
    *path_len = size;
    return true;
}

patch_verdict diff_path(const patch_line *line, const unsigned char **path, size_t *path_len) {
    if (!line_starts(line, patch_diff_start)) {
        return PATCH_MALFORMED;
    }
    patch_line names = line_behind(line, patch_diff_start);
    if (names.len > 0 && names.ptr[0] == '"') {
        return PATCH_ODD_PATH;
    }
    if (!diff_shape(&names, path_len)) {
        return PATCH_MALFORMED;
    }
    *path = names.ptr + OLD_SIDE_BYTES;
    return PATCH_GOOD;
}

static patch_verdict mode_verdict(patch_line mode) {
    if (line_is(&mode, "120000")) {
        return PATCH_LINK;
    }
    if (line_is(&mode, "160000")) {
        return PATCH_SUBMODULE;
    }
    if (line_is(&mode, "100644") || line_is(&mode, runnable_mode)) {
        return PATCH_GOOD;
    }
    return PATCH_BAD_MODE;
}

static bool take_mode_line(const patch_line *line, const char *start, patch_verdict *verdict) {
    if (!line_starts(line, start)) {
        return false;
    }
    *verdict = mode_verdict(line_behind(line, start));
    return true;
}

static bool hex_ok(const unsigned char *text, size_t len) {
    if (len == 0 || len > PATCH_HASH_MAX) {
        return false;
    }
    for (size_t offset = 0; offset < len; offset++) {
        unsigned char byte = text[offset];
        bool digit = byte >= '0' && byte <= '9';
        bool alpha = (byte >= 'a' && byte <= 'f') || (byte >= 'A' && byte <= 'F');
        if (!digit && !alpha) {
            return false;
        }
    }
    return true;
}

static bool hash_pair_ok(const unsigned char *text, size_t len) {
    const unsigned char *dot = memchr(text, '.', len);
    if (dot == NULL) {
        return false;
    }
    size_t left = (size_t)(dot - text);
    if (left == 0 || left + HASH_DOTS_BYTES > len || text[left + 1u] != '.') {
        return false;
    }
    return hex_ok(text, left) && hex_ok(text + left + HASH_DOTS_BYTES, len - left - HASH_DOTS_BYTES);
}

static bool parse_index_line(const patch_line *line, patch_file *file, patch_verdict *verdict) {
    static const char start[] = "index ";
    if (!line_starts(line, start)) {
        return false;
    }
    patch_line rest = line_behind(line, start);
    const unsigned char *space = memchr(rest.ptr, ' ', rest.len);
    size_t hash_len = space == NULL ? rest.len : (size_t)(space - rest.ptr);
    if (!hash_pair_ok(rest.ptr, hash_len)) {
        *verdict = PATCH_MALFORMED;
        return true;
    }
    if (space == NULL) {
        *verdict = PATCH_GOOD;
        return true;
    }
    file->index_mode = true;
    *verdict = mode_verdict((patch_line){space + 1, rest.len - hash_len - 1u});
    return true;
}

static bool mode_runs(const patch_line *line) {
    return line->len >= MODE_BYTES && memcmp(line->ptr + line->len - MODE_BYTES, runnable_mode, MODE_BYTES) == 0;
}

static bool new_mode_line(const patch_line *line, patch_file *file, patch_verdict *verdict) {
    if (take_mode_line(line, "new file mode ", verdict)) {
        file->new_file = true;
    } else if (take_mode_line(line, "new mode ", verdict)) {
        file->new_mode = true;
    } else {
        return false;
    }
    file->runnable = mode_runs(line);
    return true;
}

static bool mode_header_line(const patch_line *line, patch_file *file, patch_verdict *verdict) {
    if (take_mode_line(line, "deleted file mode ", verdict)) {
        file->deleted = true;
        return true;
    }
    if (take_mode_line(line, "old mode ", verdict)) {
        file->old_mode = true;
        return true;
    }
    return new_mode_line(line, file, verdict);
}

static bool header_line(const patch_line *line, patch_file *file, patch_verdict *verdict) {
    if (binary_line(line)) {
        *verdict = PATCH_BINARY;
        return true;
    }
    if (mode_header_line(line, file, verdict)) {
        return true;
    }
    if (parse_index_line(line, file, verdict)) {
        return true;
    }
    return false;
}

static bool marker_path_matches(const patch_line *marker, const patch_file *file, const char *side) {
    if (!line_starts(marker, side)) {
        return false;
    }
    patch_line path = line_behind(marker, side);
    return path.len == file->path_len && (path.len == 0 || memcmp(path.ptr, file->path, path.len) == 0);
}

static patch_verdict minus_marker(const patch_line *line, const patch_file *file) {
    if (!line_starts(line, minus_start)) {
        return PATCH_MALFORMED;
    }
    patch_line marker = line_behind(line, minus_start);
    if (line_is(&marker, no_file)) {
        return file->new_file ? PATCH_GOOD : PATCH_MALFORMED;
    }
    if (file->new_file || !marker_path_matches(&marker, file, old_side)) {
        return PATCH_MALFORMED;
    }
    return PATCH_GOOD;
}

static patch_verdict plus_marker(const patch_line *line, const patch_file *file) {
    static const char start[] = "+++ ";
    if (!line_starts(line, start)) {
        return PATCH_MALFORMED;
    }
    patch_line marker = line_behind(line, start);
    if (line_is(&marker, no_file)) {
        return file->deleted ? PATCH_GOOD : PATCH_MALFORMED;
    }
    if (file->deleted || !marker_path_matches(&marker, file, "b/")) {
        return PATCH_MALFORMED;
    }
    return PATCH_GOOD;
}

static bool take_number(const unsigned char *ptr, size_t len, size_t *offset, size_t *out) {
    size_t start = *offset;
    size_t value = 0;
    while (*offset < len && ptr[*offset] >= '0' && ptr[*offset] <= '9') {
        size_t digit = (size_t)(ptr[*offset] - '0');
        if (value > (SIZE_MAX - digit) / CORE_DECIMAL_BASE) {
            return false;
        }
        value = value * CORE_DECIMAL_BASE + digit;
        *offset += 1u;
    }
    *out = value;
    return *offset > start;
}

static bool take_literal(const unsigned char *ptr, size_t len, size_t *offset, const char *text) {
    size_t text_len = strlen(text);
    if (len - *offset < text_len || memcmp(ptr + *offset, text, text_len) != 0) {
        return false;
    }
    *offset += text_len;
    return true;
}

static bool take_count_field(const unsigned char *ptr, size_t len, size_t *offset, size_t *lines) {
    if (!take_number(ptr, len, offset, lines)) {
        return false;
    }
    if (*offset >= len || ptr[*offset] != ',') {
        *lines = 1u;
        return true;
    }
    *offset += 1u;
    return take_number(ptr, len, offset, lines);
}

static bool parse_hunk_fields(const unsigned char *ptr, size_t len, size_t *offset, hunk_counts *counts) {
    if (!take_count_field(ptr, len, offset, &counts->old_lines)) {
        return false;
    }
    if (!take_literal(ptr, len, offset, " +")) {
        return false;
    }
    if (!take_count_field(ptr, len, offset, &counts->new_lines)) {
        return false;
    }
    return take_literal(ptr, len, offset, " @@");
}

static bool parse_hunk_header(const patch_line *line, hunk_counts *counts) {
    static const char start[] = "@@ -";
    if (!line_starts(line, start)) {
        return false;
    }
    size_t offset = strlen(start);
    hunk_counts found = {0};
    if (!parse_hunk_fields(line->ptr, line->len, &offset, &found)) {
        return false;
    }
    if (offset < line->len && line->ptr[offset] != ' ') {
        return false;
    }
    counts->old_lines = found.old_lines;
    counts->new_lines = found.new_lines;
    return true;
}

bool patch_hunk(const char *line, size_t len, uint32_t *old_lines, uint32_t *new_lines) {
    patch_line header = {(const unsigned char *)line, len};
    hunk_counts counts;
    if (line == NULL || !parse_hunk_header(&header, &counts)) {
        return false;
    }
    if (counts.old_lines > UINT32_MAX || counts.new_lines > UINT32_MAX) {
        return false;
    }
    *old_lines = counts.old_lines & UINT32_MAX;
    *new_lines = counts.new_lines & UINT32_MAX;
    return true;
}

static bool read_body_line(patch_scan *scan, patch_line *line) {
    if (!patch_next_line(scan, line)) {
        return false;
    }
    if (line->len == 0) {
        return false;
    }
    return memchr(line->ptr, 0, line->len) == NULL;
}

static bool consume_old(unsigned char marker, hunk_counts *left) {
    if (marker == '-' && left->old_lines > 0) {
        left->old_lines -= 1u;
        return true;
    }
    return false;
}

static bool consume_new(unsigned char marker, hunk_counts *left) {
    if (marker == '+' && left->new_lines > 0) {
        left->new_lines -= 1u;
        return true;
    }
    return false;
}

static bool ends_its_side(const patch_line *line, const hunk_counts *left) {
    if (!line_is(line, patch_no_newline)) {
        return false;
    }
    if (left->last == '-') {
        return left->old_lines == 0;
    }
    if (left->last == '+') {
        return left->new_lines == 0;
    }
    return left->last == ' ' && left->old_lines == 0 && left->new_lines == 0;
}

static patch_verdict mark_body(const patch_line *line, hunk_counts *left, patch_file *file) {
    unsigned char marker = line->ptr[0];
    if (marker == ' ' && left->old_lines > 0 && left->new_lines > 0) {
        left->old_lines -= 1u;
        left->new_lines -= 1u;
        return PATCH_GOOD;
    }
    if (consume_old(marker, left)) {
        file->removed += 1u;
        return PATCH_GOOD;
    }
    if (consume_new(marker, left)) {
        file->added += 1u;
        return patch_line_is_text(line) ? PATCH_GOOD : PATCH_BINARY;
    }
    return PATCH_MALFORMED;
}

static patch_verdict take_body_line(patch_scan *scan, hunk_counts *left, patch_file *file) {
    patch_line line;
    if (!read_body_line(scan, &line)) {
        return PATCH_MALFORMED;
    }
    if (line.ptr[0] == '\\' && !ends_its_side(&line, left)) {
        return PATCH_MALFORMED;
    }
    left->last = line.ptr[0];
    return left->last == '\\' ? PATCH_GOOD : mark_body(&line, left, file);
}

static patch_verdict take_optional_newline(patch_scan *scan, const hunk_counts *left) {
    size_t before = scan->offset;
    patch_line line;
    if (!patch_next_line(scan, &line)) {
        return PATCH_GOOD;
    }
    if (line.len == 0 || line.ptr[0] != '\\') {
        scan->offset = before;
        return PATCH_GOOD;
    }
    return ends_its_side(&line, left) ? PATCH_GOOD : PATCH_MALFORMED;
}

static patch_verdict parse_body(patch_scan *scan, hunk_counts counts, patch_file *file) {
    while (counts.old_lines > 0 || counts.new_lines > 0) {
        patch_verdict verdict = take_body_line(scan, &counts, file);
        if (verdict != PATCH_GOOD) return verdict;
    }
    return take_optional_newline(scan, &counts);
}

static patch_verdict parse_hunk(patch_scan *scan, const patch_line *line, patch_file *file) {
    hunk_counts counts = {0};
    if (!parse_hunk_header(line, &counts)) {
        return PATCH_MALFORMED;
    }
    return parse_body(scan, counts, file);
}

static patch_verdict parse_remaining_hunks(patch_scan *scan, patch_file *file) {
    for (;;) {
        size_t before = scan->offset;
        patch_line line;
        if (!patch_next_line(scan, &line)) {
            return PATCH_GOOD;
        }
        if (line_starts(&line, patch_diff_start)) {
            scan->offset = before;
            return PATCH_GOOD;
        }
        if (!line_starts(&line, "@@")) {
            return PATCH_MALFORMED;
        }
        patch_verdict verdict = parse_hunk(scan, &line, file);
        if (verdict != PATCH_GOOD) {
            return verdict;
        }
    }
}

static patch_verdict parse_hunks(patch_scan *scan, patch_file *file) {
    patch_line line;
    if (!patch_next_line(scan, &line)) {
        return PATCH_MALFORMED;
    }
    if (!line_starts(&line, "@@")) {
        return PATCH_MALFORMED;
    }
    patch_verdict verdict = parse_hunk(scan, &line, file);
    if (verdict != PATCH_GOOD) {
        return verdict;
    }
    return parse_remaining_hunks(scan, file);
}

static patch_verdict scan_markers(patch_scan *scan, patch_file *file, const patch_line *minus_line) {
    patch_verdict verdict = minus_marker(minus_line, file);
    if (verdict != PATCH_GOOD) {
        return verdict;
    }
    patch_line plus_line;
    if (!patch_next_line(scan, &plus_line)) {
        return PATCH_MALFORMED;
    }
    verdict = plus_marker(&plus_line, file);
    if (verdict != PATCH_GOOD) {
        return verdict;
    }
    file->markers = true;
    return parse_hunks(scan, file);
}

static patch_verdict meta_line(patch_scan *scan, patch_file *file, const patch_line *line) {
    patch_verdict verdict;
    if (header_line(line, file, &verdict)) {
        return verdict;
    }
    if (line_starts(line, minus_start)) {
        return scan_markers(scan, file, line);
    }
    return PATCH_MALFORMED;
}

patch_verdict scan_meta(patch_scan *scan, patch_file *file) {
    for (;;) {
        size_t before = scan->offset;
        patch_line line;
        if (!patch_next_line(scan, &line)) {
            return PATCH_GOOD;
        }
        if (line_starts(&line, patch_diff_start)) {
            scan->offset = before;
            return PATCH_GOOD;
        }
        patch_verdict verdict = meta_line(scan, file, &line);
        if (verdict != PATCH_GOOD) {
            return verdict;
        }
    }
}
