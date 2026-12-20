#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/fmt/a2uiwire/src/a2uiwire_priv.h"

#include <string.h>

typedef enum action_field_t {
    ACT_UNKNOWN = 0,
    ACT_NAME,
    ACT_SURFACE_ID,
    ACT_COMPONENT_ID,
    ACT_TIMESTAMP,
    ACT_CONTEXT,
    ACT_USER_MESSAGE,
    ACT_METADATA
} action_field_t;

typedef enum error_field_t {
    ERR_UNKNOWN = 0,
    ERR_CODE,
    ERR_SURFACE_ID,
    ERR_PATH,
    ERR_MESSAGE
} error_field_t;

typedef enum top_field_t {
    TOP_UNKNOWN = 0,
    TOP_VERSION,
    TOP_ACTION,
    TOP_ERROR,
    TOP_RENDERER_FN_RESP,
    TOP_CALL_AGENT_FN,
    TOP_MESSAGE,
    TOP_METADATA
} top_field_t;

typedef struct top_state_t {
    bool has_version;
    bool has_message;
    bool has_metadata;
    bool has_data_model;
    a2ui_in_kind_t kind;
    char version[A2UI_VERSION_CAP];
    size_t version_len;
} top_state_t;

typedef struct span_slot_t {
    uint32_t bit;
    bool require_obj;
    bool *has_flag;
    a2ui_span_t *span_out;
} span_slot_t;

static const struct {
    const char *name;
    action_field_t field;
} action_field_table[] = {
    {"name", ACT_NAME},
    {"surfaceId", ACT_SURFACE_ID},
    {"sourceComponentId", ACT_COMPONENT_ID},
    {"timestamp", ACT_TIMESTAMP},
    {"context", ACT_CONTEXT},
    {"userMessage", ACT_USER_MESSAGE},
    {"metadata", ACT_METADATA},
};

static action_field_t match_action_field(const jpull_tok_t *tok) {
    if (tok->overlong) {
        return ACT_UNKNOWN;
    }
    for (size_t index = 0; index < sizeof action_field_table / sizeof action_field_table[0]; index++) {
        if (a2ui_str_eq_cstr(tok->text, action_field_table[index].name)) {
            return action_field_table[index].field;
        }
    }
    return ACT_UNKNOWN;
}

static error_field_t match_error_field(const jpull_tok_t *tok) {
    if (tok->overlong) {
        return ERR_UNKNOWN;
    }
    static const struct {
        const char *name;
        error_field_t field;
    } table[] = {
        {"code", ERR_CODE},
        {"surfaceId", ERR_SURFACE_ID},
        {"path", ERR_PATH},
        {"message", ERR_MESSAGE},
    };
    for (size_t index = 0; index < sizeof table / sizeof table[0]; index++) {
        if (a2ui_str_eq_cstr(tok->text, table[index].name)) {
            return table[index].field;
        }
    }
    return ERR_UNKNOWN;
}

static const struct {
    const char *name;
    top_field_t field;
} top_field_table[] = {
    {"version", TOP_VERSION},
    {"action", TOP_ACTION},
    {"error", TOP_ERROR},
    {"rendererFunctionResponse", TOP_RENDERER_FN_RESP},
    {"callAgentFunction", TOP_CALL_AGENT_FN},
    {"message", TOP_MESSAGE},
    {"metadata", TOP_METADATA},
};

static top_field_t match_top_field(const jpull_tok_t *tok) {
    if (tok->overlong) {
        return TOP_UNKNOWN;
    }
    for (size_t index = 0; index < sizeof top_field_table / sizeof top_field_table[0]; index++) {
        if (a2ui_str_eq_cstr(tok->text, top_field_table[index].name)) {
            return top_field_table[index].field;
        }
    }
    return TOP_UNKNOWN;
}

