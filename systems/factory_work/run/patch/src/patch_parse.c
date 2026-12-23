#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/patch/patch.h"
#include "systems/factory_work/run/patch/src/patch_internal.h"

enum { PATCH_HASH_MAX = 40 };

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

bool line_starts(const patch_line *line, const char *prefix, size_t prefix_len) {
    return line->len >= prefix_len && memcmp(line->ptr, prefix, prefix_len) == 0;
}

static bool span_is(const unsigned char *text, size_t len, const char *word, size_t word_len) {
    return len == word_len && (len == 0 || memcmp(text, word, len) == 0);
}

static bool line_is(const patch_line *line, const char *text, size_t len) {
    return span_is(line->ptr, line->len, text, len);
}

static bool binary_line(const patch_line *line) {
    if (line_is(line, "GIT binary patch", 16)) {
        return true;
    }
    return line_starts(line, "Binary files ", 13);
}

static bool diff_shape(const unsigned char *rest, size_t rest_len, size_t *half) {
    if (rest_len < 5 || (rest_len - 5u) % 2u != 0u) {
        return false;
    }
    size_t size = (rest_len - 5u) / 2u;
    if (rest[0] != 'a' || rest[1] != '/' || rest[size + 2u] != ' ') {
        return false;
    }
    if (rest[size + 3u] != 'b' || rest[size + 4u] != '/') {
        return false;
    }
    if (size > 0 && memcmp(rest + 2, rest + size + 5u, size) != 0) {
        return false;
    }
    *half = size;
    return true;
}

patch_verdict diff_path(const patch_line *line, const unsigned char **path, size_t *path_len) {
    if (!line_starts(line, "diff --git ", 11)) {
        return PATCH_MALFORMED;
    }
    const unsigned char *rest = line->ptr + 11;
    size_t rest_len = line->len - 11;
    if (rest_len > 0 && rest[0] == '"') {
        return PATCH_ODD_PATH;
    }
    if (!diff_shape(rest, rest_len, path_len)) {
        return PATCH_MALFORMED;
    }
    *path = rest + 2;
    return PATCH_GOOD;
}

static patch_verdict mode_verdict(const unsigned char *mode, size_t len) {
    if (len == 6 && memcmp(mode, "120000", 6) == 0) {
        return PATCH_LINK;
    }
    if (len == 6 && memcmp(mode, "160000", 6) == 0) {
        return PATCH_SUBMODULE;
    }
    if (len == 6 && (memcmp(mode, "100644", 6) == 0 || memcmp(mode, "100755", 6) == 0)) {
        return PATCH_GOOD;
    }
    return PATCH_BAD_MODE;
}

static bool take_mode_line(const patch_line *line, const char *prefix, size_t prefix_len, patch_verdict *verdict) {
    if (!line_starts(line, prefix, prefix_len)) {
        return false;
    }
    *verdict = mode_verdict(line->ptr + prefix_len, line->len - prefix_len);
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
    if (left == 0 || left + 2u > len || text[left + 1u] != '.') {
        return false;
    }
    return hex_ok(text, left) && hex_ok(text + left + 2u, len - left - 2u);
}

static bool parse_index_line(const patch_line *line, patch_file *file, patch_verdict *verdict) {
    if (!line_starts(line, "index ", 6)) {
        return false;
    }
    const unsigned char *rest = line->ptr + 6;
    size_t rest_len = line->len - 6;
    const unsigned char *space = memchr(rest, ' ', rest_len);
    size_t hash_len = space == NULL ? rest_len : (size_t)(space - rest);
    if (!hash_pair_ok(rest, hash_len)) {
        *verdict = PATCH_MALFORMED;
        return true;
    }
    if (space == NULL) {
        *verdict = PATCH_GOOD;
        return true;
    }
    file->index_mode = true;
    *verdict = mode_verdict(space + 1, rest_len - hash_len - 1u);
    return true;
}

static bool mode_runs(const patch_line *line) {
    return line->len >= 6 && memcmp(line->ptr + line->len - 6, "100755", 6) == 0;
}

static bool new_mode_line(const patch_line *line, patch_file *file, patch_verdict *verdict) {
    if (take_mode_line(line, "new file mode ", 14, verdict)) {
        file->new_file = true;
    } else if (take_mode_line(line, "new mode ", 9, verdict)) {
        file->new_mode = true;
    } else {
        return false;
    }
    file->runnable = mode_runs(line);
    return true;
}

static bool mode_header_line(const patch_line *line, patch_file *file, patch_verdict *verdict) {
    if (take_mode_line(line, "deleted file mode ", 18, verdict)) {
        file->deleted = true;
        return true;
    }
    if (take_mode_line(line, "old mode ", 9, verdict)) {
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

static bool marker_path_matches(const unsigned char *text, size_t len, const patch_file *file, unsigned char letter) {
    if (len != file->path_len + 2u || text[0] != letter || text[1] != '/') {
        return false;
    }
    return file->path_len == 0 || memcmp(text + 2, file->path, file->path_len) == 0;
}

static patch_verdict minus_marker(const patch_line *line, const patch_file *file) {
    if (!line_starts(line, "--- ", 4)) {
        return PATCH_MALFORMED;
    }
    const unsigned char *text = line->ptr + 4;
    size_t len = line->len - 4;
    if (span_is(text, len, "/dev/null", 9)) {
        return file->new_file ? PATCH_GOOD : PATCH_MALFORMED;
    }
    if (file->new_file || !marker_path_matches(text, len, file, 'a')) {
        return PATCH_MALFORMED;
    }
    return PATCH_GOOD;
}

static patch_verdict plus_marker(const patch_line *line, const patch_file *file) {
    if (!line_starts(line, "+++ ", 4)) {
        return PATCH_MALFORMED;
    }
    const unsigned char *text = line->ptr + 4;
    size_t len = line->len - 4;
    if (span_is(text, len, "/dev/null", 9)) {
        return file->deleted ? PATCH_GOOD : PATCH_MALFORMED;
    }
    if (file->deleted || !marker_path_matches(text, len, file, 'b')) {
        return PATCH_MALFORMED;
    }
    return PATCH_GOOD;
}

static bool take_number(const unsigned char *ptr, size_t len, size_t *offset, size_t *out) {
    size_t start = *offset;
    size_t value = 0;
    while (*offset < len && ptr[*offset] >= '0' && ptr[*offset] <= '9') {
        size_t digit = (size_t)(ptr[*offset] - '0');
        if (value > (SIZE_MAX - digit) / 10u) {
            return false;
        }
        value = value * 10u + digit;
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
    if (!line_starts(line, "@@ -", 4)) {
        return false;
    }
    size_t offset = 4;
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
    if (!line_is(line, patch_no_newline, sizeof patch_no_newline - 1u)) {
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
        if (line_starts(&line, "diff --git ", 11)) {
            scan->offset = before;
            return PATCH_GOOD;
        }
        if (!line_starts(&line, "@@", 2)) {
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
    if (!line_starts(&line, "@@", 2)) {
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
    if (line_starts(line, "--- ", 4)) {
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
        if (line_starts(&line, "diff --git ", 11)) {
            scan->offset = before;
            return PATCH_GOOD;
        }
        patch_verdict verdict = meta_line(scan, file, &line);
        if (verdict != PATCH_GOOD) {
            return verdict;
        }
    }
}
