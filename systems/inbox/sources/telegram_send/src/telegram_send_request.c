#include <string.h>

#include "systems/inbox/sources/telegram_send/src/telegram_send_internal.h"

static const char telegram_send_method[] = "POST";
static const char telegram_send_host[] = "api.telegram.org";
static const char telegram_send_type[] = "application/json";

static bool telegram_send_build_path(telegram_send_req_work *work) {
    memset(&work->writer, 0, sizeof work->writer);
    if (!core_buf_init(&work->path, work->path_room, sizeof work->path_room)) return false;
    work->writer.out = &work->path;
    cred_put_literal(&work->writer, core_str_from_cstr("/bot"));
    cred_put_name(&work->writer, CRED_SECRET, core_str_from_cstr("TELEGRAM_BOT_TOKEN"));
    cred_put_literal(&work->writer, core_str_from_cstr("/sendMessage"));
    return !core_buf_overflow(&work->path) && work->writer.depth == 0U;
}

static bool telegram_send_build_body(telegram_send_req_work *work, uint32_t places[2]) {
    size_t pos_one;
    size_t pos_two;
    memset(&work->writer, 0, sizeof work->writer);
    if (!core_buf_init(&work->body, work->body_room, sizeof work->body_room)) return false;
    work->writer.out = &work->body;
    cred_put_literal(&work->writer, core_str_from_cstr("{\"chat_id\":\""));
    pos_one = core_buf_len(&work->body);
    cred_put_literal(&work->writer, core_str_from_cstr("\",\"text\":\""));
    pos_two = core_buf_len(&work->body);
    cred_put_literal(&work->writer, core_str_from_cstr("\"}"));
    if (core_buf_overflow(&work->body) || work->writer.depth != 0U) return false;
    if (pos_one > UINT32_MAX || pos_two > UINT32_MAX) return false;
    memcpy(&places[0], &pos_one, sizeof places[0]);
    memcpy(&places[1], &pos_two, sizeof places[1]);
    return true;
}

static uint16_t telegram_send_u16(size_t value) {
    uint16_t result = 0U;
    if (value > UINT16_MAX) return 0U;
    memcpy(&result, &value, sizeof result);
    return result;
}

static uint32_t telegram_send_u32(size_t value) {
    uint32_t result = 0U;
    if (value > UINT32_MAX) return 0U;
    memcpy(&result, &value, sizeof result);
    return result;
}

static unsigned char *telegram_send_put_bytes(unsigned char *place, const void *bytes, size_t len) {
    if (len > 0U) memcpy(place, bytes, len);
    return place + len;
}

static void telegram_send_fill_blobs(const telegram_send_item *item, outcall_request_blobs *fixed) {
    fixed->blob_count = 2U;
    fixed->blob_encoding[0] = OUTCALL_BLOB_ENC_JSON_STRING;
    fixed->blob_encoding[1] = OUTCALL_BLOB_ENC_JSON_STRING;
    fixed->blob_bytes[0] = item->recipient_blob_bytes;
    fixed->blob_bytes[1] = item->text_bytes;
    memcpy(fixed->blob_hash, item->recipient_blob_hash, SOURCES_HASH_BYTES);
    memcpy(fixed->blob_hash + SOURCES_HASH_BYTES, item->text_hash, SOURCES_HASH_BYTES);
}

static void telegram_send_fill_fixed(const telegram_send_req_work *work, const telegram_send_item *item,
                                     const outcall_go *event, outcall_request_blobs *fixed) {
    fixed->starts = event->starts;
    fixed->start_by_us = event->start_by_us;
    fixed->deadline_us = event->deadline_us;
    fixed->budget_ms = event->budget_ms <= OUTCALL_BUDGET_MAX_MS
                           ? event->budget_ms : (uint32_t)OUTCALL_BUDGET_MAX_MS;
    fixed->answer_max = OUTCALL_ANSWERED_TAIL_MAX;
    fixed->method_bytes = telegram_send_u16(sizeof telegram_send_method - 1U);
    fixed->host_bytes = telegram_send_u16(sizeof telegram_send_host - 1U);
    fixed->path_bytes = telegram_send_u16(core_buf_len(&work->path));
    fixed->type_bytes = telegram_send_u16(sizeof telegram_send_type - 1U);
    fixed->body_bytes = telegram_send_u32(core_buf_len(&work->body));
    fixed->to_blob = 1U;
    telegram_send_fill_blobs(item, fixed);
}