static bool read_dup_checked_slot(
    in_ctx_t *ctx,
    const str_slot_t *slot,
    unsigned int *seen_mask,
    unsigned int bit) {
    jpull_tok_t tok;
    jpull_next(ctx->pull, &tok);
    if ((*seen_mask & bit) != 0u) {
        return a2ui_fail_event(ctx->out, A2UI_REASON_BAD_JSON, tok.offset);
    }
    *seen_mask |= bit;
    return slot->allow_trunc ? a2ui_copy_trunc_slot(ctx, slot, &tok) : a2ui_copy_slot(ctx, slot, &tok);
}

static bool read_span_field(in_ctx_t *ctx, unsigned int *seen_mask, const span_slot_t *slot) {
    jpull_tok_t tok;
    jpull_kind_t kind = jpull_next(ctx->pull, &tok);
    if ((*seen_mask & slot->bit) != 0u) {
        return a2ui_fail_event(ctx->out, A2UI_REASON_BAD_JSON, tok.offset);
    }
    if (slot->require_obj && kind != JP_BEGIN_OBJ) {
        return a2ui_fail_event(ctx->out, kind == JP_ERROR ? a2ui_map_pull_error(tok.err) : A2UI_REASON_BAD_FIELD,
                               tok.offset);
    }
    *seen_mask |= slot->bit;
    *slot->has_flag = true;
    return a2ui_skip_value(ctx, &tok, slot->span_out);
}

static bool dispatch_action_span(in_ctx_t *ctx, action_field_t field, unsigned int *seen_mask) {
    a2ui_action_t *act = &ctx->out->action;
    if (field == ACT_CONTEXT) {
        span_slot_t slot = {1u << ACT_CONTEXT, true, &act->has_context, &act->context};
        return read_span_field(ctx, seen_mask, &slot);
    }
    if (field == ACT_USER_MESSAGE) {
        span_slot_t slot = {1u << ACT_USER_MESSAGE, false, &act->has_user_message, &act->user_message};
        return read_span_field(ctx, seen_mask, &slot);
    }
    if (field == ACT_METADATA) {
        span_slot_t slot = {1u << ACT_METADATA, false, &act->has_metadata, &act->metadata};
        return read_span_field(ctx, seen_mask, &slot);
    }
    jpull_tok_t tok;
    jpull_next(ctx->pull, &tok);
    return a2ui_skip_value(ctx, &tok, NULL);
}

static bool dispatch_action_field(in_ctx_t *ctx, action_field_t field, unsigned int *seen_mask) {
    a2ui_action_t *act = &ctx->out->action;
    str_slot_t slot = {NULL, 0, NULL, NULL, false};
    if (field == ACT_NAME) {
        slot = (str_slot_t){act->name, A2UI_NAME_CAP, &act->name_len, NULL, false};
    } else if (field == ACT_SURFACE_ID) {
        slot = (str_slot_t){act->surface_id, A2UI_SURFACE_CAP, &act->surface_id_len, NULL, false};
    } else if (field == ACT_COMPONENT_ID) {
        slot = (str_slot_t){act->source_component_id, A2UI_COMPONENT_CAP, &act->source_component_id_len, NULL, false};
    } else if (field == ACT_TIMESTAMP) {
        slot = (str_slot_t){act->timestamp, A2UI_TIMESTAMP_CAP, &act->timestamp_len, NULL, false};
    } else {
        return dispatch_action_span(ctx, field, seen_mask);
    }
    return read_dup_checked_slot(ctx, &slot, seen_mask, 1u << field);
}

static bool require_obj_start(in_ctx_t *ctx) {
    jpull_tok_t tok;
    jpull_kind_t kind = jpull_next(ctx->pull, &tok);
    if (kind != JP_BEGIN_OBJ) {
        return a2ui_fail_event(ctx->out, kind == JP_ERROR ? a2ui_map_pull_error(tok.err) : A2UI_REASON_BAD_FIELD,
                               tok.offset);
    }
    return true;
}

