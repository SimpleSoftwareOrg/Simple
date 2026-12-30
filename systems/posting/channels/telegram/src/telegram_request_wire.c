#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/cred/cred.h"
#include "systems/posting/channels/telegram/src/telegram_request_part.h"
#include "systems/posting/shared/posting_picture_form/posting_picture_form.h"

_Static_assert((int)TELEGRAM_SERVICE == (int)POSTING_PICTURE_FORM_TELEGRAM, "the picture rule means this service");
_Static_assert((int)POSTING_PICTURE_FORM_TELEGRAM_TAKES == (1 << (int)POSTING_PICTURE_FORM_JPEG | 1 << (int)POSTING_PICTURE_FORM_PNG),
               "the picture formats this adapter states");

static const char tg_method[] = "POST";
static const char tg_host[] = "api.telegram.org";
static const char tg_content_type[] = "application/json";

void telegram_req_work_bind(telegram_req_work *work, unsigned char *arena, size_t arena_bytes) {
    memset(work, 0, sizeof *work);
    if (arena == NULL || arena_bytes < TELEGRAM_REQ_ARENA_BYTES) return;
    work->json_room = arena;
    work->path_room = arena + TELEGRAM_REQ_JSON_BYTES;
    work->body_room = work->path_room + TELEGRAM_REQ_PATH_BYTES;
}

static core_str_t key_name_of(uint8_t account) {
    if (account == EDITORIAL_ACCOUNT_TEST) return core_str_from_cstr("TELEGRAM_BOT_TOKEN_TEST");
    if (account == EDITORIAL_ACCOUNT_LIVE) return core_str_from_cstr("TELEGRAM_BOT_TOKEN");
    return (core_str_t){NULL, 0};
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
    core_str_t key_name = key_name_of(plan->account);
    size_t len;
    if (suffix.len == 0 || key_name.len == 0) return false;
    memset(&writer, 0, sizeof writer);
    if (!core_buf_init(&out, (char *)work->path_room, TELEGRAM_REQ_PATH_BYTES)) return false;
    writer.out = &out;
    cred_put_literal(&writer, core_str_from_cstr("/bot"));
    cred_put_name(&writer, CRED_SECRET, key_name);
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
    fixed->method_bytes = sizeof tg_method - 1u;
    fixed->host_bytes = sizeof tg_host - 1u;
    fixed->path_bytes = work->path_bytes & UINT16_MAX;
    fixed->type_bytes = sizeof tg_content_type - 1u;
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
        return CHANNELS_REFUSE_NONE;
    }
    if (operation == CHANNELS_OP_EDIT) {
        *method_code = has_photo != 0 ? TELEGRAM_METHOD_EDIT_CAPTION : TELEGRAM_METHOD_EDIT_TEXT;
        return CHANNELS_REFUSE_NONE;
    }
    if (operation == CHANNELS_OP_DELETE) {
        *method_code = TELEGRAM_METHOD_DELETE_MESSAGE;
        return CHANNELS_REFUSE_NONE;
    }
    return CHANNELS_REFUSE_UNSUPPORTED_OP;
}

static size_t text_limit_of(const posting_content_view *content, uint8_t has_photo) {
    size_t limit = has_photo != 0 ? (size_t)TELEGRAM_CAPTION_MAX_CHARS : (size_t)TELEGRAM_TEXT_MAX_CHARS;
    uint32_t desc_max = has_photo != 0 ? content->desc.caption_max_chars : content->desc.text_max_chars;
    if (content->has_desc != 0 && desc_max > 0 && (size_t)desc_max < limit) {
        return (size_t)desc_max;
    }
    return limit;
}

static uint32_t check_text_limits(const posting_content_view *content, const telegram_req_plan *plan) {
    size_t units = 0;
    size_t limit = text_limit_of(content, plan->has_photo);
    if (plan->text.len > TELEGRAM_TEXT_BUF_MAX) return CHANNELS_REFUSE_OVER_LIMIT;
    if (!telegram_request_count_utf16(plan->text, &units)) return CHANNELS_REFUSE_CONTENT_MISSING;
    if (plan->has_photo == 0 && units == 0) return CHANNELS_REFUSE_CONTENT_MISSING;
    return units > limit ? CHANNELS_REFUSE_OVER_LIMIT : CHANNELS_REFUSE_NONE;
}

static bool content_matches_arg(const posting_content_view *content, const channels_call_arg *arg,
                                uint16_t operation) {
    if (arg->channel != 0 && content->channel != 0 && content->channel != arg->channel) return false;
    if (operation == CHANNELS_OP_DELETE) return true;
    return memcmp(content->pub_id, arg->pub_id, CHANNELS_ID_BYTES) == 0 && content->revision == arg->revision;
}

