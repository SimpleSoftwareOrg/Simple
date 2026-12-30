#include <string.h>

#include "systems/inbox/sources/reviews_send/src/reviews_send_internal.h"

enum { BLOBS_RECIPIENT_AND_TEXT = 2 };

static const char reviews_send_method[] = "PUT";
static const char reviews_send_host[] = "mybusiness.googleapis.com";
static const char reviews_send_type[] = "application/json";

static uint16_t reviews_send_u16(size_t value) {
    uint16_t result = 0U;
    if (value > UINT16_MAX) return 0U;
    memcpy(&result, &value, sizeof result);
    return result;
}

static uint32_t reviews_send_u32(size_t value) {
    uint32_t result = 0U;
    if (value > UINT32_MAX) return 0U;
    memcpy(&result, &value, sizeof result);
    return result;
}

static bool reviews_send_build_path(const reviews_in_poll *reader, reviews_send_req_work *work,
                                    uint32_t *out_place) {
    reviews_shared_target target;
    memset(&work->writer, 0, sizeof work->writer);
    if (!core_buf_init(&work->path, work->path_room, sizeof work->path_room)) return false;
    work->writer.out = &work->path;
    if (!reviews_in_target(reader, &target) || !reviews_shared_put_target(&work->writer, target)) return false;
    cred_put_literal(&work->writer, core_str_from_cstr("/reviews/"));
    *out_place = reviews_send_u32(core_buf_len(&work->path));
    cred_put_literal(&work->writer, core_str_from_cstr("/reply"));
    return !core_buf_overflow(&work->path) && work->writer.depth == 0U;
}

static bool reviews_send_build_auth(reviews_send_req_work *work) {
    memset(&work->writer, 0, sizeof work->writer);
    if (!core_buf_init(&work->auth, work->auth_room, sizeof work->auth_room)) return false;
    work->writer.out = &work->auth;
    cred_open(&work->writer, CRED_GROUP, 0);
    cred_put_literal(&work->writer, core_str_from_cstr("Bearer "));
    cred_put_name(&work->writer, CRED_TAKEN, core_str_from_cstr("access_token"));
    cred_close(&work->writer);
    return !core_buf_overflow(&work->auth) && work->writer.depth == 0U;
}

static bool reviews_send_build_body(reviews_send_req_work *work, uint32_t *out_place) {
    memset(&work->writer, 0, sizeof work->writer);
    if (!core_buf_init(&work->body, work->body_room, sizeof work->body_room)) return false;
    work->writer.out = &work->body;
    cred_put_literal(&work->writer, core_str_from_cstr("{\"comment\":\""));
    *out_place = reviews_send_u32(core_buf_len(&work->body));
    cred_put_literal(&work->writer, core_str_from_cstr("\"}"));
    return !core_buf_overflow(&work->body) && work->writer.depth == 0U;
}

static unsigned char *reviews_send_put_bytes(unsigned char *place, const void *bytes, size_t len) {
    if (len > 0U) memcpy(place, bytes, len);
    return place + len;
}

static void reviews_send_fill_blobs(const reviews_send_item *item, outcall_request_blobs *fixed) {
    fixed->blob_count = BLOBS_RECIPIENT_AND_TEXT;
    fixed->blob_encoding[0] = OUTCALL_BLOB_ENC_PATH_SEGMENT;
    fixed->blob_encoding[1] = OUTCALL_BLOB_ENC_JSON_STRING;
    fixed->blob_bytes[0] = item->recipient_blob_bytes;
    fixed->blob_bytes[1] = item->text_bytes;
    memcpy(fixed->blob_hash, item->recipient_blob_hash, SOURCES_HASH_BYTES);
    memcpy(fixed->blob_hash + SOURCES_HASH_BYTES, item->text_hash, SOURCES_HASH_BYTES);
}

static void reviews_send_fill_fixed(const reviews_send_req_work *work, const reviews_send_item *item,
                                    const outcall_go *event, outcall_request_blobs *fixed) {
    fixed->starts = event->starts;
    fixed->start_by_us = event->start_by_us;
    fixed->deadline_us = event->deadline_us;
    fixed->budget_ms = event->budget_ms <= OUTCALL_BUDGET_MAX_MS
                           ? event->budget_ms : (uint32_t)OUTCALL_BUDGET_MAX_MS;
    fixed->answer_max = OUTCALL_ANSWERED_TAIL_MAX;
    fixed->method_bytes = reviews_send_u16(sizeof reviews_send_method - 1U);
    fixed->host_bytes = reviews_send_u16(sizeof reviews_send_host - 1U);
    fixed->path_bytes = reviews_send_u16(core_buf_len(&work->path));
    fixed->type_bytes = reviews_send_u16(sizeof reviews_send_type - 1U);
    fixed->auth_bytes = reviews_send_u16(core_buf_len(&work->auth));
    fixed->body_bytes = reviews_send_u32(core_buf_len(&work->body));
    fixed->to_blob = 1U;
    reviews_send_fill_blobs(item, fixed);
}

