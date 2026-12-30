#include <string.h>

#include "lib/base/core/units.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/posting/channels/notice_send/src/notice_send_internal.h"

static const char SEND_METHOD[] = "POST";
static const char SEND_HOST[] = "api.telegram.org";
static const char SEND_TYPE[] = "application/json";

void notice_send_on_notice_wanted(const ev_view *view, const ev_head *head, const editorial_notice_wanted *event, ev_out *out) {
    const notice_send_state *state = notice_send_read_notice_send(view);
    (void)head;
    (void)event;
    if (state == NULL) return;
    clockwake_after_step(out, CHANNELS_CLOCK_WAKE, (clockwake_need){.seconds = 1u}, state->wake_s);
}

void notice_send_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const notice_send_state *state = notice_send_read_notice_send(view);
    channels_notice_ended refused = {.result = CHANNELS_NOTICE_NOT_SENT, .why = CHANNELS_NOTICE_WHY_OFF};
    outcall_want want = {.service = CHANNELS_SERVICE_NOTICE, .operation = CHANNELS_OP_NOTICE,
                         .budget_ms = NOTICE_SEND_BUDGET_MS, .attempts_max = 1u};
    notice_send_arg arg = {0};
    (void)head;
    (void)event;
    if (state == NULL || state->is_waiting == 0u) return;
    if (state->enabled == 0u || !notice_send_chat_valid(state->chat_id)) {
        refused.number = state->number;
        notice_send_emit_notice_ended(out, &refused);
        return;
    }
    arg = (notice_send_arg){.chat_id = state->chat_id, .number = state->number};
    want.call = state->number;
    memcpy(want.arg, &arg, sizeof want.arg);
    notice_send_emit_outcall_want(out, &want);
}

static uint8_t why_not(const notice_send_state *state, const ev_head *head, const outcall_go *event) {
    notice_send_arg arg;
    memcpy(&arg, event->arg, sizeof arg);
    if (event->operation != CHANNELS_OP_NOTICE || arg.number != state->number || arg.number != event->call) {
        return CHANNELS_NOTICE_WHY_REFUSED;
    }
    if (state->enabled == 0u || state->is_out == 0u || arg.chat_id != state->chat_id || !notice_send_chat_valid(arg.chat_id)) {
        return CHANNELS_NOTICE_WHY_OFF;
    }
    if (head->time_us < state->wanted_us || head->time_us - state->wanted_us > (int64_t)NOTICE_SEND_LATE_S * CORE_MICROS_PER_SECOND) {
        return CHANNELS_NOTICE_WHY_LATE;
    }
    return CHANNELS_NOTICE_WHY_NONE;
}

static void refuse(ev_out *out, const ev_head *head, uint8_t why) {
    const notice_send_verdict verdict = {.result = CHANNELS_NOTICE_NOT_SENT, .why = why};
    outcall_result result = {.go_seq = head->seq, .outcome = OUTCALL_OUTCOME_REFUSED};
    memcpy(result.done_arg, &verdict, sizeof verdict);
    notice_send_emit_outcall_result(out, &result);
}

static unsigned char *put_bytes(unsigned char *place, const void *bytes, size_t len) {
    memcpy(place, bytes, len);
    return place + len;
}

static void send_page(ev_out *out, const outcall_request *fixed, const notice_send_page *page) {
    uint32_t bytes = (uint32_t)fixed->method_bytes + fixed->host_bytes + fixed->path_bytes + fixed->type_bytes + fixed->body_bytes;
    unsigned char *place = notice_send_emit_outcall_request(out, fixed, bytes);
    if (place == NULL) return;
    place = put_bytes(place, SEND_METHOD, fixed->method_bytes);
    place = put_bytes(place, SEND_HOST, fixed->host_bytes);
    place = put_bytes(place, page->path, fixed->path_bytes);
    place = put_bytes(place, SEND_TYPE, fixed->type_bytes);
    (void)put_bytes(place, page->wire, fixed->body_bytes);
    ev_commit(out);
}

static outcall_request request_of(const ev_head *head, const outcall_go *event, const notice_send_page *page) {
    return (outcall_request){.starts = event->starts, .go_seq = head->seq, .start_by_us = event->start_by_us,
                             .deadline_us = event->deadline_us, .budget_ms = event->budget_ms, .answer_max = NOTICE_SEND_ANSWER_MAX,
                             .method_bytes = sizeof SEND_METHOD - 1u, .host_bytes = sizeof SEND_HOST - 1u,
                             .path_bytes = page->path_bytes, .type_bytes = sizeof SEND_TYPE - 1u, .body_bytes = page->wire_bytes};
}