static uint32_t validate_content(const posting_content_view *content, const channels_call_arg *arg,
                                 telegram_req_plan *plan) {
    if (!content_matches_arg(content, arg, plan->operation)) return CHANNELS_REFUSE_CONTENT_MISSING;
    plan->account = content->account;
    if (key_name_of(plan->account).len == 0) return CHANNELS_REFUSE_BAD_ROUTE;
    plan->chat_id = posting_content_find_route_id(content, EDITORIAL_ROUTE_ID_CHAT);
    if (!telegram_request_chat_id_valid(plan->chat_id)) return CHANNELS_REFUSE_BAD_ROUTE;
    if (plan->operation == CHANNELS_OP_EDIT) {
        return content->approved_edit != 0 ? CHANNELS_REFUSE_NONE : CHANNELS_REFUSE_CONTENT_MISSING;
    }
    if (plan->operation != CHANNELS_OP_DELETE && content->approved == 0) {
        return CHANNELS_REFUSE_CONTENT_MISSING;
    }
    return CHANNELS_REFUSE_NONE;
}

static uint32_t validate_media_and_text(const posting_content_view *content, telegram_req_plan *plan) {
    plan->text = content->text;
    if (plan->operation == CHANNELS_OP_EDIT) return check_text_limits(content, plan);
    if (content->image_count > 1u) return CHANNELS_REFUSE_OVER_LIMIT;
    if (plan->has_photo != 0) {
        const posting_content_image *img = &content->images[0];
        if (img->has_url == 0 || img->url_len == 0 || img->url_len > TELEGRAM_URL_MAX) {
            return CHANNELS_REFUSE_CONTENT_MISSING;
        }
        plan->photo_url = (core_str_t){img->url, img->url_len};
        if (!telegram_request_photo_url_valid(plan->photo_url)) return CHANNELS_REFUSE_CONTENT_MISSING;
    }
    return check_text_limits(content, plan);
}

static bool resolve_message_id(const posting_content_view *content, const channels_call_arg *arg,
                               core_str_t chat_id, uint64_t *message_id) {
    if (content->message_moved != 0) return false;
    if (arg->ref_bytes > 0) return telegram_request_message_id_of(arg, chat_id, message_id);
    if (content->has_remote_id == 0) return false;
    return telegram_request_message_id_text(content->remote_id, chat_id, message_id);
}

static uint32_t validate_plan(const posting_content_view *content, const outcall_go *event,
                              telegram_req_plan *plan) {
    channels_call_arg arg;
    uint32_t reason;
    memcpy(&arg, event->arg, sizeof arg);
    if (event->service != TELEGRAM_SERVICE) return CHANNELS_REFUSE_BAD_ROUTE;
    if (arg.step != CHANNELS_STEP_SINGLE) return CHANNELS_REFUSE_UNSUPPORTED_OP;
    plan->operation = event->operation;
    plan->has_photo = content->image_count > 0 ? 1u : 0u;
    if (event->operation == CHANNELS_OP_EDIT) plan->has_photo = content->live_picture;
    reason = choose_method(event->operation, plan->has_photo, &plan->method_code);
    if (reason != CHANNELS_REFUSE_NONE) return reason;
    reason = validate_content(content, &arg, plan);
    if (reason != CHANNELS_REFUSE_NONE) return reason;
    if (event->operation != CHANNELS_OP_SEND && !resolve_message_id(content, &arg, plan->chat_id, &plan->message_id)) {
        return CHANNELS_REFUSE_BAD_ROUTE;
    }
    return event->operation == CHANNELS_OP_DELETE ? CHANNELS_REFUSE_NONE : validate_media_and_text(content, plan);
}

static bool work_ready(const telegram_req_work *work) {
    return work != NULL && work->json_room != NULL && work->path_room != NULL && work->body_room != NULL;
}

static uint32_t run_build(const posting_content_view *content, const telegram_req_call *call,
                          telegram_req_work *work, telegram_req_out *built) {
    telegram_req_plan plan;
    uint32_t reason;
    memset(&plan, 0, sizeof plan);
    reason = validate_plan(content, call->event, &plan);
    if (reason != CHANNELS_REFUSE_NONE) return reason;
    work->operation = plan.operation;
    work->has_photo = plan.has_photo;
    work->method_code = plan.method_code;
    if (!telegram_req_write_body(&plan, work, &reason)) return reason;
    if (!telegram_req_write_wire(&plan, work)) return CHANNELS_REFUSE_OVER_LIMIT;
    return telegram_req_pack_out(work, call, built) ? CHANNELS_REFUSE_NONE : CHANNELS_REFUSE_OVER_LIMIT;
}

uint32_t telegram_request_build(const posting_content_view *content, const telegram_req_call *call,
                                telegram_req_work *work, telegram_req_out *built) {
    if (built == NULL) return CHANNELS_REFUSE_OVER_LIMIT;
    memset(&built->fixed, 0, sizeof built->fixed);
    built->tail_bytes = 0;
    if (call == NULL || call->head == NULL || call->event == NULL || !work_ready(work)) {
        return CHANNELS_REFUSE_OVER_LIMIT;
    }
    if (content == NULL) return CHANNELS_REFUSE_CONTENT_MISSING;
    return run_build(content, call, work, built);
}
