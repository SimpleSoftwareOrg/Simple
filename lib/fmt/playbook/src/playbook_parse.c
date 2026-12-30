#include <string.h>

#include "lib/fmt/playbook/src/playbook_internal.h"

enum { FIRST_PRINTED = ' ', LAST_PRINTED = '~' };

static bool check_line_bytes(playbook_parser_t *parser, const char *ptr, uint32_t len) {
    if (len == 0) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, 1);
    }
    if (len > PLAYBOOK_LINE_MAX) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_BOUND, PLAYBOOK_LINE_MAX + 1u);
    }
    for (uint32_t idx = 0; idx < len; idx++) {
        unsigned char byte = (unsigned char)ptr[idx];
        if (byte < FIRST_PRINTED || byte > LAST_PRINTED) {
            return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, idx + 1u);
        }
    }
    if (ptr[0] == ' ' || ptr[len - 1u] == ' ') {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, ptr[0] == ' ' ? 1u : len);
    }
    return true;
}

static bool require_prev_screen_checks(playbook_parser_t *parser, uint32_t col) {
    if (parser->has_current_screen && parser->book->screens[parser->current_screen].check_count == 0) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, col);
    }
    return true;
}

static bool dispatch_precond(playbook_parser_t *parser, playbook_span_t kw_span, playbook_span_t rest) {
    if (parser->phase != PHASE_HOST && parser->phase != PHASE_PRECOND) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, kw_span.col);
    }
    if (parser->book->host_count == 0) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, kw_span.col);
    }
    parser->phase = PHASE_PRECOND;
    return playbook_on_precond(parser, rest);
}

static bool dispatch_landmark_ctrl(playbook_parser_t *parser, playbook_span_t kw_span, playbook_span_t rest) {
    if (playbook_span_eq(kw_span, "landmark") && parser->phase == PHASE_PRECOND && parser->book->precond_count > 0) {
        return playbook_on_landmark(parser, rest);
    }
    if (playbook_span_eq(kw_span, "control") && parser->phase == PHASE_CONTROL) {
        return playbook_on_control(parser, rest);
    }
    return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, kw_span.col);
}

static bool dispatch_early(playbook_parser_t *parser, playbook_span_t kw_span, playbook_span_t rest) {
    if (playbook_span_eq(kw_span, "playbook")) {
        return parser->phase == PHASE_HEADER ? playbook_on_header(parser, rest)
                                             : playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, kw_span.col);
    }
    if (playbook_span_eq(kw_span, "host")) {
        return parser->phase == PHASE_HOST ? playbook_on_host(parser, rest)
                                           : playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, kw_span.col);
    }
    if (playbook_span_eq(kw_span, "precond")) {
        return dispatch_precond(parser, kw_span, rest);
    }
    return dispatch_landmark_ctrl(parser, kw_span, rest);
}

static bool dispatch_screen(playbook_parser_t *parser, playbook_span_t kw_span, playbook_span_t rest) {
    if (playbook_span_eq(kw_span, "screen")) {
        if (parser->phase == PHASE_CONTROL && parser->book->control_count > 0) {
            parser->phase = PHASE_SCREEN;
        } else if (parser->phase != PHASE_SCREEN) {
            return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, kw_span.col);
        }
        return require_prev_screen_checks(parser, kw_span.col) && playbook_on_screen(parser, rest);
    }
    if (playbook_span_eq(kw_span, "check") && parser->phase == PHASE_SCREEN) {
        return playbook_on_check(parser, rest);
    }
    return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, kw_span.col);
}

static bool dispatch_step(playbook_parser_t *parser, playbook_span_t kw_span, playbook_span_t rest) {
    if (parser->phase == PHASE_SCREEN && parser->book->screen_count > 0) {
        if (!require_prev_screen_checks(parser, kw_span.col)) {
            return false;
        }
        parser->phase = PHASE_STEP;
    } else if (parser->phase != PHASE_STEP) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, kw_span.col);
    }
    return playbook_on_step(parser, rest);
}

