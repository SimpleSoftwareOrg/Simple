#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_status/src/knowhow_status_glue.h"

typedef struct knowhow_status_subject {
    const knowhow_tally_saw *tally;
} knowhow_status_subject;

static void put_count(rows *builder, const char *label, uint64_t count) {
    rows_begin(builder, KNOWHOW_STATUS_SHAPE_LINE);
    rows_literal(builder, label);
    rows_unsigned(builder, KNOWHOW_STATUS_KEY_COUNT, count);
    rows_literal(builder, "\n");
}

static void put_roles(rows *builder, uint64_t count) {
    rows_begin(builder, KNOWHOW_STATUS_SHAPE_LINE);
    rows_literal(builder, "Staff role facts received: ");
    rows_unsigned(builder, KNOWHOW_STATUS_KEY_COUNT, count);
    rows_literal(builder, " (roles are set with labour set_role)\n");
}

static uint64_t sum_of(const knowhow_tally_saw *tally, uint32_t first, uint32_t last) {
    uint64_t total = 0;
    for (uint32_t place = first; place <= last && place < KNOWHOW_TALLY_KINDS; place++) total += tally->saw[place];
    return total;
}

static void fill_status(rows *builder, const void *subject) {
    const knowhow_status_subject *status = subject;
    const knowhow_tally_saw *tally = status->tally;
    rows_begin(builder, KNOWHOW_STATUS_SHAPE_LINE);
    rows_literal(builder, "The know-how base is open: create, update, get, list, search, history, restore, link, check, archive, require and read.\n");
    put_count(builder, "People facts received: ", sum_of(tally, KNOWHOW_TALLY_PEOPLE_ADDED, KNOWHOW_TALLY_PEOPLE_OWNERS_SEEDED));
    put_count(builder, "Calendar facts received: ",
              sum_of(tally, KNOWHOW_TALLY_CALENDAR_EVENT_SET, KNOWHOW_TALLY_CALENDAR_SERIES_REMOVED));
    put_roles(builder, tally->saw[KNOWHOW_TALLY_STAFF_CONTRACTS_ROLE_SET]);
    put_count(builder, "Notification answers received: ",
              sum_of(tally, KNOWHOW_TALLY_NOTIFY_OPENED, KNOWHOW_TALLY_NOTIFY_REJECTED));
    put_count(builder, "Texts stored: ", tally->saw[KNOWHOW_TALLY_BLOB_STORED]);
}

static void fill_broken(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, KNOWHOW_STATUS_SHAPE_LINE);
    rows_literal(builder, "Failed: the know-how status is not available.");
}

static bool asked_holds(const call_request *call, const ev_view *view) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail == NULL && tail_bytes > 0) return false;
    if (call->ticket.tool != KNOWHOW_TOOL_STATUS || call->ticket.reserved != 0u || tail_bytes != call->args_bytes) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

static bool answered_elsewhere(uint16_t tool) {
    return tool != KNOWHOW_TOOL_STATUS && tool < KNOWHOW_TOOLS;
}

void knowhow_status_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    if (answered_elsewhere(event->ticket.tool)) return;
    knowhow_status_subject subject = {.tally = knowhow_status_read_tally(view)};
    bool usable = subject.tally != NULL && asked_holds(event, view);
    rows_reply reply = {.fill = usable ? fill_status : fill_broken, .subject = &subject, .is_error = usable ? 0 : 1};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, event->ticket.conn, &fixed);
    unsigned char *tail = knowhow_status_emit_call_reply(out, &fixed, bytes);
    (void)head;
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, tail, bytes);
    ev_commit(out);
}
