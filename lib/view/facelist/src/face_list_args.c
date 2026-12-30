#include "lib/fmt/jpull/jpull.h"
#include "lib/view/facelist/src/face_list_internal.h"

static bool face_list_args_emit_scalar(json_writer_t *writer, const jpull_tok_t *token) {
    if (token->kind == JP_KEY) {
        json_w_key(writer, token->text);
    } else if (token->kind == JP_STRING) {
        json_w_string(writer, token->text);
    } else if (token->kind == JP_NUMBER) {
        json_w_number_text(writer, token->text);
    } else if (token->kind == JP_TRUE || token->kind == JP_FALSE) {
        json_w_bool(writer, token->kind == JP_TRUE);
    } else if (token->kind == JP_NULL) {
        json_w_null(writer);
    } else {
        return false;
    }
    return true;
}

static bool face_list_args_step(json_writer_t *writer, const jpull_tok_t *token, uint32_t *depth) {
    if (token->kind == JP_BEGIN_OBJ) {
        json_w_begin_object(writer);
        (*depth)++;
    } else if (token->kind == JP_END_OBJ) {
        json_w_end_object(writer);
        (*depth)--;
    } else if (token->kind == JP_BEGIN_ARR) {
        json_w_begin_array(writer);
        (*depth)++;
    } else if (token->kind == JP_END_ARR) {
        json_w_end_array(writer);
        (*depth)--;
    } else {
        return face_list_args_emit_scalar(writer, token);
    }
    return true;
}

static face_list_fault face_list_args_loop(jpull_t *parser, json_writer_t *writer) {
    jpull_tok_t token = {0};
    uint32_t depth = 1;
    if (jpull_next(parser, &token) != JP_BEGIN_OBJ) return FACE_LIST_WRONG_ASK;
    json_w_begin_object(writer);
    while (depth > 0) {
        jpull_kind_t kind = jpull_next(parser, &token);
        if (kind == JP_ERROR || kind == JP_END || kind == JP_NEED_MORE) return FACE_LIST_WRONG_ASK;
        if (!face_list_args_step(writer, &token, &depth)) return FACE_LIST_WRONG_ASK;
        if (!json_w_ok(writer)) return FACE_LIST_WRONG_ASK;
    }
    return jpull_next(parser, &token) == JP_END ? FACE_LIST_MADE : FACE_LIST_WRONG_ASK;
}

face_list_fault face_list_write_args(json_writer_t *writer, core_str_t arguments) {
    jpull_t parser;
    char scratch[FACE_LIST_ARGS_SCRATCH];
    jpull_limits_t limits = {.max_depth = FACE_LIST_ARGS_DEPTH, .max_string = FACE_LIST_ARGS_SCRATCH};
    if (!jpull_init(&parser, scratch, sizeof scratch, &limits)) return FACE_LIST_WRONG_ASK;
    if (!jpull_feed(&parser, arguments, true)) return FACE_LIST_WRONG_ASK;
    return face_list_args_loop(&parser, writer);
}
