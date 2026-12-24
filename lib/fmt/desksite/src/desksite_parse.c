#include <string.h>

#include "lib/fmt/desksite/src/desksite_internal.h"

typedef struct desksite_parser_t {
    desksite_t *site;
    size_t last;
    uint32_t line;
} desksite_parser_t;

static const char *const desksite_record_words[DESKSITE_RECORD_COUNT] = {
    "desksite",
    "host",
    "refuse",
    "path",
    "never",
    "forbidden",
    "untargeted",
    "form",
};

static bool desksite_in_order(const desksite_parser_t *parser, size_t record) {
    bool header = record == (size_t)DESKSITE_RECORD_HEADER;
    if (header || parser->line == 1u) {
        return header && parser->line == 1u;
    }
    return record >= parser->last;
}

static desksite_rc desksite_on_line(desksite_parser_t *parser, core_str_t line) {
    core_str_t word = {NULL, 0};
    size_t record = 0;
    if (line.len == 0 || line.len > (size_t)DESKSITE_LINE_MAX) {
        return line.len == 0 ? DESKSITE_BAD_SYNTAX : DESKSITE_BAD_SIZE;
    }
    if (!desksite_take_word(&line, &word) || line.len == 0) {
        return DESKSITE_BAD_SYNTAX;
    }
    if (!desksite_find_word(desksite_record_words, DESKSITE_RECORD_COUNT, word, &record)) {
        return DESKSITE_BAD_SYNTAX;
    }
    if (!desksite_in_order(parser, record)) {
        return DESKSITE_BAD_ORDER;
    }
    parser->last = record;
    return desksite_read_record(parser->site, record, line);
}

static desksite_rc desksite_read_lines(desksite_parser_t *parser, core_str_t text) {
    size_t start = 0;
    while (start < text.len) {
        size_t end = start;
        while (end < text.len && text.ptr[end] != '\n') {
            end++;
        }
        if (end == text.len) {
            return DESKSITE_BAD_SYNTAX;
        }
        desksite_rc reason = desksite_on_line(parser, (core_str_t){text.ptr + start, end - start});
        if (reason != DESKSITE_OK) {
            return reason;
        }
        start = end + 1u;
        parser->line++;
    }
    parser->line = 0;
    return desksite_check_whole(parser->site);
}

static desksite_rc desksite_judge_input(core_str_t text) {
    if (text.ptr == NULL) {
        return DESKSITE_BAD_ARG;
    }
    return text.len == 0 || text.len > (size_t)DESKSITE_FILE_MAX ? DESKSITE_BAD_SIZE : DESKSITE_OK;
}

desksite_rc desksite_parse(core_str_t text, desksite_t *out, desksite_error_t *err) {
    if (out == NULL || err == NULL) {
        return DESKSITE_BAD_ARG;
    }
    memset(out, 0, sizeof *out);
    *err = (desksite_error_t){desksite_judge_input(text), 0};
    if (err->reason != DESKSITE_OK) {
        return err->reason;
    }
    desksite_parser_t parser = {out, DESKSITE_RECORD_HEADER, 1u};
    err->reason = desksite_read_lines(&parser, text);
    if (err->reason != DESKSITE_OK) {
        err->line = parser.line;
        memset(out, 0, sizeof *out);
    }
    return err->reason;
}
