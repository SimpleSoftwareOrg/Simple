#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/press/src/press_glue.h"

static bool press_answer_row(ev_out *out, const uint8_t number[PRESS_NUMBER_BYTES], uint64_t conn, uint8_t outcome) {
    press_answered answer;
    memset(&answer, 0, sizeof answer);
    memcpy(answer.number, number, PRESS_NUMBER_BYTES);
    answer.conn = conn;
    answer.outcome = outcome;
    return press_emit_answered(out, &answer);
}

static uint16_t press_request_slot(uint16_t system) {
    static const uint16_t slots[CALL_SYSTEM_MAX] = {4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19};
    if (system < 1u || system > CALL_SYSTEM_MAX) return EV_NO_KIND;
    return slots[system - 1u];
}

static void press_emit_call(const ev_view *view, const press_asked *event, const press_rule *rule, ev_out *out) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    call_request request;
    unsigned char *payload;
    uint16_t slot = press_request_slot(rule->address.system);
    memset(&request, 0, sizeof request);
    request.ticket = (call_ticket){event->conn, event->person, rule->tool, CALL_CALLER_PERSON, 0u};
    request.starts = event->starts;
    request.address = rule->address;
    request.args_bytes = event->args_bytes;
    payload = press_emit_slot(out, view, slot, CALL_REQUEST_BYTES + event->args_bytes);
    if (payload == NULL) return;
    memcpy(payload, &request, sizeof request);
    if (event->args_bytes > 0u && tail != NULL) memcpy(payload + sizeof request, tail, event->args_bytes);
    ev_commit(out);
}

static bool press_rule_allows(const ev_view *view, const press_asked *event, const press_rule *rule) {
    if (rule == NULL) return false;
    if (event->kind == PRESS_KIND_AT_ONCE && rule->at_once == 0u) return false;
    if (rule->address.system < 1u || rule->address.system > CALL_SYSTEM_MAX) return false;
    return ev_view_kind(view, press_request_slot(rule->address.system)) != EV_NO_KIND;
}

static bool press_accepts(const ev_view *view, const press_book *book, const press_asked *event) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    return press_asked_sound(event, tail, tail_bytes) && press_has_room(book) && !press_taken(book, event);
}

static bool press_decide(const ev_view *view, const press_book *book, const press_asked *event, ev_out *out) {
    const press_settings *settings = press_read_settings(view);
    const press_rule *rule;
    if (settings == NULL || !press_accepts(view, book, event)) return false;
    rule = press_find_rule(settings, event->family, event->action);
    if (press_rule_allows(view, event, rule)) {
        press_emit_call(view, event, rule, out);
        return true;
    }
    (void)press_answer_row(out, event->number, event->conn, PRESS_OUTCOME_REFUSED);
    return false;
}

void press_on_asked(const ev_view *view, const ev_head *head, const press_asked *event, ev_out *out) {
    const press_book *book = press_read_book(view);
    clockwake_need need;
    if (book == NULL || !press_book_configured(book)) return;
    need = press_decide(view, book, event, out) ? press_need_opened(book, head->time_us) : press_need(book, head->time_us);
    (void)clockwake_after_step(out, PRESS_SLOT_WAKE, need, book->wake_s);
}

static uint32_t press_settle(const press_book *book, const call_reply *event, ev_out *out) {
    uint32_t slot = press_find_conn(book, event->conn);
    uint8_t outcome = event->is_error == 0u ? PRESS_OUTCOME_DONE : PRESS_OUTCOME_REFUSED;
    if (event->is_error > 1u || slot >= book->book_cap || book->rows[slot].outcome != 0u) return PRESS_BOOK_MAX;
    (void)press_answer_row(out, book->rows[slot].number, book->rows[slot].conn, outcome);
    return slot;
}

void press_on_reply(const ev_view *view, const ev_head *head, const call_reply *event, ev_out *out) {
    const press_book *book = press_read_book(view);
    uint32_t settled;
    if (book == NULL || !press_book_configured(book)) return;
    settled = press_settle(book, event, out);
    (void)clockwake_after_step(out, PRESS_SLOT_WAKE, press_need_settled(book, settled, head->time_us), book->wake_s);
}

void press_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const press_book *book = press_read_book(view);
    if (book == NULL || !press_book_configured(book)) return;
    for (uint32_t index = 0; index < book->book_cap; index++) {
        const press_row *row = &book->rows[index];
        if (!press_row_over(book, row, head->time_us)) continue;
        if (!press_answer_row(out, row->number, row->conn, PRESS_OUTCOME_NOT_KNOWN)) return;
    }
    (void)clockwake_after_tick(out, PRESS_SLOT_WAKE, press_need_ticked(book, head->time_us), event);
}

void press_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const press_book *book = press_read_book(view);
    uint32_t emitted = 0;
    (void)head;
    (void)event;
    if (book == NULL || !press_book_configured(book)) return;
    for (uint32_t index = 0; index < book->book_cap && emitted < PRESS_OPEN_MAX; index++) {
        const press_row *row = &book->rows[index];
        if (row->born == 0u || row->outcome != 0u) continue;
        if (!press_answer_row(out, row->number, row->conn, PRESS_OUTCOME_NOT_KNOWN)) return;
        emitted++;
    }
}
