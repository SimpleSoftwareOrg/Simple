#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/cred/cred.h"
#include "systems/posting/channels/telegram/src/telegram_request_part.h"

static const char tg_method[] = "POST";
static const char tg_host[] = "api.telegram.org";
static const char tg_content_type[] = "application/json";
static const char tg_secret_name[] = "TELEGRAM_BOT_TOKEN";

void telegram_req_work_bind(telegram_req_work *work, unsigned char *arena, size_t arena_bytes) {
    memset(work, 0, sizeof *work);
    if (arena == NULL || arena_bytes < TELEGRAM_REQ_ARENA_BYTES) return;
    work->json_room = arena;
    work->path_room = arena + TELEGRAM_REQ_JSON_BYTES;
    work->body_room = work->path_room + TELEGRAM_REQ_PATH_BYTES;
}

static core_str_t method_suffix(uint8_t method_code) {
    if (method_code == TELEGRAM_METHOD_SEND_MESSAGE) return core_str_from_cstr("/sendMessage");
    if (method_code == TELEGRAM_METHOD_SEND_PHOTO) return core_str_from_cstr("/sendPhoto");
    if (method_code == TELEGRAM_METHOD_EDIT_TEXT) return core_str_from_cstr("/editMessageText");
    if (method_code == TELEGRAM_METHOD_EDIT_CAPTION) return core_str_from_cstr("/editMessageCaption");
    if (method_code == TELEGRAM_METHOD_DELETE_MESSAGE) return core_str_from_cstr("/deleteMessage");
    return (core_str_t){NULL, 0};
}

static bool build_path_template(const telegram_req_plan *plan, telegram_req_work *work) {
    core_buf_t out;
    cred_writer writer;
    core_str_t suffix = method_suffix(plan->method_code);
    size_t len;
    if (suffix.len == 0) return false;
    memset(&writer, 0, sizeof writer);
    if (!core_buf_init(&out, (char *)work->path_room, TELEGRAM_REQ_PATH_BYTES)) return false;
    writer.out = &out;
    cred_put_literal(&writer, core_str_from_cstr("/bot"));
    cred_put_name(&writer, CRED_SECRET, core_str_from_cstr(tg_secret_name));
    cred_put_literal(&writer, suffix);
    len = core_buf_len(&out);
    if (core_buf_overflow(&out) || writer.depth != 0 || len > TELEGRAM_REQ_PATH_BYTES) return false;
    work->path_bytes = len & UINT32_MAX;
    return true;
}

static bool build_body_template(telegram_req_work *work) {
    core_buf_t out;
    cred_writer writer;
    core_str_t json = {(const char *)work->json_room, work->json_bytes};
    size_t len;
    memset(&writer, 0, sizeof writer);
    if (!core_buf_init(&out, (char *)work->body_room, TELEGRAM_REQ_BODY_BYTES)) return false;
    writer.out = &out;
    cred_put_literal(&writer, json);
    len = core_buf_len(&out);
    if (core_buf_overflow(&out) || writer.depth != 0 || len > TELEGRAM_REQ_BODY_BYTES) return false;
    work->body_bytes = len & UINT32_MAX;
    return true;
}

static bool sum_tail(const telegram_req_work *work, uint32_t *total_out) {
    size_t total = (sizeof tg_method - 1u) + (sizeof tg_host - 1u) + (sizeof tg_content_type - 1u);
    total += (size_t)work->path_bytes + (size_t)work->body_bytes;
    if (total > TELEGRAM_REQ_TAIL_BYTES || total > UINT32_MAX) return false;
    *total_out = total & UINT32_MAX;
    return true;
}

static unsigned char *append_bytes(unsigned char *dst, const void *src, size_t len) {
    if (len > 0) memcpy(dst, src, len);
    return dst + len;
}

