#include <string.h>

#include "lib/fmt/deskplan/src/deskplan_internal.h"

static bool deskplan_check_line(deskplan_parser_t *parser, const char *ptr, uint32_t len) {
    if (len == 0) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, 1u);
    }
    if (len > DESKPLAN_LINE_MAX) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_BOUND, DESKPLAN_LINE_MAX + 1u);
    }
    for (uint32_t idx = 0; idx < len; idx++) {
        if ((unsigned char)ptr[idx] == '\r') {
            return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, idx + 1u);
        }
    }
    if (ptr[0] == ' ' || ptr[len - 1u] == ' ') {
        return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, ptr[0] == ' ' ? 1u : len);
    }
    return true;
}

static bool deskplan_dispatch_start_signed(deskplan_parser_t *parser, deskplan_span_t kw_span, deskplan_span_t rest) {
    if (deskplan_span_eq(kw_span, "start")) {
        bool after_hosts = parser->phase == DESKPLAN_PHASE_HOST || parser->phase == DESKPLAN_PHASE_FRAME_HOST;
        if (!after_hosts || parser->plan->host_count == 0) {
            return deskplan_fail(parser, DESKPLAN_REFUSED_ORDER, kw_span.col);
        }
        return deskplan_on_start(parser, rest);
    }
    if (deskplan_span_eq(kw_span, "signed_in")) {
        return parser->phase == DESKPLAN_PHASE_SIGNED_IN ? deskplan_on_signed_in(parser, rest)
                                                         : deskplan_fail(parser, DESKPLAN_REFUSED_ORDER, kw_span.col);
    }
    return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, kw_span.col);
}

static bool deskplan_dispatch_frame_host(deskplan_parser_t *parser, deskplan_span_t kw_span, deskplan_span_t rest) {
    if (parser->phase == DESKPLAN_PHASE_HOST && parser->plan->host_count > 0) {
        parser->phase = DESKPLAN_PHASE_FRAME_HOST;
    } else if (parser->phase != DESKPLAN_PHASE_FRAME_HOST) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_ORDER, kw_span.col);
    }
    return deskplan_on_frame_host(parser, rest);
}

static bool deskplan_dispatch_early(deskplan_parser_t *parser, deskplan_span_t kw_span, deskplan_span_t rest) {
    if (deskplan_span_eq(kw_span, "deskplan")) {
        return parser->phase == DESKPLAN_PHASE_HEADER ? deskplan_on_header(parser, rest)
                                                      : deskplan_fail(parser, DESKPLAN_REFUSED_ORDER, kw_span.col);
    }
    if (deskplan_span_eq(kw_span, "host")) {
        return parser->phase == DESKPLAN_PHASE_HOST ? deskplan_on_host(parser, rest)
                                                    : deskplan_fail(parser, DESKPLAN_REFUSED_ORDER, kw_span.col);
    }
    if (deskplan_span_eq(kw_span, "frame_host")) {
        return deskplan_dispatch_frame_host(parser, kw_span, rest);
    }
    return deskplan_dispatch_start_signed(parser, kw_span, rest);
}

static bool deskplan_dispatch_screen_step(deskplan_parser_t *parser, deskplan_span_t kw_span, deskplan_span_t rest) {
    if (deskplan_span_eq(kw_span, "screen")) {
        bool after_ctrl = parser->phase == DESKPLAN_PHASE_CONTROL && parser->plan->control_count > 0;
        if (after_ctrl || parser->phase == DESKPLAN_PHASE_FORBIDDEN) {
            parser->phase = DESKPLAN_PHASE_SCREEN;
        } else if (parser->phase != DESKPLAN_PHASE_SCREEN) {
            return deskplan_fail(parser, DESKPLAN_REFUSED_ORDER, kw_span.col);
        }
        return deskplan_on_screen(parser, rest);
    }
    if (parser->phase == DESKPLAN_PHASE_SCREEN && parser->plan->screen_count > 0) {
        parser->phase = DESKPLAN_PHASE_STEP;
    } else if (parser->phase != DESKPLAN_PHASE_STEP) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_ORDER, kw_span.col);
    }
    return deskplan_on_step(parser, rest);
}