static void reviews_send_fill_tail(const reviews_send_req_work *work, unsigned char *tail) {
    unsigned char *place = reviews_send_put_bytes(tail, reviews_send_method, sizeof reviews_send_method - 1U);
    place = reviews_send_put_bytes(place, reviews_send_host, sizeof reviews_send_host - 1U);
    place = reviews_send_put_bytes(place, work->path_room, core_buf_len(&work->path));
    place = reviews_send_put_bytes(place, reviews_send_type, sizeof reviews_send_type - 1U);
    place = reviews_send_put_bytes(place, work->auth_room, core_buf_len(&work->auth));
    place = reviews_send_put_bytes(place, work->body_room, core_buf_len(&work->body));
    (void)place;
}

static void reviews_send_refuse_go(ev_out *out, uint64_t go_seq, uint8_t fail_reason) {
    reviews_send_done_arg done_arg = {.fail_reason = fail_reason};
    outcall_result result = {.go_seq = go_seq, .outcome = OUTCALL_OUTCOME_REFUSED, .exchanged = 0U};
    memcpy(result.done_arg, &done_arg, sizeof done_arg);
    reviews_send_emit_result(out, &result);
}

static const reviews_send_item *reviews_send_match_go(const reviews_send_book *book,
                                                      const outcall_go *event) {
    uint32_t slot;
    slot = reviews_send_find_slot_call(book, event->call);
    if (slot == REVIEWS_SEND_NO_SLOT) return NULL;
    if (book->items[slot].state != REVIEWS_SEND_SLOT_WANTED) return NULL;
    if (!reviews_send_go_matches(&book->items[slot], event)) return NULL;
    return &book->items[slot];
}

static void reviews_send_emit_built(reviews_send_req_work *work, const outcall_request_blobs *fixed,
                                    ev_out *out) {
    uint32_t tail_len = (uint32_t)(fixed->method_bytes + fixed->host_bytes + fixed->path_bytes +
                                   fixed->type_bytes + fixed->auth_bytes + fixed->body_bytes);
    unsigned char *tail;
    if (tail_len > sizeof work->tail_room) {
        reviews_send_refuse_go(out, fixed->go_seq, SOURCES_SEND_FAIL_NOT_SENT);
        return;
    }
    reviews_send_fill_tail(work, work->tail_room);
    tail = reviews_send_emit_request_blobs(out, fixed, tail_len);
    if (tail == NULL) return;
    memcpy(tail, work->tail_room, tail_len);
    ev_commit(out);
}

static bool reviews_send_go_ready(const reviews_send_book *book, const ev_head *head,
                                  const outcall_go *event, const reviews_send_req_work *work) {
    if (book == NULL || head == NULL || event == NULL || work == NULL) return false;
    return event->service == SOURCES_SERVICE_REVIEWS_SEND && reviews_send_operation_ok(event->operation);
}

static bool reviews_send_build_parts(const reviews_in_poll *reader, reviews_send_req_work *work,
                                     outcall_request_blobs *fixed) {
    uint32_t path_place = 0U;
    uint32_t body_place = 0U;
    if (!reviews_send_build_path(reader, work, &path_place)) return false;
    if (!reviews_send_build_auth(work)) return false;
    if (!reviews_send_build_body(work, &body_place)) return false;
    fixed->blob_place[0] = path_place;
    fixed->blob_place[1] = body_place;
    return true;
}

void reviews_send_on_outcall_go(const ev_view *view, const ev_head *head,
                                const outcall_go *event, ev_out *out) {
    const reviews_send_book *book = reviews_send_read_book(view);
    uint32_t room_bytes = 0U;
    reviews_send_req_work *work = ev_scratch(out, &room_bytes);
    const reviews_send_item *item;
    outcall_request_blobs fixed = {0};
    if (room_bytes < sizeof *work || !reviews_send_go_ready(book, head, event, work)) return;
    item = reviews_send_match_go(book, event);
    fixed.go_seq = head->seq;
    if (item == NULL) {
        reviews_send_refuse_go(out, head->seq, SOURCES_SEND_FAIL_NOT_SENT);
    } else if (event->operation == SOURCES_OP_REFRESH_TOKEN) {
        reviews_send_emit_token_request(head, event, &work->token, out);
    } else if (!reviews_send_build_parts(reviews_send_read_reader(view), work, &fixed)) {
        reviews_send_refuse_go(out, head->seq, SOURCES_SEND_FAIL_BAD_CONFIG);
    } else {
        reviews_send_fill_fixed(work, item, event, &fixed);
        reviews_send_emit_built(work, &fixed, out);
    }
}