static bool fill_fixed(const telegram_req_work *work, const telegram_req_call *call, outcall_request *fixed) {
    uint32_t budget = call->event->budget_ms <= OUTCALL_BUDGET_MAX_MS ? call->event->budget_ms : OUTCALL_BUDGET_MAX_MS;
    if (work->path_bytes > UINT16_MAX) return false;
    memset(fixed, 0, sizeof *fixed);
    fixed->starts = call->event->starts;
    fixed->go_seq = call->head->seq;
    fixed->start_by_us = call->event->start_by_us;
    fixed->deadline_us = call->event->deadline_us;
    fixed->budget_ms = budget;
    fixed->answer_max = OUTCALL_ANSWER_MAX;
    fixed->method_bytes = 4u;
    fixed->host_bytes = 16u;
    fixed->path_bytes = work->path_bytes & UINT16_MAX;
    fixed->type_bytes = 16u;
    fixed->body_bytes = work->body_bytes;
    return true;
}

bool telegram_req_pack_out(const telegram_req_work *work, const telegram_req_call *call, telegram_req_out *built) {
    uint32_t tail_len = 0;
    unsigned char *cursor;
    if (!sum_tail(work, &tail_len) || built->tail == NULL || tail_len > built->tail_cap) return false;
    if (!fill_fixed(work, call, &built->fixed)) return false;
    built->tail_bytes = tail_len;
    cursor = append_bytes(built->tail, tg_method, sizeof tg_method - 1u);
    cursor = append_bytes(cursor, tg_host, sizeof tg_host - 1u);
    cursor = append_bytes(cursor, work->path_room, work->path_bytes);
    cursor = append_bytes(cursor, tg_content_type, sizeof tg_content_type - 1u);
    (void)append_bytes(cursor, work->body_room, work->body_bytes);
    return true;
}

bool telegram_req_write_wire(const telegram_req_plan *plan, telegram_req_work *work) {
    return build_path_template(plan, work) && build_body_template(work);
}

static uint32_t choose_method(uint16_t operation, uint8_t has_photo, uint8_t *method_code) {
    if (operation == CHANNELS_OP_SEND) {
        *method_code = has_photo != 0 ? TELEGRAM_METHOD_SEND_PHOTO : TELEGRAM_METHOD_SEND_MESSAGE;
        return TELEGRAM_REFUSE_NONE;
    }
    if (operation == CHANNELS_OP_EDIT) {
        *method_code = has_photo != 0 ? TELEGRAM_METHOD_EDIT_CAPTION : TELEGRAM_METHOD_EDIT_TEXT;
        return TELEGRAM_REFUSE_NONE;
    }
    if (operation == CHANNELS_OP_DELETE) {
        *method_code = TELEGRAM_METHOD_DELETE_MESSAGE;
        return TELEGRAM_REFUSE_NONE;
    }
    return TELEGRAM_REFUSE_NOT_SUPPORTED;
}

static uint32_t check_text_limits(const telegram_req_plan *plan) {
    size_t units = 0;
    size_t limit = plan->has_photo != 0 ? (size_t)TELEGRAM_CAPTION_MAX_CHARS : (size_t)TELEGRAM_TEXT_MAX_CHARS;
    if (!telegram_request_count_utf16(plan->text, &units)) return TELEGRAM_REFUSE_BAD_UTF8;
    if (plan->has_photo == 0 && units == 0) return TELEGRAM_REFUSE_TEXT_EMPTY;
    if (units > limit) {
        return plan->has_photo != 0 ? TELEGRAM_REFUSE_CAPTION_TOO_LONG : TELEGRAM_REFUSE_TEXT_TOO_LONG;
    }
    return TELEGRAM_REFUSE_NONE;
}

static bool content_matches_arg(const telegram_content *content, const channels_call_arg *arg, uint16_t operation) {
    if (arg->channel != 0 && content->channel != 0 && content->channel != arg->channel) return false;
    if (operation == CHANNELS_OP_DELETE) return true;
    return memcmp(content->pub_id, arg->pub_id, CHANNELS_ID_BYTES) == 0 && content->revision == arg->revision;
}

