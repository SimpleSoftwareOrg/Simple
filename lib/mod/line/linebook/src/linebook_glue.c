#include <string.h>

#include "lib/mod/line/linebook/linebook.h"

enum {
    LINEBOOK_SLOT_IN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    LINEBOOK_SLOT_OUT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    LINEBOOK_SLOT_TAKEN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    LINEBOOK_SLOT_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    LINEBOOK_SLOT_OPENED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4
};

static void linebook_lines_thunk_opened(void *state, const ev_head *head, const unsigned char *payload) {
    line_opened event;
    memcpy(&event, payload, sizeof event);
    linebook_lines_on_opened(state, head, &event);
}

static void linebook_lines_thunk_in(void *state, const ev_head *head, const unsigned char *payload) {
    line_text event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    linebook_lines_on_in(state, head, &event, tail);
}

static void linebook_lines_thunk_out(void *state, const ev_head *head, const unsigned char *payload) {
    line_text event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    linebook_lines_on_out(state, head, &event, tail);
}

static void linebook_lines_thunk_taken(void *state, const ev_head *head, const unsigned char *payload) {
    line_taken event;
    memcpy(&event, payload, sizeof event);
    linebook_lines_on_taken(state, head, &event);
}

static void linebook_lines_thunk_refused(void *state, const ev_head *head, const unsigned char *payload) {
    line_refused event;
    memcpy(&event, payload, sizeof event);
    linebook_lines_on_refused(state, head, &event);
}

static const ev_entry *const linebook_slots[] = {
    &line_in_entry, &line_out_entry, &line_taken_entry, &line_refused_entry, &line_opened_entry,
};

static const ev_fold linebook_lines_folds[] = {
    {.kind = LINEBOOK_SLOT_IN, .least = sizeof(line_text), .entry = &line_in_entry, .fold = linebook_lines_thunk_in},
    {.kind = LINEBOOK_SLOT_OUT, .least = sizeof(line_text), .entry = &line_out_entry, .fold = linebook_lines_thunk_out},
    {.kind = LINEBOOK_SLOT_TAKEN, .least = sizeof(line_taken), .entry = &line_taken_entry, .fold = linebook_lines_thunk_taken},
    {.kind = LINEBOOK_SLOT_REFUSED, .least = sizeof(line_refused), .entry = &line_refused_entry,
     .fold = linebook_lines_thunk_refused},
    {.kind = LINEBOOK_SLOT_OPENED, .least = sizeof(line_opened), .entry = &line_opened_entry,
     .fold = linebook_lines_thunk_opened},
};

static const ev_selector linebook_selectors[] = {
    {.name = "line.lines", .offset = 0, .bytes = sizeof(linebook_state), .folds = linebook_lines_folds,
     .fold_count = sizeof linebook_lines_folds / sizeof linebook_lines_folds[0]},
};

const ev_module linebook_module = {
    .name = "line.linebook",
    .selectors = linebook_selectors,
    .selector_count = sizeof linebook_selectors / sizeof linebook_selectors[0],
    .slots = linebook_slots,
    .slot_count = sizeof linebook_slots / sizeof linebook_slots[0],
    .state_bytes = sizeof(linebook_state),
};
