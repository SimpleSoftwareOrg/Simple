#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "systems/posting/channels/telegram/src/telegram_request_part.h"

static void put_kv_str(json_writer_t *writer, const char *key, core_str_t val) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_string(writer, val);
}

static void put_kv_u64(json_writer_t *writer, const char *key, uint64_t val) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_u64(writer, val);
}

static void encode_send(json_writer_t *writer, const telegram_req_plan *plan) {
    if (plan->method_code == TELEGRAM_METHOD_SEND_MESSAGE) {
        put_kv_str(writer, "text", plan->text);
        return;
    }
    put_kv_str(writer, "photo", plan->photo_url);
    if (plan->text.len > 0) put_kv_str(writer, "caption", plan->text);
}

static void encode_edit(json_writer_t *writer, const telegram_req_plan *plan) {
    put_kv_u64(writer, "message_id", plan->message_id);
    if (plan->method_code == TELEGRAM_METHOD_EDIT_TEXT) {
        put_kv_str(writer, "text", plan->text);
        return;
    }
    put_kv_str(writer, "caption", plan->text);
}

static void encode_fields(json_writer_t *writer, const telegram_req_plan *plan) {
    json_w_begin_object(writer);
    put_kv_str(writer, "chat_id", plan->chat_id);
    if (plan->method_code == TELEGRAM_METHOD_DELETE_MESSAGE) put_kv_u64(writer, "message_id", plan->message_id);
    else if (plan->operation == CHANNELS_OP_SEND) encode_send(writer, plan);
    else encode_edit(writer, plan);
    json_w_end_object(writer);
}

bool telegram_req_write_body(const telegram_req_plan *plan, telegram_req_work *work, uint32_t *refuse_reason) {
    core_buf_t out;
    json_writer_t writer;
    size_t written;
    *refuse_reason = TELEGRAM_REFUSE_BODY_TOO_LONG;
    if (!core_buf_init(&out, (char *)work->json_room, TELEGRAM_REQ_JSON_BYTES)) return false;
    if (!json_w_init(&writer, &out)) return false;
    encode_fields(&writer, plan);
    written = core_buf_len(&out);
    if (!json_w_done(&writer) || written > TELEGRAM_REQ_JSON_BYTES) return false;
    work->json_bytes = written & UINT32_MAX;
    return true;
}