static bool parse_action_obj(in_ctx_t *ctx) {
    if (!require_obj_start(ctx)) {
        return false;
    }
    unsigned int seen_mask = 0;
    unsigned int required = (1u << ACT_NAME) | (1u << ACT_SURFACE_ID) | (1u << ACT_COMPONENT_ID) | (1u << ACT_TIMESTAMP);
    jpull_tok_t tok;
    jpull_kind_t kind;
    for (kind = jpull_next(ctx->pull, &tok); kind == JP_KEY; kind = jpull_next(ctx->pull, &tok)) {
        if (!dispatch_action_field(ctx, match_action_field(&tok), &seen_mask)) {
            return false;
        }
    }
    if (kind != JP_END_OBJ) {
        return a2ui_fail_from_tok(ctx->out, &tok);
    }
    return (seen_mask & required) == required ? true : a2ui_fail_event(ctx->out, A2UI_REASON_MISSING_FIELD, tok.offset);
}

static bool error_field_slot(a2ui_error_t *err_info, error_field_t field, str_slot_t *slot) {
    if (field == ERR_CODE) {
        *slot = (str_slot_t){err_info->code, A2UI_CODE_CAP, &err_info->code_len, NULL, false};
    } else if (field == ERR_SURFACE_ID) {
        err_info->has_surface_id = true;
        *slot = (str_slot_t){err_info->surface_id, A2UI_SURFACE_CAP, &err_info->surface_id_len, NULL, false};
    } else if (field == ERR_PATH) {
        err_info->has_path = true;
        *slot = (str_slot_t){err_info->path, A2UI_PATH_CAP, &err_info->path_len, &err_info->path_truncated, true};
    } else if (field == ERR_MESSAGE) {
        *slot = (str_slot_t){err_info->message, A2UI_MESSAGE_CAP, &err_info->message_len,
                             &err_info->message_truncated, true};
    } else {
        return false;
    }
    return true;
}

static bool dispatch_error_field(in_ctx_t *ctx, error_field_t field, unsigned int *seen_mask) {
    str_slot_t slot;
    if (!error_field_slot(&ctx->out->error, field, &slot)) {
        jpull_tok_t tok;
        jpull_next(ctx->pull, &tok);
        return a2ui_skip_value(ctx, &tok, NULL);
    }
    return read_dup_checked_slot(ctx, &slot, seen_mask, 1u << field);
}

static bool parse_error_obj(in_ctx_t *ctx) {
    if (!require_obj_start(ctx)) {
        return false;
    }
    unsigned int seen_mask = 0;
    unsigned int required = (1u << ERR_CODE) | (1u << ERR_MESSAGE);
    jpull_tok_t tok;
    jpull_kind_t kind;
    for (kind = jpull_next(ctx->pull, &tok); kind == JP_KEY; kind = jpull_next(ctx->pull, &tok)) {
        if (!dispatch_error_field(ctx, match_error_field(&tok), &seen_mask)) {
            return false;
        }
    }
    if (kind != JP_END_OBJ) {
        return a2ui_fail_from_tok(ctx->out, &tok);
    }
    return (seen_mask & required) == required ? true : a2ui_fail_event(ctx->out, A2UI_REASON_MISSING_FIELD, tok.offset);
}

static bool parse_top_version(in_ctx_t *ctx, top_state_t *state, uint64_t key_offset) {
    if (state->has_version) {
        return a2ui_fail_event(ctx->out, A2UI_REASON_BAD_JSON, key_offset);
    }
    jpull_tok_t val_tok;
    jpull_next(ctx->pull, &val_tok);
    str_slot_t slot = {state->version, A2UI_VERSION_CAP, &state->version_len, NULL, false};
    if (!a2ui_copy_slot(ctx, &slot, &val_tok)) {
        return false;
    }
    if (!a2ui_str_eq_cstr((core_str_t){state->version, state->version_len}, "1.0")) {
        return a2ui_fail_event(ctx->out, A2UI_REASON_BAD_VERSION, val_tok.offset);
    }
    state->has_version = true;
    return true;
}

