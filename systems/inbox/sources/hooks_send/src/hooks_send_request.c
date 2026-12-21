#include <string.h>

#include "systems/inbox/sources/hooks_send/src/hooks_send_internal.h"

static const char hooks_send_method[] = "POST";
static const char hooks_send_host[] = "graph.facebook.com";
static const char hooks_send_type[] = "application/x-www-form-urlencoded";

static uint16_t hooks_send_u16(size_t value) {
    uint16_t result = 0U;
    if (value > UINT16_MAX) return 0U;
    memcpy(&result, &value, sizeof result);
    return result;
}

static uint32_t hooks_send_u32(size_t value) {
    uint32_t result = 0U;
    if (value > UINT32_MAX) return 0U;
    memcpy(&result, &value, sizeof result);
    return result;
}

static core_str_t hooks_send_comment_suffix(uint16_t operation) {
    if (operation == SOURCES_OP_REPLY_INSTAGRAM_COMMENT) {
        return core_str_from_cstr("/replies");
    }
    return core_str_from_cstr("/comments");
}

static bool hooks_send_build_path(hooks_send_req_work *work, uint16_t operation, uint32_t *out_place) {
    memset(&work->writer, 0, sizeof work->writer);
    if (!core_buf_init(&work->path, work->path_room, sizeof work->path_room)) return false;
    work->writer.out = &work->path;
    if (hooks_send_operation_is_message(operation)) {
        cred_put_literal(&work->writer, core_str_from_cstr("/v21.0/me/messages"));
        *out_place = 0U;
    } else {
        cred_put_literal(&work->writer, core_str_from_cstr("/v21.0/"));
        *out_place = hooks_send_u32(core_buf_len(&work->path));
        cred_put_literal(&work->writer, hooks_send_comment_suffix(operation));
    }
    return !core_buf_overflow(&work->path) && work->writer.depth == 0U;
}

static core_str_t hooks_send_secret_name(uint16_t operation) {
    if (hooks_send_service_for(operation) == SOURCES_SERVICE_INSTAGRAM_SEND) {
        return core_str_from_cstr("IG_ACCESS_TOKEN");
    }
    return core_str_from_cstr("FACEBOOK_PAGE_TOKEN");
}

static bool hooks_send_build_auth(hooks_send_req_work *work, uint16_t operation) {
    memset(&work->writer, 0, sizeof work->writer);
    if (!core_buf_init(&work->auth, work->auth_room, sizeof work->auth_room)) return false;
    work->writer.out = &work->auth;
    cred_open(&work->writer, CRED_GROUP, 0);
    cred_put_literal(&work->writer, core_str_from_cstr("Bearer "));
    cred_put_name(&work->writer, CRED_SECRET, hooks_send_secret_name(operation));
    cred_close(&work->writer);
    return !core_buf_overflow(&work->auth) && work->writer.depth == 0U;
}

static bool hooks_send_build_body_comment(hooks_send_req_work *work, uint32_t *out_place) {
    memset(&work->writer, 0, sizeof work->writer);
    if (!core_buf_init(&work->body, work->body_room, sizeof work->body_room)) return false;
    work->writer.out = &work->body;
    cred_put_literal(&work->writer, core_str_from_cstr("message="));
    *out_place = hooks_send_u32(core_buf_len(&work->body));
    return !core_buf_overflow(&work->body) && work->writer.depth == 0U;
}

static bool hooks_send_build_body_message(hooks_send_req_work *work, uint32_t places[2]) {
    memset(&work->writer, 0, sizeof work->writer);
    if (!core_buf_init(&work->body, work->body_room, sizeof work->body_room)) return false;
    work->writer.out = &work->body;
    cred_put_literal(&work->writer, core_str_from_cstr("recipient=%7B%22id%22%3A%22"));
    places[0] = hooks_send_u32(core_buf_len(&work->body));
    cred_put_literal(&work->writer, core_str_from_cstr("%22%7D&messaging_type=RESPONSE&message="));
    places[1] = hooks_send_u32(core_buf_len(&work->body));
    return !core_buf_overflow(&work->body) && work->writer.depth == 0U;
}

static bool hooks_send_build_body(hooks_send_req_work *work, uint16_t operation, uint32_t places[2]) {
    if (hooks_send_operation_is_message(operation)) return hooks_send_build_body_message(work, places);
    return hooks_send_build_body_comment(work, &places[0]);
}

static unsigned char *hooks_send_put_bytes(unsigned char *place, const void *bytes, size_t len) {
    if (len > 0U) memcpy(place, bytes, len);
    return place + len;
}

static void hooks_send_fill_blobs(const hooks_send_item *item, outcall_request_blobs *fixed) {
    fixed->blob_count = 2U;
    if (hooks_send_operation_is_message(item->operation)) {
        fixed->blob_encoding[0] = OUTCALL_BLOB_ENC_URLENCODED;
    } else {
        fixed->blob_encoding[0] = OUTCALL_BLOB_ENC_PATH_SEGMENT;
    }
    fixed->blob_encoding[1] = OUTCALL_BLOB_ENC_URLENCODED;
    fixed->blob_bytes[0] = item->recipient_blob_bytes;
    fixed->blob_bytes[1] = item->text_bytes;
    memcpy(fixed->blob_hash, item->recipient_blob_hash, SOURCES_HASH_BYTES);
    memcpy(fixed->blob_hash + SOURCES_HASH_BYTES, item->text_hash, SOURCES_HASH_BYTES);
}

