#include <string.h>

#include "lib/fmt/deskplan/src/deskplan_internal.h"

enum { GATE_CONTROL, GATE_SCREEN, GATE_WAIT, GATE_TOKENS };

static bool deskplan_need_ctrl(deskplan_parser_t *parser, deskplan_span_t tok, uint32_t kind_mask, uint8_t *out) {
    if (!deskplan_find_control(parser->plan, tok, out)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_REF, tok.col);
    }
    uint8_t kind = parser->plan->controls[*out].kind;
    if ((kind_mask & (1u << kind)) == 0u) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_CONTROL_KIND, tok.col);
    }
    deskplan_mark_ctrl_used(parser, *out);
    return true;
}

static bool deskplan_step_open(deskplan_parser_t *parser, deskplan_span_t rest, deskplan_step_t *step) {
    deskplan_span_t toks[2] = {{NULL, 0, 0}};
    if (!deskplan_take_exact(parser, &rest, toks, sizeof toks / sizeof toks[0]) || rest.len != 0) {
        return rest.len != 0 ? deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col) : false;
    }
    if (!deskplan_find_screen(parser->plan, toks[0], &step->target)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_REF, toks[0].col);
    }
    deskplan_mark_screen_used(parser, step->target);
    return deskplan_parse_wait(parser, toks[1], &step->wait_ms);
}

static bool deskplan_step_ctrl_only(deskplan_parser_t *parser, deskplan_span_t rest, deskplan_step_t *step) {
    deskplan_span_t tok = {NULL, 0, 0};
    if (!deskplan_take_token(&rest, &tok) || rest.len != 0) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col);
    }
    if (step->kind == DESKPLAN_STEP_CLICK) {
        uint32_t mask = (1u << DESKPLAN_CTRL_BUTTON) | (1u << DESKPLAN_CTRL_LINK) | (1u << DESKPLAN_CTRL_RADIO);
        return deskplan_need_ctrl(parser, tok, mask, &step->target);
    }
    if (step->kind == DESKPLAN_STEP_CHECK) {
        uint32_t mask = (1u << DESKPLAN_CTRL_CHECKBOX) | (1u << DESKPLAN_CTRL_RADIO);
        return deskplan_need_ctrl(parser, tok, mask, &step->target);
    }
    if (!deskplan_find_control(parser->plan, tok, &step->target)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_REF, tok.col);
    }
    deskplan_mark_ctrl_used(parser, step->target);
    return true;
}

static bool deskplan_step_type(deskplan_parser_t *parser, deskplan_span_t rest, deskplan_step_t *step) {
    deskplan_span_t toks[2] = {{NULL, 0, 0}};
    if (!deskplan_take_exact(parser, &rest, toks, sizeof toks / sizeof toks[0]) || rest.len != 0) {
        return rest.len != 0 ? deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col) : false;
    }
    if (!deskplan_need_ctrl(parser, toks[0], 1u << DESKPLAN_CTRL_ENTRY, &step->target)) {
        return false;
    }
    if (!deskplan_lookup_field(toks[1], &step->arg)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_FIELD, toks[1].col);
    }
    return true;
}

static bool deskplan_step_select(deskplan_parser_t *parser, deskplan_span_t rest, deskplan_step_t *step) {
    deskplan_span_t tok = {NULL, 0, 0};
    if (!deskplan_take_token(&rest, &tok) || rest.len == 0) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col);
    }
    if (!deskplan_need_ctrl(parser, tok, 1u << DESKPLAN_CTRL_COMBO, &step->target)) {
        return false;
    }
    return deskplan_parse_quoted(parser, rest, step->text, &step->text_len);
}

static bool deskplan_step_upload(deskplan_parser_t *parser, deskplan_span_t rest, deskplan_step_t *step) {
    deskplan_span_t toks[2] = {{NULL, 0, 0}};
    if (!deskplan_take_exact(parser, &rest, toks, sizeof toks / sizeof toks[0]) || rest.len == 0) {
        return rest.len == 0 ? deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col) : false;
    }
    if (!deskplan_need_ctrl(parser, toks[0], 1u << DESKPLAN_CTRL_BUTTON, &step->target)) {
        return false;
    }
    if (!deskplan_lookup_media(toks[1], &step->arg)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_MEDIA, toks[1].col);
    }
    return deskplan_parse_quoted(parser, rest, step->text, &step->text_len);
}

static bool deskplan_step_key_or_wait(deskplan_parser_t *parser, deskplan_span_t rest, deskplan_step_t *step) {
    deskplan_span_t tok = {NULL, 0, 0};
    if (!deskplan_take_token(&rest, &tok) || rest.len != 0) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col);
    }
    if (step->kind == DESKPLAN_STEP_KEY) {
        return deskplan_lookup_key(tok, &step->arg) ? true : deskplan_fail(parser, DESKPLAN_REFUSED_KEY, tok.col);
    }
    return deskplan_parse_wait(parser, tok, &step->wait_ms);
}