static bool parse_wrapper_metadata(in_ctx_t *ctx, bool *has_data_model) {
    if (!require_obj_start(ctx)) {
        return false;
    }
    jpull_tok_t tok;
    jpull_kind_t kind;
    for (kind = jpull_next(ctx->pull, &tok); kind == JP_KEY; kind = jpull_next(ctx->pull, &tok)) {
        if (!tok.overlong && a2ui_str_eq_cstr(tok.text, "a2uiRendererDataModel")) {
            *has_data_model = true;
        }
        jpull_tok_t val_tok;
        jpull_next(ctx->pull, &val_tok);
        if (!a2ui_skip_value(ctx, &val_tok, NULL)) {
            return false;
        }
    }
    return kind == JP_END_OBJ ? true : a2ui_fail_from_tok(ctx->out, &tok);
}

static bool parse_wrapper_member(in_ctx_t *ctx, top_field_t field, uint64_t key_offset, top_state_t *state) {
    if (state->kind != A2UI_IN_REFUSED && state->kind != A2UI_IN_DATA_MODEL_WRAPPER) {
        return a2ui_fail_event(ctx->out, A2UI_REASON_BAD_JSON, key_offset);
    }
    state->kind = A2UI_IN_DATA_MODEL_WRAPPER;
    if (field == TOP_MESSAGE) {
        if (state->has_message) {
            return a2ui_fail_event(ctx->out, A2UI_REASON_BAD_JSON, key_offset);
        }
        state->has_message = true;
        jpull_tok_t val_tok;
        jpull_next(ctx->pull, &val_tok);
        return a2ui_skip_value(ctx, &val_tok, NULL);
    }
    if (state->has_metadata) {
        return a2ui_fail_event(ctx->out, A2UI_REASON_BAD_JSON, key_offset);
    }
    state->has_metadata = true;
    return parse_wrapper_metadata(ctx, &state->has_data_model);
}

static bool parse_top_kind_body(in_ctx_t *ctx, top_field_t field, uint64_t key_offset, top_state_t *state) {
    if (state->kind != A2UI_IN_REFUSED) {
        return a2ui_fail_event(ctx->out, A2UI_REASON_BAD_JSON, key_offset);
    }
    if (field == TOP_ACTION) {
        state->kind = A2UI_IN_ACTION;
        return parse_action_obj(ctx);
    }
    if (field == TOP_ERROR) {
        state->kind = A2UI_IN_ERROR;
        return parse_error_obj(ctx);
    }
    state->kind = field == TOP_RENDERER_FN_RESP ? A2UI_IN_RENDERER_FUNCTION_RESPONSE : A2UI_IN_CALL_AGENT_FUNCTION;
    jpull_tok_t val_tok;
    jpull_next(ctx->pull, &val_tok);
    return a2ui_skip_value(ctx, &val_tok, NULL);
}

static bool parse_top_member(in_ctx_t *ctx, const jpull_tok_t *key_tok, top_state_t *state) {
    top_field_t field = match_top_field(key_tok);
    if (field == TOP_UNKNOWN) {
        return a2ui_fail_event(ctx->out, A2UI_REASON_UNKNOWN_KIND, key_tok->offset);
    }
    if (field == TOP_VERSION) {
        return parse_top_version(ctx, state, key_tok->offset);
    }
    if (field == TOP_MESSAGE || field == TOP_METADATA) {
        return parse_wrapper_member(ctx, field, key_tok->offset, state);
    }
    return parse_top_kind_body(ctx, field, key_tok->offset, state);
}

static bool top_state_complete(const top_state_t *state) {
    if (state->kind == A2UI_IN_DATA_MODEL_WRAPPER) {
        return !state->has_version && state->has_message && state->has_metadata && state->has_data_model;
    }
    return state->has_version && state->kind != A2UI_IN_REFUSED;
}

