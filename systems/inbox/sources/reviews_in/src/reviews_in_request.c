#include <string.h>

#include "systems/inbox/sources/reviews_in/src/reviews_in_internal.h"

static const char method_get[] = "GET";
static const char host_api[] = "mybusiness.googleapis.com";

static core_str_t view_cstr(const char *text) {
    return core_str_from_cstr(text);
}

static bool valid_arg(const outcall_go *event, reviews_in_arg *out_arg) {
    if (event->service != SOURCES_SERVICE_REVIEWS) return false;
    memcpy(out_arg, event->arg, sizeof *out_arg);
    if (!reviews_in_all_zero(out_arg->reserved, sizeof out_arg->reserved)) return false;
    if (event->operation == SOURCES_OP_REFRESH_TOKEN) return out_arg->page_index == 0;
    if (event->operation != SOURCES_OP_LIST_REVIEWS) return false;
    return out_arg->page_index >= 1 && out_arg->page_index <= SOURCES_REVIEWS_PAGES_MAX;
}

static bool init_writer(cred_writer *writer, core_buf_t *buf, char *room, size_t cap) {
    memset(writer, 0, sizeof *writer);
    if (!core_buf_init(buf, room, cap)) return false;
    writer->out = buf;
    return true;
}

static bool append_page_token(const reviews_in_poll *poll, reviews_in_request_work *work) {
    if (poll->page_token_bytes == 0 || poll->page_token_bytes > SOURCES_REVIEWS_TOKEN_BYTES_MAX) return false;
    cred_put_literal(&work->writer, view_cstr("&pageToken="));
    cred_put_literal(&work->writer, (core_str_t){poll->page_token, poll->page_token_bytes});
    return true;
}

static bool build_list_path(const reviews_in_poll *poll, reviews_in_request_work *work, uint8_t page_index) {
    reviews_shared_target target;
    if (!init_writer(&work->writer, &work->path, work->path_room, sizeof work->path_room)) return false;
    if (!reviews_in_target(poll, &target) || !reviews_shared_put_target(&work->writer, target)) return false;
    cred_put_literal(&work->writer, view_cstr("/reviews?pageSize=50&orderBy=updateTime%20desc"));
    if (page_index > 1 && !append_page_token(poll, work)) return false;
    return !core_buf_overflow(&work->path) && work->writer.depth == 0;
}

static bool build_list_auth(reviews_in_request_work *work) {
    if (!init_writer(&work->writer, &work->auth, work->auth_room, sizeof work->auth_room)) return false;
    cred_open(&work->writer, CRED_GROUP, 0);
    cred_put_literal(&work->writer, view_cstr("Bearer "));
    cred_put_name(&work->writer, CRED_TAKEN, view_cstr("access_token"));
    cred_close(&work->writer);
    return !core_buf_overflow(&work->auth) && work->writer.depth == 0;
}

static uint16_t u16_of_size(size_t value) {
    uint16_t out = 0;
    if (value > UINT16_MAX) return 0U;
    memcpy(&out, &value, sizeof out);
    return out;
}

static unsigned char *put_bytes(unsigned char *place, const void *bytes, size_t len) {
    if (len > 0) memcpy(place, bytes, len);
    return place + len;
}

static void fill_fixed(const reviews_in_request_work *work, const ev_head *head,
                       const outcall_go *event, outcall_request *fixed) {
    memset(fixed, 0, sizeof *fixed);
    fixed->starts = event->starts;
    fixed->go_seq = head->seq;
    fixed->start_by_us = event->start_by_us;
    fixed->deadline_us = event->deadline_us;
    fixed->budget_ms = event->budget_ms <= OUTCALL_BUDGET_MAX_MS ? event->budget_ms : OUTCALL_BUDGET_MAX_MS;
    fixed->answer_max = OUTCALL_ANSWER_MAX;
    fixed->method_bytes = u16_of_size(sizeof method_get - 1);
    fixed->host_bytes = u16_of_size(sizeof host_api - 1);
    fixed->path_bytes = u16_of_size(core_buf_len(&work->path));
    fixed->auth_bytes = u16_of_size(core_buf_len(&work->auth));
    fixed->to_blob = 1U;
}

static void fill_tail(const reviews_in_request_work *work, const outcall_request *fixed, unsigned char *tail) {
    unsigned char *place = put_bytes(tail, method_get, fixed->method_bytes);
    place = put_bytes(place, host_api, fixed->host_bytes);
    place = put_bytes(place, work->path_room, fixed->path_bytes);
    (void)put_bytes(place, work->auth_room, fixed->auth_bytes);
}

static void emit_token_request(const ev_head *head, const outcall_go *event, reviews_shared_token *token,
                               ev_out *out) {
    unsigned char *tail;
    if (!reviews_shared_token_build(event, head->seq, token)) return;
    tail = reviews_in_emit_request(out, &token->fixed, token->tail_bytes);
    if (tail == NULL) return;
    memcpy(tail, token->tail, token->tail_bytes);
    ev_commit(out);
}

static void emit_list_request(const reviews_in_poll *poll, const ev_head *head, const outcall_go *event,
                              ev_out *out) {
    uint32_t room_bytes = 0;
    reviews_in_request_work *work = ev_scratch(out, &room_bytes);
    reviews_in_arg arg;
    outcall_request fixed;
    unsigned char *tail;
    memcpy(&arg, event->arg, sizeof arg);
    if (!build_list_path(poll, work, arg.page_index) || !build_list_auth(work)) return;
    fill_fixed(work, head, event, &fixed);
    tail = reviews_in_emit_request(out, &fixed, (uint32_t)fixed.method_bytes + fixed.host_bytes +
                                                    fixed.path_bytes + fixed.auth_bytes);
    if (tail == NULL) return;
    fill_tail(work, &fixed, tail);
    ev_commit(out);
}

void reviews_in_on_outcall_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    const reviews_in_poll *poll = reviews_in_read_poll(view);
    uint32_t room_bytes = 0;
    reviews_in_request_work *work = ev_scratch(out, &room_bytes);
    reviews_in_arg arg;
    if (poll == NULL || head == NULL || event == NULL || work == NULL || room_bytes < sizeof *work) return;
    if (!valid_arg(event, &arg)) return;
    if (event->operation == SOURCES_OP_REFRESH_TOKEN) emit_token_request(head, event, &work->token, out);
    else emit_list_request(poll, head, event, out);
}
