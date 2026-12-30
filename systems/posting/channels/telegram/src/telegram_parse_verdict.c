#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/httpdef/httpdef.h"
#include "systems/posting/channels/telegram/src/telegram_parse_part.h"

enum {
    TG_DRV_ANSWERED = 0,
    TG_DRV_UNREACHABLE = 1,
    TG_DRV_TLS = 2,
    TG_DRV_TIMEOUT = 3,
    TG_DRV_TOO_LARGE = 4,
    TG_DRV_BAD_ANSWER = 5,
    TG_DRV_NO_SECRET = 6,
    TG_DRV_BUSY = 7,
    TG_DRV_NO_ROOM = 8,
    TG_DRV_KEY_LOCKED = 12,
    TG_DRV_KEY_AWAY = 13
};

typedef struct tg_verdict_ctx {
    const telegram_parse_input *input;
    const telegram_json_doc *doc;
    telegram_parsed *parsed;
    channels_done_arg done;
} tg_verdict_ctx;

static uint32_t clamp_wait(uint32_t first, uint32_t second) {
    uint32_t chosen = first > second ? first : second;
    return chosen > CHANNELS_WAIT_MAX_S ? (uint32_t)CHANNELS_WAIT_MAX_S : chosen;
}

static void copy_ref(const telegram_ref *call_ref, channels_done_arg *done) {
    uint8_t count;
    if (call_ref == NULL || call_ref->bytes == 0) return;
    count = call_ref->bytes <= CHANNELS_CALL_REF_MAX ? call_ref->bytes : CHANNELS_CALL_REF_MAX;
    memcpy(done->remote_id, call_ref->value, count);
    done->remote_id_bytes = count;
}

static void finish(tg_verdict_ctx *ctx, uint8_t outcome, uint8_t exchanged) {
    const outcall_answered *event = ctx->input->event;
    ctx->parsed->result.go_seq = event->go_seq;
    ctx->parsed->result.http_status = event->status <= CHANNELS_HTTP_STATUS_MAX ? event->status : 0;
    ctx->parsed->result.outcome = outcome;
    ctx->parsed->result.exchanged = exchanged;
    memcpy(ctx->parsed->result.done_arg, &ctx->done, sizeof ctx->done);
}

static uint8_t driver_other_of(uint8_t drv, uint8_t *exchanged) {
    if (drv == TG_DRV_BAD_ANSWER) return OUTCALL_OUTCOME_BAD_ANSWER;
    if (drv == TG_DRV_NO_SECRET) {
        *exchanged = 0u;
        return OUTCALL_OUTCOME_NOT_CONFIGURED;
    }
    return drv == TG_DRV_BUSY ? OUTCALL_OUTCOME_LIMITED : OUTCALL_OUTCOME_UNKNOWN;
}

static uint8_t driver_outcome_of(uint8_t drv, uint8_t event_exchanged, uint8_t *exchanged) {
    *exchanged = 0u;
    if (drv == TG_DRV_KEY_LOCKED) return OUTCALL_OUTCOME_KEY_LOCKED;
    if (drv == TG_DRV_KEY_AWAY) return OUTCALL_OUTCOME_KEY_AWAY;
    *exchanged = 1u;
    if (drv == TG_DRV_UNREACHABLE || drv == TG_DRV_TLS) {
        *exchanged = event_exchanged != 0 ? 1u : 0u;
        return OUTCALL_OUTCOME_UNREACHABLE;
    }
    if (drv == TG_DRV_TIMEOUT) {
        *exchanged = event_exchanged != 0 ? 1u : 0u;
        return OUTCALL_OUTCOME_TIMEOUT;
    }
    return driver_other_of(drv, exchanged);
}

static void map_driver_failure(tg_verdict_ctx *ctx) {
    const outcall_answered *event = ctx->input->event;
    uint8_t exchanged = 1u;
    uint8_t outcome = driver_outcome_of(event->outcome, event->exchanged, &exchanged);
    memset(&ctx->done, 0, sizeof ctx->done);
    ctx->done.flags = exchanged != 0 ? CHANNELS_DONE_FLAG_EXCHANGED : CHANNELS_DONE_FLAG_NOT_SENT;
    ctx->parsed->result.retry_after_s = clamp_wait(event->retry_after_s, 0);
    finish(ctx, outcome, exchanged);
}

static void copy_desc(const telegram_json_doc *doc, telegram_parsed *parsed) {
    if (doc->desc_bytes == 0) return;
    memcpy(parsed->description, doc->description, doc->desc_bytes);
    parsed->desc_bytes = doc->desc_bytes;
}

