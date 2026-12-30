#include "lib/view/pagediff/src/pagediff_internal.h"

enum { HIGH_BYTE = 128, OPEN_BYTES = sizeof "${" - 1, ESCAPED_OPEN_BYTES = sizeof "\\${" - 1 };

typedef struct text_scan {
    pagediff_fill *fill;
    core_str_t pattern;
    size_t pos;
    uint32_t open;
} text_scan;

static bool text_is_alpha_num(unsigned char byte) {
    return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9');
}

static bool text_is_word(unsigned char byte) {
    if (byte >= HIGH_BYTE || text_is_alpha_num(byte)) return true;
    return byte == '_' || byte == '/' || byte == '.' || byte == '-' || byte == '@' || byte == '~';
}

static bool text_is_path(core_str_t word) {
    unsigned char first;
    if (word.len == 0) return false;
    first = (unsigned char)word.ptr[0];
    if ((first >= '0' && first <= '9') || first == '-' || first == '@') return false;
    return !pagediff_is(word, "true") && !pagediff_is(word, "false") && !pagediff_is(word, "null");
}

static size_t text_word_len(core_str_t pattern, size_t start) {
    size_t end = start;
    while (end < pattern.len && text_is_word((unsigned char)pattern.ptr[end])) end++;
    return end - start;
}

static unsigned char text_after_spaces(core_str_t pattern, size_t start) {
    size_t pos = start;
    while (pos < pattern.len && pattern.ptr[pos] == ' ') pos++;
    return pos < pattern.len ? (unsigned char)pattern.ptr[pos] : 0u;
}

static core_str_t text_value(pagediff_fill *fill, core_str_t word) {
    pagediff_side *side = fill->side;
    uint32_t found = pagediff_find(side, fill->base, word);
    core_str_t shown;
    if (side->state != PAGEDIFF_READ) return (core_str_t){NULL, 0};
    if (found != 0 && (side->values[found].kind == JP_BEGIN_OBJ || side->values[found].kind == JP_BEGIN_ARR)) {
        pagediff_mark(side, PAGEDIFF_NOT_A_PAGE);
        return (core_str_t){NULL, 0};
    }
    shown = pagediff_shown(side, found);
    side->work += shown.len;
    if (side->work > PAGEDIFF_WORK_MOST) {
        pagediff_mark(side, PAGEDIFF_TOO_MANY);
        return (core_str_t){NULL, 0};
    }
    return shown;
}

static bool text_starts(const text_scan *scan, const char *mark) {
    return core_str_starts_with((core_str_t){scan->pattern.ptr + scan->pos, scan->pattern.len - scan->pos}, pagediff_text_of(mark));
}

static void text_quoted(text_scan *scan, char quote) {
    core_buf_t *out = &scan->fill->text;
    char opening = scan->pattern.ptr[scan->pos];
    scan->pos++;
    core_buf_put_char(out, opening);
    while (scan->pos < scan->pattern.len) {
        char byte = scan->pattern.ptr[scan->pos];
        scan->pos++;
        core_buf_put_char(out, byte);
        if (byte == '\\' && scan->pos < scan->pattern.len) {
            char escaped = scan->pattern.ptr[scan->pos];
            scan->pos++;
            core_buf_put_char(out, escaped);
        } else if (byte == quote) {
            break;
        }
    }
}

static void text_outside_open(text_scan *scan) {
    size_t len = text_word_len(scan->pattern, scan->pos + OPEN_BYTES);
    core_str_t word = {scan->pattern.ptr + scan->pos + OPEN_BYTES, len};
    if (text_is_path(word) && scan->pos + OPEN_BYTES + len < scan->pattern.len && scan->pattern.ptr[scan->pos + OPEN_BYTES + len] == '}') {
        core_buf_put_str(&scan->fill->text, text_value(scan->fill, word));
        scan->pos += OPEN_BYTES + len + 1;
        return;
    }
    core_buf_put_str(&scan->fill->text, pagediff_text_of("${"));
    scan->open = 1;
    scan->pos += OPEN_BYTES;
}

static void text_outside(text_scan *scan) {
    char byte;
    if (text_starts(scan, "\\${")) {
        core_buf_put_str(&scan->fill->text, pagediff_text_of("${"));
        scan->pos += ESCAPED_OPEN_BYTES;
        return;
    }
    if (text_starts(scan, "${")) {
        text_outside_open(scan);
        return;
    }
    byte = scan->pattern.ptr[scan->pos];
    scan->pos++;
    core_buf_put_char(&scan->fill->text, byte);
}

static void text_inside_word(text_scan *scan) {
    size_t len = text_word_len(scan->pattern, scan->pos);
    core_str_t word = {scan->pattern.ptr + scan->pos, len};
    unsigned char next;
    core_str_t value;
    scan->pos += len;
    next = text_after_spaces(scan->pattern, scan->pos);
    if (next == '(' || next == ':' || !text_is_path(word)) {
        core_buf_put_str(&scan->fill->text, word);
        return;
    }
    value = text_value(scan->fill, word);
    core_buf_put_u64(&scan->fill->text, value.len);
    core_buf_put_char(&scan->fill->text, ':');
    core_buf_put_str(&scan->fill->text, value);
}

static bool text_inside_brace(text_scan *scan, char byte) {
    if (text_starts(scan, "${")) {
        core_buf_put_str(&scan->fill->text, pagediff_text_of("${"));
        scan->open++;
        scan->pos += OPEN_BYTES;
        return true;
    }
    if (byte == '}') {
        core_buf_put_char(&scan->fill->text, byte);
        scan->open--;
        scan->pos++;
        return true;
    }
    return false;
}

static void text_inside(text_scan *scan) {
    char byte = scan->pattern.ptr[scan->pos];
    if (byte == '\'' || byte == '"') {
        text_quoted(scan, byte);
        return;
    }
    if (text_inside_brace(scan, byte)) return;
    if (text_is_word((unsigned char)byte)) {
        text_inside_word(scan);
        return;
    }
    core_buf_put_char(&scan->fill->text, byte);
    scan->pos++;
}

void pagediff_put_text(pagediff_fill *fill, core_str_t pattern) {
    text_scan scan = {.fill = fill, .pattern = pattern};
    CORE_BUF_START(&fill->text, fill->text_bytes);
    fill->side->work += pattern.len;
    while (scan.pos < pattern.len && fill->side->state == PAGEDIFF_READ) {
        if (scan.open == 0) {
            text_outside(&scan);
        } else {
            text_inside(&scan);
        }
    }
    if (fill->side->state != PAGEDIFF_READ) return;
    if (core_buf_overflow(&fill->text)) {
        pagediff_mark(fill->side, PAGEDIFF_TOO_MANY);
        return;
    }
    json_w_string(&fill->writer, core_buf_str(&fill->text));
}