static bool deskplan_dispatch_step(deskplan_parser_t *parser, deskplan_span_t rest, deskplan_step_t *step) {
    if (step->kind == DESKPLAN_STEP_OPEN) {
        return deskplan_step_open(parser, rest, step);
    }
    if (step->kind == DESKPLAN_STEP_CLICK || step->kind == DESKPLAN_STEP_CHECK || step->kind == DESKPLAN_STEP_SCROLL) {
        return deskplan_step_ctrl_only(parser, rest, step);
    }
    if (step->kind == DESKPLAN_STEP_TYPE) {
        return deskplan_step_type(parser, rest, step);
    }
    if (step->kind == DESKPLAN_STEP_SELECT) {
        return deskplan_step_select(parser, rest, step);
    }
    if (step->kind == DESKPLAN_STEP_UPLOAD) {
        return deskplan_step_upload(parser, rest, step);
    }
    return deskplan_step_key_or_wait(parser, rest, step);
}

static bool deskplan_check_step_kind(deskplan_parser_t *parser, deskplan_span_t kind_tok, uint8_t *kind_out) {
    if (!deskplan_lookup_step_kind(kind_tok, kind_out)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_STEP_KIND, kind_tok.col);
    }
    if (deskplan_is_check_job(parser->plan->job) && *kind_out != DESKPLAN_STEP_OPEN && *kind_out != DESKPLAN_STEP_SCROLL) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_JOB_STEP, kind_tok.col);
    }
    return true;
}

bool deskplan_on_step(deskplan_parser_t *parser, deskplan_span_t rest) {
    deskplan_span_t kind_tok = {NULL, 0, 0};
    uint8_t kind = 0;
    if (parser->plan->step_count >= DESKPLAN_STEPS_MAX) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_BOUND, rest.col);
    }
    if (!deskplan_take_token(&rest, &kind_tok) || rest.len == 0) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col);
    }
    if (!deskplan_check_step_kind(parser, kind_tok, &kind)) {
        return false;
    }
    deskplan_step_t *step = &parser->plan->steps[parser->plan->step_count];
    step->kind = kind;
    if (!deskplan_dispatch_step(parser, rest, step)) {
        return false;
    }
    parser->plan->step_count++;
    return true;
}

static bool deskplan_add_compare(deskplan_parser_t *parser, const deskplan_span_t toks[2]) {
    uint8_t ctrl_idx = 0;
    uint8_t field = 0;
    if (!deskplan_need_ctrl(parser, toks[0], 1u << DESKPLAN_CTRL_ENTRY, &ctrl_idx)) {
        return false;
    }
    if (!deskplan_lookup_field(toks[1], &field)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_FIELD, toks[1].col);
    }
    if (deskplan_has_compare(parser->plan, ctrl_idx, field)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_DUPLICATE, toks[1].col);
    }
    parser->plan->compares[parser->plan->compare_count] = (deskplan_compare_t){ctrl_idx, field};
    parser->plan->compare_count++;
    return true;
}

bool deskplan_on_compare(deskplan_parser_t *parser, deskplan_span_t rest) {
    deskplan_span_t toks[2] = {{NULL, 0, 0}};
    if (deskplan_is_check_job(parser->plan->job)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_JOB_STEP, rest.col);
    }
    if (parser->plan->compare_count >= DESKPLAN_COMPARES_MAX) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_BOUND, rest.col);
    }
    if (!deskplan_take_exact(parser, &rest, toks, sizeof toks / sizeof toks[0]) || rest.len != 0) {
        return rest.len != 0 ? deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col) : false;
    }
    return deskplan_add_compare(parser, toks);
}

static bool deskplan_money_limit(deskplan_parser_t *parser, deskplan_span_t rest) {
    deskplan_span_t tok = {NULL, 0, 0};
    if (parser->phase != DESKPLAN_PHASE_MONEY_LIMIT) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_MONEY, rest.col);
    }
    if (!deskplan_take_token(&rest, &tok) || rest.len != 0 || !deskplan_span_eq(tok, "approved")) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_MONEY, tok.ptr != NULL ? tok.col : rest.col);
    }
    parser->plan->money.limit_approved = 1u;
    parser->phase = DESKPLAN_PHASE_GATE;
    return true;
}

static bool deskplan_money_name_tail(deskplan_parser_t *parser, deskplan_span_t kind_tok, deskplan_span_t rest) {
    uint8_t kind = 0;
    if (!deskplan_lookup_ctrl_kind(kind_tok, &kind) || kind != DESKPLAN_CTRL_TEXT) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_CONTROL_KIND, kind_tok.col);
    }
    if (!deskplan_parse_quoted(parser, rest, parser->plan->money.text, &parser->plan->money.text_len)) {
        return false;
    }
    parser->plan->money.present = 1u;
    parser->plan->money.kind = kind;
    parser->phase = DESKPLAN_PHASE_MONEY_LIMIT;
    return true;
}