static bool has_valid_msg_result(const telegram_json_doc *doc) {
    return doc->result_kind == TG_RES_OBJ && doc->has_message_id != 0 && doc->message_id > 0;
}

static void finish_msg_ok(tg_verdict_ctx *ctx) {
    if (ctx->input->operation == CHANNELS_OP_EDIT && ctx->doc->has_chat_id == 0) copy_ref(ctx->input->call_ref, &ctx->done);
    if (ctx->done.remote_id_bytes == 0) {
        telegram_parse_format_remote(ctx->doc, ctx->done.remote_id, &ctx->done.remote_id_bytes);
    }
    ctx->parsed->has_ok_true = 1;
    ctx->parsed->has_message_id = 1;
    ctx->parsed->message_id = ctx->doc->message_id;
    finish(ctx, OUTCALL_OUTCOME_OK, 1u);
}

static void judge_ok_true(tg_verdict_ctx *ctx) {
    uint16_t operation = ctx->input->operation;
    memset(&ctx->done, 0, sizeof ctx->done);
    ctx->done.flags = CHANNELS_DONE_FLAG_EXCHANGED;
    if (operation == CHANNELS_OP_DELETE && ctx->doc->result_kind == TG_RES_TRUE) {
        copy_ref(ctx->input->call_ref, &ctx->done);
        ctx->parsed->has_ok_true = 1;
        ctx->parsed->has_delete_true = 1;
        finish(ctx, OUTCALL_OUTCOME_OK, 1u);
        return;
    }
    if ((operation == CHANNELS_OP_SEND || operation == CHANNELS_OP_EDIT) && has_valid_msg_result(ctx->doc) &&
        telegram_parse_names_the_message(ctx->input, ctx->doc)) {
        finish_msg_ok(ctx);
        return;
    }
    finish(ctx, OUTCALL_OUTCOME_BAD_ANSWER, 1u);
}

static bool is_content_refusal(uint32_t code) {
    if (code == HTTP_STATUS_BAD_REQUEST || code == HTTP_STATUS_NOT_ACCEPTABLE) return true;
    return code == HTTP_STATUS_UNSUPPORTED_MEDIA_TYPE || code == HTTP_STATUS_UNPROCESSABLE_CONTENT;
}

static bool is_key_refusal(uint32_t code) {
    return code == HTTP_STATUS_UNAUTHORIZED || code == HTTP_STATUS_FORBIDDEN || code == HTTP_STATUS_NOT_FOUND;
}

static bool is_server_fault(uint32_t code) {
    return code >= HTTP_STATUS_SERVER_ERROR_FIRST && code <= HTTP_STATUS_LAST;
}

static uint8_t classify_http_error(uint32_t code) {
    if (code == HTTP_STATUS_TOO_MANY_REQUESTS) return OUTCALL_OUTCOME_LIMITED;
    if (is_key_refusal(code)) return OUTCALL_OUTCOME_UNAUTHORIZED;
    if (code == HTTP_STATUS_CONTENT_TOO_LARGE) return OUTCALL_OUTCOME_TOO_LARGE;
    if (is_content_refusal(code)) return OUTCALL_OUTCOME_REFUSED;
    return is_server_fault(code) ? OUTCALL_OUTCOME_UNKNOWN : OUTCALL_OUTCOME_BAD_ANSWER;
}

static bool lacks_the_right_to_send(const tg_verdict_ctx *ctx) {
    return ctx->input->event->status == HTTP_STATUS_BAD_REQUEST && ctx->input->operation == CHANNELS_OP_SEND &&
           ctx->doc->said == TG_SAID_NO_RIGHTS;
}

static bool only_this_post_is_refused(const tg_verdict_ctx *ctx, uint32_t code) {
    uint16_t operation = ctx->input->operation;
    return code == HTTP_STATUS_FORBIDDEN && (operation == CHANNELS_OP_EDIT || operation == CHANNELS_OP_DELETE);
}

static uint8_t classify_answer(const tg_verdict_ctx *ctx, uint32_t code) {
    if (is_server_fault(ctx->input->event->status)) return OUTCALL_OUTCOME_UNKNOWN;
    if (lacks_the_right_to_send(ctx)) return OUTCALL_OUTCOME_UNAUTHORIZED;
    return only_this_post_is_refused(ctx, code) ? OUTCALL_OUTCOME_REFUSED : classify_http_error(code);
}

