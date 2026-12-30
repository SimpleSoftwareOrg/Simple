#include <stddef.h>
#include <string.h>

#include "systems/trade/supply/supply_report/src/supply_report_glue.h"

static void supply_report_thunk_call_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    supply_report_on_call_asked(view, head, &event, out);
}

static const ev_emit supply_report_call_asked_emits[] = {
    {.kind = SUPPLY_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler supply_report_handlers[] = {
    {.kind = SUPPLY_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry, .handle = supply_report_thunk_call_asked,
     .emits = supply_report_call_asked_emits,
     .emit_count = sizeof supply_report_call_asked_emits / sizeof supply_report_call_asked_emits[0]},
};

static const ev_read supply_report_reads[] = {
    {.selector = "supply.book", .bytes = sizeof(supply_book)},
    {.selector = "supply.staff", .bytes = sizeof(supply_staff_book)},
    {.selector = "supply.nights", .bytes = sizeof(supply_nights_book)},
};

const ev_module supply_report_module = {
    .name = "supply.report",
    .handlers = supply_report_handlers,
    .handler_count = sizeof supply_report_handlers / sizeof supply_report_handlers[0],
    .reads = supply_report_reads,
    .read_count = sizeof supply_report_reads / sizeof supply_report_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(supply_report_scratch),
};

unsigned char *supply_report_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, SUPPLY_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

const supply_book *supply_report_read_supply(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(supply_book));
}

const supply_staff_book *supply_report_read_staff(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(supply_staff_book));
}

const supply_nights_book *supply_report_read_nights(const ev_view *view) {
    enum { row = 2 };
    return ev_view_state(view, row, sizeof(supply_nights_book));
}
