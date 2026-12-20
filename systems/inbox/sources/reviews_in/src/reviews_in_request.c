#include <string.h>

#include "systems/inbox/sources/reviews_in/src/reviews_in_internal.h"

static const char method_get[] = "GET";
static const char method_post[] = "POST";
static const char host_api[] = "mybusiness.googleapis.com";
static const char host_token[] = "oauth2.googleapis.com";
static const char type_form[] = "application/x-www-form-urlencoded";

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
    if (!init_writer(&work->writer, &work->path, work->path_room, sizeof work->path_room)) return false;
    cred_put_literal(&work->writer, view_cstr("/v4/accounts/"));
    cred_put_name(&work->writer, CRED_IDENTITY, view_cstr("GMB_ACCOUNT_ID"));
    cred_put_literal(&work->writer, view_cstr("/locations/"));
    cred_put_name(&work->writer, CRED_IDENTITY, view_cstr("GMB_LOCATION_ID"));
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

static bool build_refresh_body(reviews_in_request_work *work) {
    if (!init_writer(&work->writer, &work->body, work->body_room, sizeof work->body_room)) return false;
    cred_put_literal(&work->writer, view_cstr("grant_type=refresh_token&client_id="));
    cred_open(&work->writer, CRED_PERCENT, 0);
    cred_put_name(&work->writer, CRED_SECRET, view_cstr("GMB_CLIENT_ID"));
    cred_close(&work->writer);
    cred_put_literal(&work->writer, view_cstr("&client_secret="));
    cred_open(&work->writer, CRED_PERCENT, 0);
    cred_put_name(&work->writer, CRED_SECRET, view_cstr("GMB_CLIENT_SECRET"));
    cred_close(&work->writer);
    cred_put_literal(&work->writer, view_cstr("&refresh_token="));
    cred_open(&work->writer, CRED_PERCENT, 0);
    cred_put_name(&work->writer, CRED_SECRET, view_cstr("GMB_REFRESH_TOKEN"));
    cred_close(&work->writer);
    return !core_buf_overflow(&work->body) && work->writer.depth == 0;
}

static bool build_refresh_parts(reviews_in_request_work *work) {
    if (!init_writer(&work->writer, &work->path, work->path_room, sizeof work->path_room)) return false;
    cred_put_literal(&work->writer, view_cstr("/token"));
    if (core_buf_overflow(&work->path) || work->writer.depth != 0) return false;
    if (!init_writer(&work->writer, &work->capture, work->capture_room, sizeof work->capture_room)) return false;
    cred_put_name(&work->writer, CRED_TAKEN, view_cstr("access_token"));
    cred_put_plain(&work->writer, CRED_PLAIN_NUMBER, REVIEWS_IN_TOKEN_LIFE_MAX_S, view_cstr("expires_in"));
    cred_put_plain(&work->writer, CRED_PLAIN_TEXT, REVIEWS_IN_ERROR_TEXT_MAX, view_cstr("error"));
    if (core_buf_overflow(&work->capture) || work->writer.depth != 0) return false;
    return build_refresh_body(work);
}

static uint16_t u16_of_size(size_t value) {
    uint16_t out = 0;
    if (value > UINT16_MAX) return 0U;
    memcpy(&out, &value, sizeof out);
    return out;
}

static uint32_t u32_of_size(size_t value) {
    uint32_t out = 0;
    if (value > UINT32_MAX) return 0U;
    memcpy(&out, &value, sizeof out);
    return out;
}

static unsigned char *put_bytes(unsigned char *place, const void *bytes, size_t len) {
    if (len > 0) memcpy(place, bytes, len);
    return place + len;
}