static uint32_t validate_content(const telegram_content *content, const channels_call_arg *arg,
                                 telegram_req_plan *plan) {
    if (!content_matches_arg(content, arg, plan->operation)) return TELEGRAM_REFUSE_CONTENT_MISMATCH;
    if (content->chat_id_bytes == 0 || content->chat_id_bytes > TELEGRAM_CHAT_ID_MAX) return TELEGRAM_REFUSE_BAD_CHAT_ID;
    plan->chat_id = (core_str_t){content->chat_id, content->chat_id_bytes};
    if (!telegram_request_chat_id_valid(plan->chat_id)) return TELEGRAM_REFUSE_BAD_CHAT_ID;
    if (plan->operation != CHANNELS_OP_DELETE && content->text_bytes > TELEGRAM_TEXT_BUF_MAX) {
        return content->has_photo != 0 ? TELEGRAM_REFUSE_CAPTION_TOO_LONG : TELEGRAM_REFUSE_TEXT_TOO_LONG;
    }
    return TELEGRAM_REFUSE_NONE;
}

static uint32_t validate_media_and_text(const telegram_content *content, telegram_req_plan *plan) {
    plan->text = (core_str_t){content->text, content->text_bytes};
    if (plan->has_photo != 0) {
        if (content->photo_url_bytes == 0 || content->photo_url_bytes > TELEGRAM_URL_MAX) {
            return TELEGRAM_REFUSE_BAD_PHOTO_URL;
        }
        plan->photo_url = (core_str_t){content->photo_url, content->photo_url_bytes};
        if (!telegram_request_photo_url_valid(plan->photo_url)) return TELEGRAM_REFUSE_BAD_PHOTO_URL;
    }
    return check_text_limits(plan);
}

static uint32_t validate_plan(const telegram_content *content, const outcall_go *event,
                              telegram_req_plan *plan) {
    channels_call_arg arg;
    uint32_t reason;
    memcpy(&arg, event->arg, sizeof arg);
    if (event->service != TELEGRAM_SERVICE) return TELEGRAM_REFUSE_BAD_SERVICE;
    if (arg.step != CHANNELS_STEP_SINGLE) return TELEGRAM_REFUSE_BAD_STEP;
    plan->operation = event->operation;
    plan->has_photo = content->has_photo != 0 ? 1u : 0u;
    reason = choose_method(event->operation, plan->has_photo, &plan->method_code);
    if (reason != TELEGRAM_REFUSE_NONE) return reason;
    reason = validate_content(content, &arg, plan);
    if (reason != TELEGRAM_REFUSE_NONE) return reason;
    if (event->operation != CHANNELS_OP_SEND && !telegram_request_message_id_of(&arg, plan->chat_id, &plan->message_id)) {
        return TELEGRAM_REFUSE_BAD_MESSAGE_ID;
    }
    return event->operation == CHANNELS_OP_DELETE ? TELEGRAM_REFUSE_NONE : validate_media_and_text(content, plan);
}

static bool work_ready(const telegram_req_work *work) {
    return work != NULL && work->json_room != NULL && work->path_room != NULL && work->body_room != NULL;
}

static uint32_t run_build(const telegram_content *content, const telegram_req_call *call,
                          telegram_req_work *work, telegram_req_out *built) {
    telegram_req_plan plan;
    uint32_t reason;
    memset(&plan, 0, sizeof plan);
    reason = validate_plan(content, call->event, &plan);
    if (reason != TELEGRAM_REFUSE_NONE) return reason;
    work->operation = plan.operation;
    work->has_photo = plan.has_photo;
    work->method_code = plan.method_code;
    if (!telegram_req_write_body(&plan, work, &reason)) return reason;
    if (!telegram_req_write_wire(&plan, work)) return TELEGRAM_REFUSE_BODY_TOO_LONG;
    return telegram_req_pack_out(work, call, built) ? TELEGRAM_REFUSE_NONE : TELEGRAM_REFUSE_BODY_TOO_LONG;
}

uint32_t telegram_request_build(const telegram_content *content, const telegram_req_call *call,
                                telegram_req_work *work, telegram_req_out *built) {
    if (built == NULL) return TELEGRAM_REFUSE_NO_SCRATCH;
    memset(&built->fixed, 0, sizeof built->fixed);
    built->tail_bytes = 0;
    if (call == NULL || call->head == NULL || call->event == NULL || !work_ready(work)) {
        return TELEGRAM_REFUSE_NO_SCRATCH;
    }
    if (content == NULL) return TELEGRAM_REFUSE_NO_CONTENT;
    return run_build(content, call, work, built);
}