static bool deskplan_money_name(deskplan_parser_t *parser, deskplan_span_t first, deskplan_span_t rest) {
    deskplan_span_t kind_tok = {NULL, 0, 0};
    uint8_t existing = 0;
    if (parser->plan->money.present != 0) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_DUPLICATE, first.col);
    }
    if (!deskplan_take_token(&rest, &kind_tok) || rest.len == 0) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col);
    }
    if (!deskplan_parse_name(parser, first, parser->plan->money.name, &parser->plan->money.name_len)) {
        return false;
    }
    if (deskplan_find_control(parser->plan, first, &existing)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_DUPLICATE, first.col);
    }
    return deskplan_money_name_tail(parser, kind_tok, rest);
}

bool deskplan_on_money(deskplan_parser_t *parser, deskplan_span_t rest) {
    deskplan_span_t first = {NULL, 0, 0};
    if (!deskplan_is_money_job(parser->plan->job)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_MONEY, rest.col);
    }
    if (!deskplan_take_token(&rest, &first)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col);
    }
    if (deskplan_span_eq(first, "limit")) {
        return deskplan_money_limit(parser, rest);
    }
    if (rest.len == 0) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col);
    }
    if (parser->phase == DESKPLAN_PHASE_MONEY_LIMIT) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_MONEY, first.col);
    }
    return deskplan_money_name(parser, first, rest);
}

static bool deskplan_fill_gate(deskplan_parser_t *parser, const deskplan_span_t toks[GATE_TOKENS]) {
    uint32_t mask = (1u << DESKPLAN_CTRL_BUTTON) | (1u << DESKPLAN_CTRL_LINK);
    if (!deskplan_need_ctrl(parser, toks[GATE_CONTROL], mask, &parser->plan->gate.control_index)) {
        return false;
    }
    if (!deskplan_find_screen(parser->plan, toks[GATE_SCREEN], &parser->plan->gate.screen_index)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_REF, toks[GATE_SCREEN].col);
    }
    deskplan_mark_screen_used(parser, parser->plan->gate.screen_index);
    if (!deskplan_parse_wait(parser, toks[GATE_WAIT], &parser->plan->gate.wait_ms)) {
        return false;
    }
    parser->plan->gate.present = 1u;
    parser->phase = DESKPLAN_PHASE_READBACK;
    return true;
}

bool deskplan_on_gate(deskplan_parser_t *parser, deskplan_span_t rest) {
    deskplan_span_t toks[GATE_TOKENS] = {{NULL, 0, 0}};
    if (!deskplan_job_needs_gate(parser->plan->job) || parser->plan->gate.present != 0) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_GATE, rest.col);
    }
    if (!deskplan_take_exact(parser, &rest, toks, GATE_TOKENS) || rest.len != 0) {
        return rest.len != 0 ? deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col) : false;
    }
    return deskplan_fill_gate(parser, toks);
}

static bool deskplan_readback_exists(const deskplan_t *plan, uint8_t screen_idx, uint8_t ctrl_idx) {
    for (uint8_t idx = 0; idx < plan->readback_count; idx++) {
        if (plan->readbacks[idx].screen_index == screen_idx && plan->readbacks[idx].control_index == ctrl_idx) {
            return true;
        }
    }
    return false;
}

static bool deskplan_add_readback(deskplan_parser_t *parser, const deskplan_span_t toks[2]) {
    uint8_t screen_idx = 0;
    uint8_t ctrl_idx = 0;
    if (!deskplan_find_screen(parser->plan, toks[0], &screen_idx)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_REF, toks[0].col);
    }
    if (!deskplan_find_control(parser->plan, toks[1], &ctrl_idx)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_REF, toks[1].col);
    }
    if (deskplan_readback_exists(parser->plan, screen_idx, ctrl_idx)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_DUPLICATE, toks[1].col);
    }
    deskplan_mark_screen_used(parser, screen_idx);
    deskplan_mark_ctrl_used(parser, ctrl_idx);
    parser->plan->readbacks[parser->plan->readback_count] = (deskplan_readback_t){screen_idx, ctrl_idx};
    parser->plan->readback_count++;
    return true;
}

bool deskplan_on_readback(deskplan_parser_t *parser, deskplan_span_t rest) {
    deskplan_span_t toks[2] = {{NULL, 0, 0}};
    if (parser->plan->readback_count >= DESKPLAN_READBACKS_MAX) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_BOUND, rest.col);
    }
    if (!deskplan_take_exact(parser, &rest, toks, sizeof toks / sizeof toks[0]) || rest.len != 0) {
        return rest.len != 0 ? deskplan_fail(parser, DESKPLAN_REFUSED_SYNTAX, rest.col) : false;
    }
    return deskplan_add_readback(parser, toks);
}
