#include "lib/fmt/playbook/src/playbook_internal.h"

static bool take_tokens(playbook_parser_t *parser, playbook_span_t *rest, playbook_span_t *toks, size_t count) {
    for (size_t idx = 0; idx < count; idx++) {
        if (!playbook_span_take(rest, &toks[idx])) {
            return playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, rest->col);
        }
    }
    return true;
}

static bool resolve_step_ctrl(playbook_parser_t *parser, uint8_t kind, playbook_span_t arg, uint8_t *out) {
    if (!playbook_find_control(parser->book, arg, out)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_REF, arg.col);
    }
    if (kind != PLAYBOOK_STEP_CLICK) {
        return true;
    }
    if (parser->book->step_count == 0) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SEQUENCE, arg.col);
    }
    const playbook_step_t *prev = &parser->book->steps[parser->book->step_count - 1u];
    if (prev->kind != PLAYBOOK_STEP_MOVE || prev->arg_index != *out) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SEQUENCE, arg.col);
    }
    return true;
}

static bool resolve_step_arg(playbook_parser_t *parser, uint8_t kind, playbook_span_t arg, uint8_t *out) {
    if (kind == PLAYBOOK_STEP_MOVE || kind == PLAYBOOK_STEP_CLICK) {
        return resolve_step_ctrl(parser, kind, arg, out);
    }
    if (kind == PLAYBOOK_STEP_TYPE) {
        return playbook_lookup_field(arg, out) ? true : playbook_fail(parser, PLAYBOOK_REFUSED_FIELD, arg.col);
    }
    if (kind == PLAYBOOK_STEP_UPLOAD) {
        return playbook_lookup_media(arg, out) ? true : playbook_fail(parser, PLAYBOOK_REFUSED_MEDIA, arg.col);
    }
    if (kind == PLAYBOOK_STEP_KEY) {
        return playbook_lookup_key(arg, out) ? true : playbook_fail(parser, PLAYBOOK_REFUSED_KEY, arg.col);
    }
    return playbook_find_screen(parser->book, arg, out) ? true : playbook_fail(parser, PLAYBOOK_REFUSED_REF, arg.col);
}

static bool fill_step_head(playbook_parser_t *parser, const playbook_span_t toks[5], playbook_step_t *step) {
    uint32_t seq = 0;
    if (!playbook_parse_uint(parser, toks[0], UINT32_MAX, &seq)) {
        return false;
    }
    if (seq != (uint32_t)parser->book->step_count + 1u) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_SEQUENCE, toks[0].col);
    }
    if (!playbook_lookup_step_kind(toks[1], &step->kind) || !playbook_store_u8(seq, &step->seq)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_STEP_KIND, toks[1].col);
    }
    return resolve_step_arg(parser, step->kind, toks[2], &step->arg_index);
}

static bool fill_step_tail(playbook_parser_t *parser, const playbook_span_t toks[5], playbook_step_t *step) {
    uint32_t wait_ms = 0;
    if (!playbook_find_screen(parser->book, toks[3], &step->screen_index)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_REF, toks[3].col);
    }
    if (!playbook_parse_uint(parser, toks[4], UINT32_MAX, &wait_ms)) {
        return false;
    }
    if (wait_ms > PLAYBOOK_STEP_WAIT_MAX) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_BOUND, toks[4].col);
    }
    step->wait_ms = wait_ms;
    return playbook_add_wait(parser, wait_ms, toks[4].col);
}

bool playbook_on_step(playbook_parser_t *parser, playbook_span_t rest) {
    playbook_span_t toks[5] = {{NULL, 0, 0}};
    if (!take_tokens(parser, &rest, toks, 5) || rest.len != 0) {
        return rest.len != 0 ? playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, rest.col) : false;
    }
    if (parser->book->step_count >= PLAYBOOK_STEPS_MAX) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_BOUND, toks[0].col);
    }
    playbook_step_t *step = &parser->book->steps[parser->book->step_count];
    if (!fill_step_head(parser, toks, step) || !fill_step_tail(parser, toks, step)) {
        return false;
    }
    parser->book->step_count++;
    return true;
}

static bool advance_csv_item(playbook_span_t *rest, uint32_t pos, bool *more) {
    if (pos == rest->len) {
        rest->ptr = NULL;
        rest->len = 0;
        return pos > 0;
    }
    rest->ptr += pos + 1u;
    rest->len -= pos + 1u;
    rest->col += pos + 1u;
    *more = true;
    return pos > 0 && rest->len > 0;
}

static bool take_csv_item(playbook_span_t *rest, playbook_span_t *item, bool *more) {
    uint32_t pos = 0;
    *more = false;
    if (rest->len == 0 || rest->ptr == NULL) {
        return false;
    }
    while (pos < rest->len && rest->ptr[pos] != ',') {
        pos++;
    }
    item->ptr = rest->ptr;
    item->len = pos;
    item->col = rest->col;
    return advance_csv_item(rest, pos, more);
}