static bool finalize_top(top_state_t *state, core_str_t line, uint64_t end_offset, a2ui_in_event_t *out) {
    if (!top_state_complete(state)) {
        return a2ui_fail_event(out, A2UI_REASON_MISSING_FIELD, end_offset);
    }
    if (state->kind == A2UI_IN_ACTION) {
        memcpy(out->action.version, state->version, state->version_len + 1u);
        out->action.version_len = state->version_len;
    } else if (state->kind == A2UI_IN_ERROR) {
        memcpy(out->error.version, state->version, state->version_len + 1u);
        out->error.version_len = state->version_len;
    }
    out->kind = state->kind;
    out->reason = A2UI_REASON_NONE;
    out->error_offset = 0;
    out->raw_line = (a2ui_span_t){0, line.len};
    return true;
}

static bool decode_root(in_ctx_t *ctx) {
    jpull_tok_t tok;
    jpull_kind_t kind = jpull_next(ctx->pull, &tok);
    if (kind != JP_BEGIN_OBJ) {
        return kind == JP_ERROR ? a2ui_fail_from_tok(ctx->out, &tok)
                                : a2ui_fail_event(ctx->out, A2UI_REASON_NOT_OBJECT, tok.offset);
    }
    top_state_t state;
    memset(&state, 0, sizeof state);
    for (kind = jpull_next(ctx->pull, &tok); kind == JP_KEY; kind = jpull_next(ctx->pull, &tok)) {
        if (!parse_top_member(ctx, &tok, &state)) {
            return false;
        }
    }
    if (kind != JP_END_OBJ) {
        return a2ui_fail_from_tok(ctx->out, &tok);
    }
    kind = jpull_next(ctx->pull, &tok);
    return kind == JP_END ? finalize_top(&state, ctx->line, tok.offset, ctx->out) : a2ui_fail_from_tok(ctx->out, &tok);
}

static bool check_line_bytes(core_str_t line, a2ui_in_event_t *out) {
    const char *inner_nl = (const char *)memchr(line.ptr, '\n', line.len);
    if (inner_nl != NULL) {
        return a2ui_fail_event(out, A2UI_REASON_BAD_JSON, (uint64_t)(inner_nl - line.ptr));
    }
    uint64_t bad_offset = 0;
    if (!a2ui_check_utf8(line, &bad_offset)) {
        return a2ui_fail_event(out, A2UI_REASON_BAD_UTF8, bad_offset);
    }
    return true;
}

static bool prepare_line(core_str_t *line, a2ui_in_event_t *out) {
    if (line->ptr == NULL && line->len > 0) {
        return a2ui_fail_event(out, A2UI_REASON_BAD_ARG, 0);
    }
    if (line->len > 0 && line->ptr[line->len - 1u] == '\n') {
        line->len -= 1u;
    }
    if (line->len > A2UI_MAX_INBOUND_LINE) {
        return a2ui_fail_event(out, A2UI_REASON_TOO_LONG, A2UI_MAX_INBOUND_LINE);
    }
    if (line->len == 0) {
        return a2ui_fail_event(out, A2UI_REASON_EMPTY, 0);
    }
    return check_line_bytes(*line, out);
}

bool a2ui_decode_line(a2ui_scratch_t *scratch, core_str_t line, a2ui_in_event_t *out) {
    if (out == NULL) {
        return false;
    }
    memset(out, 0, sizeof *out);
    if (scratch == NULL || !prepare_line(&line, out)) {
        return scratch == NULL ? a2ui_fail_event(out, A2UI_REASON_BAD_ARG, 0) : false;
    }
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = A2UI_MAX_DEPTH;
    limits.skip_overlong = true;
    if (!jpull_init(&scratch->pull, scratch->room, sizeof scratch->room, &limits) ||
        !jpull_feed(&scratch->pull, line, true)) {
        return a2ui_fail_event(out, A2UI_REASON_BAD_ARG, 0);
    }
    in_ctx_t ctx = {&scratch->pull, out, line};
    return decode_root(&ctx);
}