static bool deskplan_dispatch_mid(deskplan_parser_t *parser, deskplan_span_t kw_span, deskplan_span_t rest) {
    if (deskplan_span_eq(kw_span, "control")) {
        return parser->phase == DESKPLAN_PHASE_CONTROL ? deskplan_on_control(parser, rest)
                                                       : deskplan_fail(parser, DESKPLAN_REFUSED_ORDER, kw_span.col);
    }
    if (deskplan_span_eq(kw_span, "forbidden")) {
        if (parser->phase == DESKPLAN_PHASE_CONTROL && parser->plan->control_count > 0) {
            parser->phase = DESKPLAN_PHASE_FORBIDDEN;
        } else if (parser->phase != DESKPLAN_PHASE_FORBIDDEN) {
            return deskplan_fail(parser, DESKPLAN_REFUSED_ORDER, kw_span.col);
        }
        return deskplan_on_forbidden(parser, rest);
    }
    return deskplan_dispatch_screen_step(parser, kw_span, rest);
}

static bool deskplan_dispatch_compare(deskplan_parser_t *parser, deskplan_span_t kw_span, deskplan_span_t rest) {
    if (parser->phase == DESKPLAN_PHASE_STEP && parser->plan->step_count > 0) {
        parser->phase = DESKPLAN_PHASE_COMPARE;
    } else if (parser->phase != DESKPLAN_PHASE_COMPARE) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_ORDER, kw_span.col);
    }
    return deskplan_on_compare(parser, rest);
}

static bool deskplan_dispatch_money(deskplan_parser_t *parser, deskplan_span_t kw_span, deskplan_span_t rest) {
    bool in_steps = parser->phase == DESKPLAN_PHASE_STEP && parser->plan->step_count > 0;
    if (in_steps || parser->phase == DESKPLAN_PHASE_COMPARE) {
        parser->phase = DESKPLAN_PHASE_MONEY_NAME;
    } else if (parser->phase == DESKPLAN_PHASE_GATE && parser->plan->money.present != 0) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_DUPLICATE, kw_span.col);
    } else if (parser->phase != DESKPLAN_PHASE_MONEY_LIMIT && parser->phase != DESKPLAN_PHASE_MONEY_NAME) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_ORDER, kw_span.col);
    }
    return deskplan_on_money(parser, rest);
}

static bool deskplan_dispatch_gate(deskplan_parser_t *parser, deskplan_span_t kw_span, deskplan_span_t rest) {
    if (parser->phase == DESKPLAN_PHASE_MONEY_LIMIT) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_MONEY, kw_span.col);
    }
    bool after_step = parser->phase == DESKPLAN_PHASE_STEP && parser->plan->step_count > 0;
    if (after_step || parser->phase == DESKPLAN_PHASE_COMPARE || parser->phase == DESKPLAN_PHASE_GATE) {
        return deskplan_on_gate(parser, rest);
    }
    if (parser->plan->gate.present != 0) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_GATE, kw_span.col);
    }
    return deskplan_fail(parser, DESKPLAN_REFUSED_ORDER, kw_span.col);
}

static bool deskplan_dispatch_readback(deskplan_parser_t *parser, deskplan_span_t kw_span, deskplan_span_t rest) {
    if (parser->phase == DESKPLAN_PHASE_MONEY_LIMIT) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_MONEY, kw_span.col);
    }
    bool after_step = parser->phase == DESKPLAN_PHASE_STEP && parser->plan->step_count > 0;
    if (after_step || parser->phase == DESKPLAN_PHASE_COMPARE || parser->phase == DESKPLAN_PHASE_GATE) {
        parser->phase = DESKPLAN_PHASE_READBACK;
    } else if (parser->phase != DESKPLAN_PHASE_READBACK) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_ORDER, kw_span.col);
    }
    return deskplan_on_readback(parser, rest);
}