static bool add_csv_slot(playbook_parser_t *parser, playbook_span_t item, playbook_preview_t *preview,
                         uint32_t *seen_mask) {
    uint8_t slot = 0;
    if (preview->field_count >= PLAYBOOK_PREVIEW_FIELDS_MAX) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_BOUND, item.col);
    }
    if (!playbook_lookup_preview_item(item, &slot)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_FIELD, item.col);
    }
    if ((*seen_mask & (1u << slot)) != 0u) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_DUPLICATE, item.col);
    }
    *seen_mask |= (1u << slot);
    preview->fields[preview->field_count] = slot;
    preview->field_count++;
    return true;
}

static bool parse_field_csv(playbook_parser_t *parser, playbook_span_t span, playbook_preview_t *preview) {
    playbook_span_t rest = span;
    uint32_t seen_mask = 0;
    bool more = true;
    while (more) {
        playbook_span_t item = {NULL, 0, 0};
        if (!take_csv_item(&rest, &item, &more)) {
            return playbook_fail(parser, PLAYBOOK_REFUSED_FIELD, item.ptr != NULL ? item.col : rest.col);
        }
        if (!add_csv_slot(parser, item, preview, &seen_mask)) {
            return false;
        }
    }
    return true;
}

bool playbook_on_preview(playbook_parser_t *parser, playbook_span_t rest) {
    playbook_span_t toks[3] = {{NULL, 0, 0}};
    if (!take_tokens(parser, &rest, toks, 3) || rest.len != 0) {
        return rest.len != 0 ? playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, rest.col) : false;
    }
    if (!playbook_parse_rect(parser, toks[0], &parser->book->preview.region)) {
        return false;
    }
    if (!playbook_lookup_qid(toks[1], &parser->book->preview.qid)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_QID, toks[1].col);
    }
    if (!parse_field_csv(parser, toks[2], &parser->book->preview)) {
        return false;
    }
    parser->phase = PHASE_GATE;
    return true;
}

static bool check_gate_target(playbook_parser_t *parser, const playbook_span_t toks[3], uint32_t seq,
                              uint8_t *ctrl_idx) {
    if (seq != parser->book->step_count || parser->book->step_count == 0) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_GATE, toks[0].col);
    }
    if (!playbook_find_control(parser->book, toks[1], ctrl_idx)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_REF, toks[1].col);
    }
    const playbook_step_t *last = &parser->book->steps[parser->book->step_count - 1u];
    if (last->kind != PLAYBOOK_STEP_CLICK || last->arg_index != *ctrl_idx) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_GATE, toks[1].col);
    }
    return true;
}

static bool commit_gate(playbook_parser_t *parser, const playbook_span_t toks[3], uint32_t seq, uint8_t ctrl_idx) {
    if (!playbook_lookup_qid(toks[2], &parser->book->gate.qid)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_QID, toks[2].col);
    }
    if (!playbook_store_u8(seq, &parser->book->gate.step_seq)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_GATE, toks[0].col);
    }
    parser->book->gate.control_index = ctrl_idx;
    parser->phase = PHASE_READBACK;
    return true;
}

bool playbook_on_gate(playbook_parser_t *parser, playbook_span_t rest) {
    playbook_span_t toks[3] = {{NULL, 0, 0}};
    uint32_t seq = 0;
    uint8_t ctrl_idx = 0;
    if (!take_tokens(parser, &rest, toks, 3) || rest.len != 0) {
        return rest.len != 0 ? playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, rest.col) : false;
    }
    if (!playbook_parse_uint(parser, toks[0], UINT32_MAX, &seq) ||
        !check_gate_target(parser, toks, seq, &ctrl_idx)) {
        return false;
    }
    return commit_gate(parser, toks, seq, ctrl_idx);
}

static bool fill_readback(playbook_parser_t *parser, const playbook_span_t toks[3], playbook_readback_t *item) {
    uint32_t wait_ms = 0;
    if (!playbook_find_screen(parser->book, toks[0], &item->screen_index)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_REF, toks[0].col);
    }
    if (!playbook_lookup_qid(toks[1], &item->qid)) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_QID, toks[1].col);
    }
    if (!playbook_parse_uint(parser, toks[2], UINT32_MAX, &wait_ms)) {
        return false;
    }
    if (wait_ms < PLAYBOOK_READBACK_WAIT_MIN || wait_ms > PLAYBOOK_READBACK_WAIT_MAX) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_BOUND, toks[2].col);
    }
    item->wait_ms = wait_ms;
    return playbook_add_wait(parser, wait_ms, toks[2].col);
}

bool playbook_on_readback(playbook_parser_t *parser, playbook_span_t rest) {
    playbook_span_t toks[3] = {{NULL, 0, 0}};
    if (!take_tokens(parser, &rest, toks, 3) || rest.len != 0) {
        return rest.len != 0 ? playbook_fail(parser, PLAYBOOK_REFUSED_SYNTAX, rest.col) : false;
    }
    if (parser->book->readback_count >= PLAYBOOK_READBACKS_MAX) {
        return playbook_fail(parser, PLAYBOOK_REFUSED_BOUND, toks[0].col);
    }
    if (!fill_readback(parser, toks, &parser->book->readbacks[parser->book->readback_count])) {
        return false;
    }
    parser->book->readback_count++;
    return true;
}