static void telegram_send_fill_tail(const telegram_send_req_work *work, unsigned char *tail) {
    unsigned char *place = telegram_send_put_bytes(tail, telegram_send_method, sizeof telegram_send_method - 1U);
    place = telegram_send_put_bytes(place, telegram_send_host, sizeof telegram_send_host - 1U);
    place = telegram_send_put_bytes(place, work->path_room, core_buf_len(&work->path));
    place = telegram_send_put_bytes(place, telegram_send_type, sizeof telegram_send_type - 1U);
    (void)telegram_send_put_bytes(place, work->body_room, core_buf_len(&work->body));
}

static void telegram_send_refuse_go(ev_out *out, uint64_t go_seq) {
    telegram_send_done_arg done_arg = {.fail_reason = SOURCES_SEND_FAIL_NOT_SENT};
    outcall_result result = {.go_seq = go_seq, .outcome = OUTCALL_OUTCOME_REFUSED, .exchanged = 0U};
    memcpy(result.done_arg, &done_arg, sizeof done_arg);
    (void)telegram_send_emit_result(out, &result);
}

static const telegram_send_item *telegram_send_match_go(const telegram_send_book *book,
                                                        const outcall_go *event) {
    telegram_send_arg arg;
    uint32_t slot;
    memcpy(&arg, event->arg, sizeof arg);
    if (!telegram_send_all_zero(arg.reserved, sizeof arg.reserved)) return NULL;
    slot = telegram_send_find_slot_call(book, event->call);
    if (slot == TELEGRAM_SEND_NO_SLOT) return NULL;
    if (book->items[slot].state != TELEGRAM_SEND_SLOT_WANTED) return NULL;
    if (book->items[slot].send_seq != arg.send_seq) return NULL;
    if (memcmp(book->items[slot].reply_id, arg.reply_id, 16U) != 0) return NULL;
    return &book->items[slot];
}

static void telegram_send_emit_built(telegram_send_req_work *work, const outcall_request_blobs *fixed,
                                     ev_out *out) {
    uint32_t tail_len = (uint32_t)(fixed->method_bytes + fixed->host_bytes + fixed->path_bytes +
                                   fixed->type_bytes + fixed->body_bytes);
    unsigned char *tail;
    if (tail_len > sizeof work->tail_room) {
        telegram_send_refuse_go(out, fixed->go_seq);
        return;
    }
    telegram_send_fill_tail(work, work->tail_room);
    tail = telegram_send_emit_request_blobs(out, fixed, tail_len);
    if (tail == NULL) return;
    memcpy(tail, work->tail_room, tail_len);
    ev_commit(out);
}

static bool telegram_send_go_ready(const telegram_send_book *book, const ev_head *head,
                                   const outcall_go *event, const telegram_send_req_work *work) {
    if (book == NULL || head == NULL || event == NULL || work == NULL) return false;
    return event->service == SOURCES_SERVICE_TELEGRAM_SEND && event->operation == SOURCES_OP_SEND_MESSAGE;
}

void telegram_send_on_outcall_go(const ev_view *view, const ev_head *head,
                                 const outcall_go *event, ev_out *out) {
    const telegram_send_book *book = telegram_send_read_book(view);
    uint32_t room_bytes = 0U;
    telegram_send_req_work *work = ev_scratch(out, &room_bytes);
    const telegram_send_item *item;
    outcall_request_blobs fixed = {0};
    if (room_bytes < sizeof *work || !telegram_send_go_ready(book, head, event, work)) return;
    item = telegram_send_match_go(book, event);
    if (item == NULL || !telegram_send_build_path(work) || !telegram_send_build_body(work, fixed.blob_place)) {
        telegram_send_refuse_go(out, head->seq);
        return;
    }
    fixed.go_seq = head->seq;
    telegram_send_fill_fixed(work, item, event, &fixed);
    telegram_send_emit_built(work, &fixed, out);
}