static bool dispatch_late(playbook_parser_t *parser, playbook_span_t kw_span, playbook_span_t rest) {
    if (playbook_span_eq(kw_span, "step")) {
        return dispatch_step(parser, kw_span, rest);
    }
    if (playbook_span_eq(kw_span, "preview") && parser->phase == PHASE_STEP && parser->book->step_count > 0) {
        return playbook_on_preview(parser, rest);
    }
    if (playbook_span_eq(kw_span, "gate") && parser->phase == PHASE_GATE) {
        return playbook_on_gate(parser, rest);
    }
    if (playbook_span_eq(kw_span, "readback") && parser->phase == PHASE_READBACK) {
        return playbook_on_readback(parser, rest);
    }
    return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, kw_span.col);
}

static bool dispatch_line(playbook_parser_t *parser, const char *ptr, uint32_t len) {
    playbook_span_t rest = {ptr, len, 1};
    playbook_span_t kw_span = {NULL, 0, 0};
    if (!check_line_bytes(parser, ptr, len)) {
        return false;
    }
    if (!playbook_span_take(&rest, &kw_span) || rest.len == 0) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, rest.col);
    }
    if (playbook_span_eq(kw_span, "screen") || playbook_span_eq(kw_span, "check")) {
        return dispatch_screen(parser, kw_span, rest);
    }
    if (playbook_span_eq(kw_span, "step") || playbook_span_eq(kw_span, "preview") ||
        playbook_span_eq(kw_span, "gate") || playbook_span_eq(kw_span, "readback")) {
        return dispatch_late(parser, kw_span, rest);
    }
    return dispatch_early(parser, kw_span, rest);
}

static bool finalize_book(playbook_parser_t *parser) {
    playbook_span_t landmark_span = {parser->landmark_name, parser->landmark_len, 1};
    if (parser->phase != PHASE_READBACK || parser->book->readback_count == 0) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, 1);
    }
    if (!playbook_find_screen(parser->book, landmark_span, &parser->book->landmark_screen)) {
        parser->line_num = parser->landmark_line;
        return playbook_fail(parser, PLAYBOOK_REFUSED_REF, parser->landmark_col);
    }
    parser->phase = PHASE_DONE;
    return true;
}

static bool parse_lines(playbook_parser_t *parser, const char *bytes, uint32_t total_len) {
    uint32_t pos = 0;
    while (pos < total_len) {
        const char *found = memchr(bytes + pos, '\n', total_len - pos);
        if (found == NULL) {
            return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, total_len - pos + 1u);
        }
        uint32_t len = 0;
        ptrdiff_t diff = found - (bytes + pos);
        while (len < diff) {
            len++;
        }
        if (!dispatch_line(parser, bytes + pos, len)) {
            return false;
        }
        pos += len + 1u;
        parser->line_num++;
    }
    return finalize_book(parser);
}

static playbook_rc reject_args(playbook_error_t *err) {
    if (err != NULL) {
        err->reason = PLAYBOOK_REFUSED_ARG;
    }
    return PLAYBOOK_REFUSED_ARG;
}

static playbook_rc run_parser(const char *bytes, uint32_t total_len, playbook_t *out, playbook_error_t *err) {
    playbook_parser_t parser;
    memset(&parser, 0, sizeof parser);
    parser.book = out;
    parser.err = err;
    parser.phase = PHASE_HEADER;
    parser.line_num = 1;
    if (parse_lines(&parser, bytes, total_len)) {
        return PLAYBOOK_OK;
    }
    memset(out, 0, sizeof *out);
    return err->reason;
}

playbook_rc playbook_parse(core_str_t text, playbook_t *out, playbook_error_t *err) {
    uint32_t total_len = 0;
    if (err != NULL) {
        memset(err, 0, sizeof *err);
    }
    if (out != NULL) {
        memset(out, 0, sizeof *out);
    }
    if (out == NULL || err == NULL || (text.ptr == NULL && text.len > 0)) {
        return reject_args(err);
    }
    if (text.len == 0 || text.len > PLAYBOOK_FILE_MAX) {
        err->reason = PLAYBOOK_REFUSED_BOUND;
        return PLAYBOOK_REFUSED_BOUND;
    }
    while (total_len < text.len) {
        total_len++;
    }
    return run_parser(text.ptr, total_len, out, err);
}