static bool settled_already(tg_verdict_ctx *ctx, uint32_t code) {
    uint16_t operation = ctx->input->operation;
    if (code != HTTP_STATUS_BAD_REQUEST || is_server_fault(ctx->input->event->status)) return false;
    if (operation == CHANNELS_OP_EDIT && ctx->doc->not_modified != 0) {
        ctx->parsed->not_modified = 1;
        return true;
    }
    return operation == CHANNELS_OP_DELETE && ctx->doc->said == TG_SAID_MESSAGE_GONE;
}

static void judge_error_code(tg_verdict_ctx *ctx, uint32_t code) {
    uint8_t outcome;
    memset(&ctx->done, 0, sizeof ctx->done);
    ctx->done.flags = CHANNELS_DONE_FLAG_EXCHANGED;
    ctx->done.error_code = code;
    copy_desc(ctx->doc, ctx->parsed);
    if (settled_already(ctx, code)) {
        copy_ref(ctx->input->call_ref, &ctx->done);
        finish(ctx, OUTCALL_OUTCOME_OK, 1u);
        return;
    }
    outcome = classify_answer(ctx, code);
    if (outcome == OUTCALL_OUTCOME_LIMITED || outcome == OUTCALL_OUTCOME_UNKNOWN) {
        ctx->parsed->result.retry_after_s = clamp_wait(ctx->input->event->retry_after_s, ctx->doc->retry_after_s);
    }
    finish(ctx, outcome, 1u);
}

static void judge_non_200_fallback(tg_verdict_ctx *ctx) {
    uint16_t status = ctx->input->event->status;
    uint8_t outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    memset(&ctx->done, 0, sizeof ctx->done);
    ctx->done.flags = CHANNELS_DONE_FLAG_EXCHANGED;
    ctx->done.error_code = status;
    if (status == HTTP_STATUS_TOO_MANY_REQUESTS) outcome = OUTCALL_OUTCOME_LIMITED;
    else if (only_this_post_is_refused(ctx, status)) outcome = OUTCALL_OUTCOME_REFUSED;
    else if (status == HTTP_STATUS_UNAUTHORIZED || status == HTTP_STATUS_FORBIDDEN) outcome = OUTCALL_OUTCOME_UNAUTHORIZED;
    else if (status == HTTP_STATUS_CONTENT_TOO_LARGE) outcome = OUTCALL_OUTCOME_TOO_LARGE;
    else if (is_server_fault(status)) outcome = OUTCALL_OUTCOME_UNKNOWN;
    if (outcome == OUTCALL_OUTCOME_LIMITED || outcome == OUTCALL_OUTCOME_UNKNOWN) {
        ctx->parsed->result.retry_after_s = clamp_wait(ctx->input->event->retry_after_s, 0);
    }
    finish(ctx, outcome, 1u);
}

static void judge_parsed(tg_verdict_ctx *ctx) {
    uint16_t status = ctx->input->event->status;
    if (status == HTTP_STATUS_OK && ctx->doc->ok_state == TG_OK_TRUE) {
        judge_ok_true(ctx);
        return;
    }
    if (ctx->doc->ok_state == TG_OK_FALSE) {
        uint32_t code = ctx->doc->has_error_code != 0 ? ctx->doc->error_code : (uint32_t)status;
        if (status >= HTTP_STATUS_BAD_REQUEST && status <= HTTP_STATUS_LAST && ctx->doc->has_error_code == 0) code = status;
        judge_error_code(ctx, code);
        return;
    }
    judge_non_200_fallback(ctx);
}

static bool answer_is_unread(uint8_t drv) { return drv == TG_DRV_TOO_LARGE || drv == TG_DRV_NO_ROOM; }

bool telegram_parse_answer(const telegram_parse_input *input, telegram_parsed *parsed) {
    telegram_json_doc doc;
    tg_verdict_ctx ctx = {.input = input, .doc = &doc, .parsed = parsed};
    if (parsed == NULL) return false;
    memset(parsed, 0, sizeof *parsed);
    if (input == NULL || input->event == NULL) return false;
    memset(&doc, 0, sizeof doc);
    if (answer_is_unread(input->event->outcome)) judge_non_200_fallback(&ctx);
    else if (input->event->outcome != TG_DRV_ANSWERED) map_driver_failure(&ctx);
    else if (telegram_parse_json(input, &doc)) judge_parsed(&ctx);
    else judge_non_200_fallback(&ctx);
    return true;
}