static bool deskplan_dispatch_late(deskplan_parser_t *parser, deskplan_span_t kw_span, deskplan_span_t rest) {
    if (deskplan_span_eq(kw_span, "compare")) {
        return deskplan_dispatch_compare(parser, kw_span, rest);
    }
    if (deskplan_span_eq(kw_span, "money")) {
        return deskplan_dispatch_money(parser, kw_span, rest);
    }
    if (deskplan_span_eq(kw_span, "gate")) {
        return deskplan_dispatch_gate(parser, kw_span, rest);
    }
    if (deskplan_span_eq(kw_span, "readback")) {
        return deskplan_dispatch_readback(parser, kw_span, rest);
    }
    return deskplan_dispatch_early(parser, kw_span, rest);
}

static bool deskplan_dispatch_line(deskplan_parser_t *parser, const char *ptr, uint32_t len) {
    deskplan_span_t rest = {ptr, len, 1u};
    deskplan_span_t kw_span = {NULL, 0, 0};
    if (!deskplan_check_line(parser, ptr, len)) {
        return false;
    }
    if (!deskplan_take_token(&rest, &kw_span) || rest.len == 0) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col);
    }
    if (deskplan_span_eq(kw_span, "control") || deskplan_span_eq(kw_span, "forbidden") ||
        deskplan_span_eq(kw_span, "screen") || deskplan_span_eq(kw_span, "step")) {
        return deskplan_dispatch_mid(parser, kw_span, rest);
    }
    return deskplan_dispatch_late(parser, kw_span, rest);
}

static bool deskplan_parse_lines(deskplan_parser_t *parser, const char *bytes, uint32_t total_len) {
    uint32_t pos = 0;
    while (pos < total_len) {
        uint32_t len = 0;
        while (pos + len < total_len && bytes[pos + len] != '\n') {
            len++;
        }
        if (pos + len == total_len) {
            return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, len + 1u);
        }
        if (!deskplan_dispatch_line(parser, bytes + pos, len)) {
            return false;
        }
        pos += len + 1u;
        parser->line_num++;
    }
    return deskplan_check_plan(parser);
}

static deskplan_rc deskplan_reject_args(deskplan_error_t *err) {
    if (err != NULL) {
        err->reason = DESKPLAN_REFUSED_ARG;
    }
    return DESKPLAN_REFUSED_ARG;
}

static deskplan_rc deskplan_run_parser(const char *bytes, uint32_t total_len, deskplan_t *out, deskplan_error_t *err) {
    deskplan_parser_t parser;
    memset(&parser, 0, sizeof parser);
    parser.plan = out;
    parser.err = err;
    parser.phase = DESKPLAN_PHASE_HEADER;
    parser.line_num = 1u;
    if (deskplan_parse_lines(&parser, bytes, total_len)) {
        return DESKPLAN_OK;
    }
    memset(out, 0, sizeof *out);
    return err->reason;
}

deskplan_rc deskplan_parse(core_str_t text, deskplan_t *out, deskplan_error_t *err) {
    uint32_t total_len = 0;
    if (err != NULL) {
        memset(err, 0, sizeof *err);
    }
    if (out != NULL) {
        memset(out, 0, sizeof *out);
    }
    if (out == NULL || err == NULL || (text.ptr == NULL && text.len > 0)) {
        return deskplan_reject_args(err);
    }
    if (text.len == 0 || text.len > DESKPLAN_FILE_MAX) {
        err->reason = DESKPLAN_REFUSED_BOUND;
        return DESKPLAN_REFUSED_BOUND;
    }
    while (total_len < text.len) {
        total_len++;
    }
    return deskplan_run_parser(text.ptr, total_len, out, err);
}
