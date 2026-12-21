#include <string.h>

#include "systems/inbox/sources/telegram_in/src/telegram_in_internal.h"

static const char request_method[] = "POST";
static const char request_host[] = "api.telegram.org";
static const char request_type[] = "application/json";

static bool build_path(telegram_in_request_work *work) {
    memset(&work->writer, 0, sizeof work->writer);
    if (!core_buf_init(&work->path, work->path_room, sizeof work->path_room)) return false;
    work->writer.out = &work->path;
    cred_put_literal(&work->writer, core_str_from_cstr("/bot"));
    cred_put_name(&work->writer, CRED_SECRET, core_str_from_cstr("TELEGRAM_BOT_TOKEN"));
    cred_put_literal(&work->writer, core_str_from_cstr("/getUpdates"));
    return !core_buf_overflow(&work->path) && work->writer.depth == 0;
}

static bool build_body(telegram_in_request_work *work, const telegram_in_arg *arg) {
    core_buf_t json;
    if (!core_buf_init(&json, (char *)work->tail_room, TELEGRAM_IN_REQUEST_BODY_BYTES)) return false;
    core_buf_put_str(&json, core_str_from_cstr("{\"offset\":"));
    core_buf_put_u64(&json, (uint64_t)arg->offset);
    core_buf_put_str(&json, core_str_from_cstr(",\"limit\":"));
    core_buf_put_u64(&json, arg->limit);
    core_buf_put_str(&json, core_str_from_cstr(",\"timeout\":"));
    core_buf_put_u64(&json, arg->timeout_s);
    core_buf_put_str(&json, core_str_from_cstr(",\"allowed_updates\":[\"message\",\"channel_post\"]}"));
    if (core_buf_overflow(&json)) return false;
    memset(&work->writer, 0, sizeof work->writer);
    if (!core_buf_init(&work->body, work->body_room, sizeof work->body_room)) return false;
    work->writer.out = &work->body;
    cred_put_literal(&work->writer, core_buf_str(&json));
    return !core_buf_overflow(&work->body) && work->writer.depth == 0;
}

static bool valid_arg(const outcall_go *event, telegram_in_arg *out_arg) {
    if (event->service != SOURCES_SERVICE_TELEGRAM || event->operation != SOURCES_OP_GET_UPDATES) return false;
    memcpy(out_arg, event->arg, sizeof *out_arg);
    if (!telegram_in_all_zero(out_arg->reserved, sizeof out_arg->reserved)) return false;
    if (out_arg->offset < 0 || out_arg->limit < SOURCES_LIMIT_MIN || out_arg->limit > SOURCES_LIMIT_MAX) return false;
    return out_arg->timeout_s <= SOURCES_TIMEOUT_MAX_S;
}

static unsigned char *put_bytes(unsigned char *place, const void *bytes, size_t len) {
    if (len > 0) memcpy(place, bytes, len);
    return place + len;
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

static void fill_fixed(const telegram_in_request_work *work, const ev_head *head,
                       const outcall_go *event, outcall_request *fixed) {
    memset(fixed, 0, sizeof *fixed);
    fixed->starts = event->starts;
    fixed->go_seq = head->seq;
    fixed->start_by_us = event->start_by_us;
    fixed->deadline_us = event->deadline_us;
    fixed->budget_ms = event->budget_ms <= OUTCALL_BUDGET_MAX_MS ? event->budget_ms : (uint32_t)OUTCALL_BUDGET_MAX_MS;
    fixed->answer_max = OUTCALL_ANSWER_MAX;
    fixed->method_bytes = u16_of_size(sizeof request_method - 1);
    fixed->host_bytes = u16_of_size(sizeof request_host - 1);
    fixed->path_bytes = u16_of_size(core_buf_len(&work->path));
    fixed->type_bytes = u16_of_size(sizeof request_type - 1);
    fixed->body_bytes = u32_of_size(core_buf_len(&work->body));
    fixed->to_blob = 1;
}

static void fill_tail(const telegram_in_request_work *work, unsigned char *tail) {
    unsigned char *place = put_bytes(tail, request_method, sizeof request_method - 1);
    place = put_bytes(place, request_host, sizeof request_host - 1);
    place = put_bytes(place, work->path_room, core_buf_len(&work->path));
    place = put_bytes(place, request_type, sizeof request_type - 1);
    (void)put_bytes(place, work->body_room, core_buf_len(&work->body));
}

void telegram_in_on_outcall_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    uint32_t room_bytes = 0;
    telegram_in_request_work *work = ev_scratch(out, &room_bytes);
    telegram_in_arg arg;
    outcall_request fixed;
    unsigned char *tail;
    (void)view;
    if (head == NULL || event == NULL || work == NULL || room_bytes < sizeof *work) return;
    if (!valid_arg(event, &arg) || !build_path(work) || !build_body(work, &arg)) return;
    fill_fixed(work, head, event, &fixed);
    uint32_t tail_len = (uint32_t)(fixed.method_bytes + fixed.host_bytes + fixed.path_bytes +
                                   fixed.type_bytes + fixed.body_bytes);
    if (tail_len > sizeof work->tail_room) return;
    fill_tail(work, work->tail_room);
    tail = telegram_in_emit_request(out, &fixed, tail_len);
    if (tail == NULL) return;
    memcpy(tail, work->tail_room, tail_len);
    ev_commit(out);
}
