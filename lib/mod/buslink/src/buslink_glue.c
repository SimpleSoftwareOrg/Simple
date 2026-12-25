#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/buslink/src/buslink_glue.h"

static void buslink_thunk_arrived(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    buslink_arrived event;
    memcpy(&event, payload, sizeof event);
    buslink_on_arrived(view, head, &event, out);
}

static void buslink_ways_thunk_arrived(void *state, const ev_head *head, const unsigned char *payload) {
    buslink_arrived event;
    memcpy(&event, payload, sizeof event);
    buslink_ways_on_arrived(state, head, &event);
}

static const ev_entry *const buslink_slots[] = {
    &buslink_arrived_entry, &buslink_hole_entry, &buslink_refused_entry,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
    NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
};

static const ev_emit buslink_arrived_emits[] = {
    {.kind = BUSLINK_SLOT_HOLE, .most = 1, .entry = &buslink_hole_entry},
    {.kind = BUSLINK_SLOT_REFUSED, .most = 1, .entry = &buslink_refused_entry},
    {.kind = BUSLINK_SLOT_INTO_1, .most = 1, .entry = NULL},
    {.kind = BUSLINK_SLOT_INTO_2, .most = 1, .entry = NULL},
    {.kind = BUSLINK_SLOT_INTO_3, .most = 1, .entry = NULL},
    {.kind = BUSLINK_SLOT_INTO_4, .most = 1, .entry = NULL},
    {.kind = BUSLINK_SLOT_INTO_5, .most = 1, .entry = NULL},
    {.kind = BUSLINK_SLOT_INTO_6, .most = 1, .entry = NULL},
    {.kind = BUSLINK_SLOT_INTO_7, .most = 1, .entry = NULL},
    {.kind = BUSLINK_SLOT_INTO_8, .most = 1, .entry = NULL},
    {.kind = BUSLINK_SLOT_INTO_9, .most = 1, .entry = NULL},
    {.kind = BUSLINK_SLOT_INTO_10, .most = 1, .entry = NULL},
    {.kind = BUSLINK_SLOT_INTO_11, .most = 1, .entry = NULL},
    {.kind = BUSLINK_SLOT_INTO_12, .most = 1, .entry = NULL},
    {.kind = BUSLINK_SLOT_INTO_13, .most = 1, .entry = NULL},
    {.kind = BUSLINK_SLOT_INTO_14, .most = 1, .entry = NULL},
    {.kind = BUSLINK_SLOT_INTO_15, .most = 1, .entry = NULL},
    {.kind = BUSLINK_SLOT_INTO_16, .most = 1, .entry = NULL},
};

static const ev_handler buslink_handlers[] = {
    {.kind = BUSLINK_SLOT_ARRIVED, .least = sizeof(buslink_arrived), .entry = &buslink_arrived_entry,
     .handle = buslink_thunk_arrived, .emits = buslink_arrived_emits,
     .emit_count = sizeof buslink_arrived_emits / sizeof buslink_arrived_emits[0]},
};

static const ev_fold buslink_ways_folds[] = {
    {.kind = BUSLINK_SLOT_ARRIVED, .least = sizeof(buslink_arrived), .entry = &buslink_arrived_entry,
     .fold = buslink_ways_thunk_arrived},
};

static const ev_selector buslink_selectors[] = {
    {.name = "buslink.ways", .offset = offsetof(buslink_state, ways), .bytes = sizeof(buslink_ways),
     .folds = buslink_ways_folds, .fold_count = sizeof buslink_ways_folds / sizeof buslink_ways_folds[0]},
};

static const ev_read buslink_reads[] = {
    {.selector = "buslink.ways", .bytes = sizeof(buslink_ways)},
};

const ev_module buslink_module = {
    .name = "buslink.take",
    .handlers = buslink_handlers,
    .handler_count = sizeof buslink_handlers / sizeof buslink_handlers[0],
    .reads = buslink_reads,
    .read_count = sizeof buslink_reads / sizeof buslink_reads[0],
    .selectors = buslink_selectors,
    .selector_count = sizeof buslink_selectors / sizeof buslink_selectors[0],
    .slots = buslink_slots,
    .slot_count = sizeof buslink_slots / sizeof buslink_slots[0],
    .state_bytes = sizeof(buslink_state),
};

const buslink_ways *buslink_read_ways(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(buslink_ways));
}

bool buslink_emit_hole(ev_out *out, const buslink_hole *event) {
    unsigned char *payload = ev_reserve(out, BUSLINK_SLOT_HOLE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool buslink_emit_refused(ev_out *out, const buslink_refused *event) {
    unsigned char *payload = ev_reserve(out, BUSLINK_SLOT_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *buslink_emit_slot(ev_out *out, const ev_view *view, uint16_t slot, uint32_t bytes) {
    return ev_reserve(out, ev_view_kind(view, slot), bytes);
}