void notice_send_on_outcall_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    const notice_send_state *state = notice_send_read_notice_send(view);
    uint32_t bytes = 0u;
    notice_send_scratch *room = ev_scratch(out, &bytes);
    notice_send_letter letter;
    outcall_request fixed;
    uint8_t why;
    if (event->service != CHANNELS_SERVICE_NOTICE || state == NULL || room == NULL || bytes < sizeof *room) return;
    letter = (notice_send_letter){.chat_id = state->chat_id, .text = {.ptr = state->text, .len = state->text_bytes}};
    why = why_not(state, head, event);
    if (why == CHANNELS_NOTICE_WHY_NONE && !notice_send_write(&letter, &room->page)) why = CHANNELS_NOTICE_WHY_TEXT;
    if (why != CHANNELS_NOTICE_WHY_NONE) {
        refuse(out, head, why);
        return;
    }
    fixed = request_of(head, event, &room->page);
    send_page(out, &fixed, &room->page);
}

static core_str_t body_of(const ev_view *view, const outcall_answered *event) {
    uint32_t bytes = 0u;
    const unsigned char *tail = ev_view_tail(view, &bytes);
    if (tail == NULL || event->in_blob != 0u || event->body_bytes > bytes) return (core_str_t){NULL, 0u};
    return (core_str_t){.ptr = (const char *)tail + (bytes - event->body_bytes), .len = event->body_bytes};
}

static uint8_t outcome_of(const notice_send_verdict *verdict) {
    if (verdict->result == CHANNELS_NOTICE_ARRIVED) return OUTCALL_OUTCOME_OK;
    if (verdict->why == CHANNELS_NOTICE_WHY_TOO_MANY) return OUTCALL_OUTCOME_LIMITED;
    return verdict->result == CHANNELS_NOTICE_NOT_SENT ? OUTCALL_OUTCOME_REFUSED : OUTCALL_OUTCOME_BAD_ANSWER;
}

void notice_send_on_outcall_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out) {
    const notice_send_state *state = notice_send_read_notice_send(view);
    uint32_t bytes = 0u;
    notice_send_scratch *room = ev_scratch(out, &bytes);
    outcall_result result = {.go_seq = event->go_seq, .retry_after_s = event->retry_after_s, .http_status = event->status,
                             .exchanged = 1u};
    notice_send_answer answer = {.event = event};
    notice_send_verdict verdict;
    (void)head;
    if (state == NULL || state->go_seq == 0u || state->go_seq != event->go_seq || room == NULL || bytes < sizeof *room) return;
    answer.body = body_of(view, event);
    answer.chat_id = state->go_chat_id;
    verdict = notice_send_judge(&answer, room->arena, sizeof room->arena);
    result.outcome = outcome_of(&verdict);
    memcpy(result.done_arg, &verdict, sizeof verdict);
    notice_send_emit_outcall_result(out, &result);
}

static bool ends_all(const notice_send_state *state, const channels_notice_ended *ended) {
    if (state->enabled == 0u || state->is_out == 0u || ended->number != state->number) return false;
    if (ended->why == CHANNELS_NOTICE_WHY_KEY_WAITS) return false;
    if (state->is_first != 0u) return ended->result != CHANNELS_NOTICE_ARRIVED;
    return ended->why == CHANNELS_NOTICE_WHY_OTHER_CHAT || ended->why == CHANNELS_NOTICE_WHY_NOT_A_GROUP ||
           ended->why == CHANNELS_NOTICE_WHY_MOVED || ended->why == CHANNELS_NOTICE_WHY_NO_KEY;
}

void notice_send_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    const notice_send_state *state = notice_send_read_notice_send(view);
    channels_notice_ended ended;
    (void)head;
    if (event->service != CHANNELS_SERVICE_NOTICE || event->operation != CHANNELS_OP_NOTICE || state == NULL) return;
    ended = notice_send_ended_of(event);
    ended.stopped = ends_all(state, &ended) ? 1u : 0u;
    notice_send_emit_notice_ended(out, &ended);
}