static void hooks_send_fill_fixed(const hooks_send_req_work *work, const hooks_send_item *item,
                                  const outcall_go *event, outcall_request_blobs *fixed) {
    fixed->starts = event->starts;
    fixed->start_by_us = event->start_by_us;
    fixed->deadline_us = event->deadline_us;
    fixed->budget_ms = event->budget_ms <= OUTCALL_BUDGET_MAX_MS
                           ? event->budget_ms : (uint32_t)OUTCALL_BUDGET_MAX_MS;
    fixed->answer_max = OUTCALL_ANSWERED_TAIL_MAX;
    fixed->method_bytes = hooks_send_u16(sizeof hooks_send_method - 1U);
    fixed->host_bytes = hooks_send_u16(sizeof hooks_send_host - 1U);
    fixed->path_bytes = hooks_send_u16(core_buf_len(&work->path));
    fixed->type_bytes = hooks_send_u16(sizeof hooks_send_type - 1U);
    fixed->auth_bytes = hooks_send_u16(core_buf_len(&work->auth));
    fixed->body_bytes = hooks_send_u32(core_buf_len(&work->body));
    fixed->to_blob = 1U;
    hooks_send_fill_blobs(item, fixed);
}

static void hooks_send_fill_tail(const hooks_send_req_work *work, unsigned char *tail) {
    unsigned char *place = hooks_send_put_bytes(tail, hooks_send_method, sizeof hooks_send_method - 1U);
    place = hooks_send_put_bytes(place, hooks_send_host, sizeof hooks_send_host - 1U);
    place = hooks_send_put_bytes(place, work->path_room, core_buf_len(&work->path));
    place = hooks_send_put_bytes(place, hooks_send_type, sizeof hooks_send_type - 1U);
    place = hooks_send_put_bytes(place, work->auth_room, core_buf_len(&work->auth));
    place = hooks_send_put_bytes(place, work->body_room, core_buf_len(&work->body));
    (void)place;
}

static void hooks_send_refuse_go(ev_out *out, uint64_t go_seq) {
    hooks_send_done_arg done_arg = {.fail_reason = SOURCES_SEND_FAIL_NOT_SENT};
    outcall_result result = {.go_seq = go_seq, .outcome = OUTCALL_OUTCOME_REFUSED, .exchanged = 0U};
    memcpy(result.done_arg, &done_arg, sizeof done_arg);
    (void)hooks_send_emit_result(out, &result);
}

static const hooks_send_item *hooks_send_match_go(const hooks_send_book *book,
                                                  const outcall_go *event) {
    hooks_send_arg arg;
    uint32_t slot;
    memcpy(&arg, event->arg, sizeof arg);
    if (!hooks_send_all_zero(arg.reserved, sizeof arg.reserved)) return NULL;
    slot = hooks_send_find_slot_call(book, event->call);
    if (slot == HOOKS_SEND_NO_SLOT) return NULL;
    if (book->items[slot].state != HOOKS_SEND_SLOT_WANTED) return NULL;
    if (book->items[slot].send_seq != arg.send_seq) return NULL;
    if (memcmp(book->items[slot].reply_id, arg.reply_id, 16U) != 0) return NULL;
    return &book->items[slot];
}

static void hooks_send_emit_built(hooks_send_req_work *work, const outcall_request_blobs *fixed,
                                  ev_out *out) {
    uint32_t tail_len = (uint32_t)(fixed->method_bytes + fixed->host_bytes + fixed->path_bytes +
                                   fixed->type_bytes + fixed->auth_bytes + fixed->body_bytes);
    unsigned char *tail;
    if (tail_len > sizeof work->tail_room) {
        hooks_send_refuse_go(out, fixed->go_seq);
        return;
    }
    hooks_send_fill_tail(work, work->tail_room);
    tail = hooks_send_emit_request_blobs(out, fixed, tail_len);
    if (tail == NULL) return;
    memcpy(tail, work->tail_room, tail_len);
    ev_commit(out);
}

static bool hooks_send_go_ready(const hooks_send_book *book, const ev_head *head,
                                const outcall_go *event) {
    if (book == NULL || head == NULL || event == NULL) return false;
    return hooks_send_route_valid(event->service, event->operation);
}

static bool hooks_send_build_parts(hooks_send_req_work *work, uint16_t operation,
                                   outcall_request_blobs *fixed) {
    uint32_t path_place = 0U;
    uint32_t body_places[2] = {0U, 0U};
    if (!hooks_send_build_path(work, operation, &path_place)) return false;
    if (!hooks_send_build_auth(work, operation)) return false;
    if (!hooks_send_build_body(work, operation, body_places)) return false;
    if (hooks_send_operation_is_message(operation)) {
        fixed->blob_place[0] = body_places[0];
        fixed->blob_place[1] = body_places[1];
    } else {
        fixed->blob_place[0] = path_place;
        fixed->blob_place[1] = body_places[0];
    }
    return true;
}

static bool hooks_send_window_closed(const hooks_send_item *item, const ev_head *head) {
    if (item->window_closes_utc <= 0) return false;
    return hooks_send_time_seconds(head->time_us) >= item->window_closes_utc;
}

void hooks_send_on_outcall_go(const ev_view *view, const ev_head *head,
                              const outcall_go *event, ev_out *out) {
    const hooks_send_book *book = hooks_send_read_book(view);
    uint32_t room_bytes = 0U;
    hooks_send_req_work *work = ev_scratch(out, &room_bytes);
    const hooks_send_item *item;
    outcall_request_blobs fixed = {0};
    if (room_bytes < sizeof *work || !hooks_send_go_ready(book, head, event)) return;
    item = hooks_send_match_go(book, event);
    if (item == NULL || item->operation != event->operation ||
        hooks_send_window_closed(item, head) ||
        !hooks_send_build_parts(work, item->operation, &fixed)) {
        hooks_send_refuse_go(out, head->seq);
        return;
    }
    fixed.go_seq = head->seq;
    hooks_send_fill_fixed(work, item, event, &fixed);
    hooks_send_emit_built(work, &fixed, out);
}