static void fill_fixed(const reviews_in_request_work *work, const ev_head *head,
                       const outcall_go *event, outcall_request *fixed) {
    bool is_refresh = event->operation == SOURCES_OP_REFRESH_TOKEN;
    memset(fixed, 0, sizeof *fixed);
    fixed->starts = event->starts;
    fixed->go_seq = head->seq;
    fixed->start_by_us = event->start_by_us;
    fixed->deadline_us = event->deadline_us;
    fixed->budget_ms = event->budget_ms <= OUTCALL_BUDGET_MAX_MS ? event->budget_ms : OUTCALL_BUDGET_MAX_MS;
    fixed->answer_max = OUTCALL_ANSWER_MAX;
    fixed->method_bytes = u16_of_size(is_refresh ? sizeof method_post - 1 : sizeof method_get - 1);
    fixed->host_bytes = u16_of_size(is_refresh ? sizeof host_token - 1 : sizeof host_api - 1);
    fixed->path_bytes = u16_of_size(core_buf_len(&work->path));
    fixed->type_bytes = is_refresh ? u16_of_size(sizeof type_form - 1) : 0U;
    fixed->auth_bytes = is_refresh ? 0U : u16_of_size(core_buf_len(&work->auth));
    fixed->capture_bytes = is_refresh ? u16_of_size(core_buf_len(&work->capture)) : 0U;
    fixed->body_bytes = is_refresh ? u32_of_size(core_buf_len(&work->body)) : 0U;
    fixed->to_blob = is_refresh ? 0U : 1U;
}

static uint32_t total_tail(const outcall_request *fixed) {
    uint64_t sum = (uint64_t)fixed->method_bytes + fixed->host_bytes + fixed->path_bytes +
                   fixed->type_bytes + fixed->auth_bytes + fixed->capture_bytes + fixed->body_bytes;
    uint32_t narrowed = 0;
    if (sum > REVIEWS_IN_TAIL_BYTES) return 0U;
    memcpy(&narrowed, &sum, sizeof narrowed);
    return narrowed;
}

static void fill_tail(const reviews_in_request_work *work, const outcall_request *fixed, unsigned char *tail) {
    bool is_refresh = fixed->capture_bytes > 0;
    unsigned char *place = put_bytes(tail, is_refresh ? method_post : method_get, fixed->method_bytes);
    place = put_bytes(place, is_refresh ? host_token : host_api, fixed->host_bytes);
    place = put_bytes(place, work->path_room, fixed->path_bytes);
    place = put_bytes(place, type_form, fixed->type_bytes);
    place = put_bytes(place, work->auth_room, fixed->auth_bytes);
    place = put_bytes(place, work->capture_room, fixed->capture_bytes);
    (void)put_bytes(place, work->body_room, fixed->body_bytes);
}

static bool prepare_work(const reviews_in_poll *poll, const outcall_go *event, reviews_in_request_work *work) {
    reviews_in_arg arg;
    if (!valid_arg(event, &arg)) return false;
    memset(&work->auth, 0, sizeof work->auth);
    memset(&work->body, 0, sizeof work->body);
    memset(&work->capture, 0, sizeof work->capture);
    if (event->operation == SOURCES_OP_REFRESH_TOKEN) return build_refresh_parts(work);
    if (!build_list_path(poll, work, arg.page_index)) return false;
    return build_list_auth(work);
}

void reviews_in_on_outcall_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    const reviews_in_poll *poll = reviews_in_read_poll(view);
    uint32_t room_bytes = 0;
    reviews_in_request_work *work = ev_scratch(out, &room_bytes);
    outcall_request fixed;
    unsigned char *tail;
    if (poll == NULL || head == NULL || event == NULL || work == NULL || room_bytes < sizeof *work) return;
    if (!prepare_work(poll, event, work)) return;
    fill_fixed(work, head, event, &fixed);
    uint32_t tail_len = total_tail(&fixed);
    if (tail_len == 0U || tail_len > sizeof work->tail_room) return;
    fill_tail(work, &fixed, work->tail_room);
    tail = reviews_in_emit_request(out, &fixed, tail_len);
    if (tail == NULL) return;
    memcpy(tail, work->tail_room, tail_len);
    ev_commit(out);
}
