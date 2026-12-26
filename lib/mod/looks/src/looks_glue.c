#include <stddef.h>
#include <string.h>

#include "lib/mod/looks/src/looks_glue.h"

static void looks_thunk_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    looks_asked event;
    memcpy(&event, payload, sizeof event);
    looks_on_asked(view, head, &event, out);
}

static void looks_day_thunk_asked(void *state, const ev_head *head, const unsigned char *payload) {
    looks_asked event;
    memcpy(&event, payload, sizeof event);
    looks_day_on_asked(state, head, &event);
}

static void looks_day_thunk_noted(void *state, const ev_head *head, const unsigned char *payload) {
    looks_noted event;
    memcpy(&event, payload, sizeof event);
    looks_day_on_noted(state, head, &event);
}

static void looks_day_thunk_step_refused(void *state, const ev_head *head, const unsigned char *payload) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    looks_day_on_step_refused(state, head, &event);
}

static const ev_entry *const looks_slots[] = {&looks_asked_entry, &looks_noted_entry};

static const ev_emit looks_asked_emits[] = {
    {.kind = LOOKS_SLOT_NOTED, .most = 1, .entry = &looks_noted_entry},
};

static const ev_handler looks_handlers[] = {
    {.kind = LOOKS_SLOT_ASKED, .least = sizeof(looks_asked), .entry = &looks_asked_entry, .handle = looks_thunk_asked,
     .emits = looks_asked_emits, .emit_count = sizeof looks_asked_emits / sizeof looks_asked_emits[0]},
};

static const ev_fold looks_day_folds[] = {
    {.kind = LOOKS_SLOT_ASKED, .least = sizeof(looks_asked), .entry = &looks_asked_entry, .fold = looks_day_thunk_asked},
    {.kind = LOOKS_SLOT_NOTED, .least = sizeof(looks_noted), .entry = &looks_noted_entry, .fold = looks_day_thunk_noted},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .fold = looks_day_thunk_step_refused},
};

static const ev_selector looks_selectors[] = {
    {.name = "looks.day", .offset = offsetof(looks_state, day), .bytes = sizeof(looks_day), .folds = looks_day_folds,
     .fold_count = sizeof looks_day_folds / sizeof looks_day_folds[0]},
};

static const ev_read looks_reads[] = {
    {.selector = "looks.day", .bytes = sizeof(looks_day)},
    {.selector = "members.members", .bytes = sizeof(people_members)},
};

const ev_module looks_module = {
    .name = "looks.book",
    .handlers = looks_handlers,
    .handler_count = sizeof looks_handlers / sizeof looks_handlers[0],
    .reads = looks_reads,
    .read_count = sizeof looks_reads / sizeof looks_reads[0],
    .selectors = looks_selectors,
    .selector_count = sizeof looks_selectors / sizeof looks_selectors[0],
    .slots = looks_slots,
    .slot_count = sizeof looks_slots / sizeof looks_slots[0],
    .state_bytes = sizeof(looks_state),
};

const looks_day *looks_read_day(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(looks_day));
}

const people_members *looks_read_members(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(people_members));
}

bool looks_emit_noted(ev_out *out, const looks_noted *event) {
    unsigned char *payload = ev_reserve(out, LOOKS_SLOT_NOTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
