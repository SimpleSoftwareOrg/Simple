#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/httpdef/httpdef.h"
#include "systems/posting/channels/chan_picture/src/chan_picture_internal.h"

static const char ask_method[] = "GET";
static const char ask_range_name[] = "Range";
static const char ask_range[] = "bytes=0-0";
static const char ask_since_name[] = "If-Modified-Since";

enum { ASK_HEADERS_RANGE_AND_SINCE = 2 };

static bool picture_is_asked(const chan_picture_row *row, const outcall_go *event, const chan_picture_arg *arg) {
    if (row->call == 0 || row->call != event->call || row->index != arg->index) return false;
    return row->ask.said == 0 && memcmp(row->ask.pub_id, arg->pub_id, CHANNELS_ID_BYTES) == 0;
}

static bool picture_path(chan_picture_scratch *room, size_t *bytes) {
    core_buf_t buffer;
    cred_writer writer = {.out = &buffer};
    if (!core_buf_init(&buffer, room->path, sizeof room->path)) return false;
    cred_put_literal(&writer, (core_str_t){room->place.path, room->place.path_bytes});
    *bytes = core_buf_len(&buffer);
    return !core_buf_overflow(&buffer) && writer.depth == 0u && *bytes <= sizeof room->path;
}

static void put_part(unsigned char **place, const void *bytes, size_t length) {
    memcpy(*place, bytes, length);
    *place += length;
}

static outcall_request_headers picture_fixed(const ev_head *head, const outcall_go *event) {
    outcall_request_headers fixed = {.starts = event->starts, .go_seq = head->seq, .start_by_us = event->start_by_us,
                                     .deadline_us = event->deadline_us, .budget_ms = event->budget_ms,
                                     .answer_max = CHAN_PICTURE_ANSWER_MAX, .method_bytes = sizeof ask_method - 1u,
                                     .header_count = ASK_HEADERS_RANGE_AND_SINCE};
    fixed.header_name_bytes_1 = sizeof ask_range_name - 1u;
    fixed.header_value_bytes_1 = sizeof ask_range - 1u;
    fixed.header_name_bytes_2 = sizeof ask_since_name - 1u;
    fixed.header_value_bytes_2 = POSTING_PICTURE_ASK_DATE_BYTES;
    return fixed;
}

static void picture_tail(unsigned char *place, const chan_picture_scratch *room, const outcall_request_headers *fixed,
                         const char date[POSTING_PICTURE_ASK_DATE_BYTES]) {
    put_part(&place, ask_method, fixed->method_bytes);
    put_part(&place, room->place.host.ptr, fixed->host_bytes);
    put_part(&place, room->path, fixed->path_bytes);
    put_part(&place, ask_range_name, fixed->header_name_bytes_1);
    put_part(&place, ask_since_name, fixed->header_name_bytes_2);
    put_part(&place, ask_range, fixed->header_value_bytes_1);
    put_part(&place, date, fixed->header_value_bytes_2);
}

static bool picture_send(chan_picture_scratch *room, outcall_request_headers fixed, int64_t since_utc, ev_out *out) {
    char date[POSTING_PICTURE_ASK_DATE_BYTES];
    size_t path_bytes = 0;
    unsigned char *tail;
    if (!posting_picture_ask_date(since_utc, date) || !picture_path(room, &path_bytes)) return false;
    fixed.host_bytes = core_at_most_u16(room->place.host.len, POSTING_PICTURE_ASK_HOST_MAX);
    fixed.path_bytes = core_at_most_u16(path_bytes, sizeof room->path);
    tail = chan_picture_emit_request(out, &fixed, (uint32_t)fixed.method_bytes + fixed.host_bytes + fixed.path_bytes +
                                     fixed.header_name_bytes_1 + fixed.header_name_bytes_2 + fixed.header_value_bytes_1 +
                                     fixed.header_value_bytes_2);
    if (tail == NULL) return false;
    picture_tail(tail, room, &fixed, date);
    ev_commit(out);
    return true;
}

static bool picture_ask(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    const chan_picture_state *state = chan_picture_read_state(view);
    chan_picture_scratch *room = chan_picture_room(out);
    const chan_picture_row *row;
    chan_picture_arg arg;
    core_str_t address;
    uint8_t count = 0;
    memcpy(&arg, event->arg, sizeof arg);
    if (room == NULL || arg.channel < 1 || arg.channel > CHANNELS_CHANNELS_MAX) return false;
    row = &state->rows[arg.channel - 1];
    if (!picture_is_asked(row, event, &arg)) return false;
    address = chan_picture_address(room, chan_picture_read_content(view), row, &count);
    if (address.len == 0 || !posting_picture_ask_place(address, head->seq, &room->place)) return false;
    return picture_send(room, picture_fixed(head, event), row->since_utc, out);
}

void chan_picture_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    outcall_result refused = {.go_seq = head->seq, .outcome = OUTCALL_OUTCOME_REFUSED};
    if (event->service != CHANNELS_SERVICE_PICTURE || chan_picture_read_state(view) == NULL) return;
    if (picture_ask(view, head, event, out)) return;
    chan_picture_emit_result(out, &refused);
}

static posting_picture_said picture_judge(const outcall_answered *event) {
    if (event->status != 0u) return posting_picture_ask_judge(true, event->status);
    return POSTING_PICTURE_SAID_SILENT;
}

void chan_picture_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out) {
    const chan_picture_state *state = chan_picture_read_state(view);
    outcall_result result = {.go_seq = event->go_seq, .retry_after_s = event->retry_after_s, .http_status = event->status,
                             .outcome = OUTCALL_OUTCOME_OK, .exchanged = event->exchanged};
    uint32_t slot = 0;
    (void)head;
    if (state == NULL || event->go_seq == 0u) return;
    while (slot < CHANNELS_CHANNELS_MAX && state->rows[slot].go_seq != event->go_seq) slot++;
    if (slot == CHANNELS_CHANNELS_MAX) return;
    result.done_arg[0] = core_at_most_u8(picture_judge(event), POSTING_PICTURE_SAID_SILENT);
    if (event->status == HTTP_STATUS_TOO_MANY_REQUESTS) result.outcome = OUTCALL_OUTCOME_LIMITED;
    chan_picture_emit_result(out, &result);
}
