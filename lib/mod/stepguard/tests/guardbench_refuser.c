#include "lib/mod/stepguard/tests/guardbench_refuser.h"

#include <stdlib.h>
#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"

static bool ticks_are_refused;

void guardbench_refuse_ticks(bool refuse) {
    ticks_are_refused = refuse;
}

static const ev_field ask_fields[] = {{.name = "act", .scalar = EV_U64, .count = 1}};

const ev_entry guardbench_ask_entries[GUARDBENCH_ASKS] = {
    {.name = "till.ask_a", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(guardbench_ask),
     .fields = ask_fields, .field_count = 1},
    {.name = "till.ask_b", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(guardbench_ask),
     .fields = ask_fields, .field_count = 1},
    {.name = "till.ask_c", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(guardbench_ask),
     .fields = ask_fields, .field_count = 1},
    {.name = "till.ask_d", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(guardbench_ask),
     .fields = ask_fields, .field_count = 1},
    {.name = "till.ask_e", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(guardbench_ask),
     .fields = ask_fields, .field_count = 1},
    {.name = "till.ask_f", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(guardbench_ask),
     .fields = ask_fields, .field_count = 1},
    {.name = "till.ask_g", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(guardbench_ask),
     .fields = ask_fields, .field_count = 1},
    {.name = "till.ask_h", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(guardbench_ask),
     .fields = ask_fields, .field_count = 1},
    {.name = "till.ask_i", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(guardbench_ask),
     .fields = ask_fields, .field_count = 1},
    {.name = "till.ask_j", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(guardbench_ask),
     .fields = ask_fields, .field_count = 1},
};

static void on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    guardbench_ask ask;
    (void)view;
    (void)head;
    memcpy(&ask, payload, sizeof ask);
    if (ask.act == GUARDBENCH_UNDECLARED && ev_reserve(out, GUARDBENCH_WAKE, CLOCK_WAKE_BYTES) != NULL) abort();
    if (ask.act == GUARDBENCH_UNRESERVED) ev_commit(out);
}

static void on_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (ticks_are_refused) ev_commit(out);
}

static const ev_handler refuser_handlers[] = {
    {.kind = GUARDBENCH_ASK + 0, .least = sizeof(guardbench_ask), .entry = &guardbench_ask_entries[0], .handle = on_ask},
    {.kind = GUARDBENCH_ASK + 1, .least = sizeof(guardbench_ask), .entry = &guardbench_ask_entries[1], .handle = on_ask},
    {.kind = GUARDBENCH_ASK + 2, .least = sizeof(guardbench_ask), .entry = &guardbench_ask_entries[2], .handle = on_ask},
    {.kind = GUARDBENCH_ASK + 3, .least = sizeof(guardbench_ask), .entry = &guardbench_ask_entries[3], .handle = on_ask},
    {.kind = GUARDBENCH_ASK + 4, .least = sizeof(guardbench_ask), .entry = &guardbench_ask_entries[4], .handle = on_ask},
    {.kind = GUARDBENCH_ASK + 5, .least = sizeof(guardbench_ask), .entry = &guardbench_ask_entries[5], .handle = on_ask},
    {.kind = GUARDBENCH_ASK + 6, .least = sizeof(guardbench_ask), .entry = &guardbench_ask_entries[6], .handle = on_ask},
    {.kind = GUARDBENCH_ASK + 7, .least = sizeof(guardbench_ask), .entry = &guardbench_ask_entries[7], .handle = on_ask},
    {.kind = GUARDBENCH_ASK + 8, .least = sizeof(guardbench_ask), .entry = &guardbench_ask_entries[8], .handle = on_ask},
    {.kind = GUARDBENCH_ASK + 9, .least = sizeof(guardbench_ask), .entry = &guardbench_ask_entries[9], .handle = on_ask},
    {.kind = GUARDBENCH_TICK, .least = CLOCK_TICK_BYTES, .entry = &clock_tick_entry, .handle = on_tick},
};

const ev_module guardbench_refuser_module = {.name = "till.refuser", .handlers = refuser_handlers,
                                             .handler_count = sizeof refuser_handlers / sizeof refuser_handlers[0]};
