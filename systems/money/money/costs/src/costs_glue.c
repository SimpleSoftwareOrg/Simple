#include <stddef.h>
#include <string.h>

#include "systems/money/money/costs/src/costs_glue.h"

static void costs_book_thunk_line_added(void *state, const ev_head *head, const unsigned char *payload) {
    money_costs_line_added event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    costs_book_on_line_added(state, head, &event, tail);
}

static void costs_book_thunk_line_renamed(void *state, const ev_head *head, const unsigned char *payload) {
    money_costs_line_renamed event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    costs_book_on_line_renamed(state, head, &event, tail);
}

static void costs_book_thunk_position_set(void *state, const ev_head *head, const unsigned char *payload) {
    money_costs_position_set event;
    memcpy(&event, payload, sizeof event);
    costs_book_on_position_set(state, head, &event);
}

static void costs_book_thunk_rate_set(void *state, const ev_head *head, const unsigned char *payload) {
    money_costs_rate_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    costs_book_on_rate_set(state, head, &event, tail);
}

static void costs_book_thunk_usual_set(void *state, const ev_head *head, const unsigned char *payload) {
    money_costs_usual_set event;
    memcpy(&event, payload, sizeof event);
    costs_book_on_usual_set(state, head, &event);
}

static void costs_book_thunk_entry_set(void *state, const ev_head *head, const unsigned char *payload) {
    money_costs_entry_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    costs_book_on_entry_set(state, head, &event, tail);
}

static void costs_book_thunk_bill_set(void *state, const ev_head *head, const unsigned char *payload) {
    money_costs_bill_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    costs_book_on_bill_set(state, head, &event, tail);
}

static void costs_book_thunk_bill_withdrawn(void *state, const ev_head *head, const unsigned char *payload) {
    money_costs_bill_withdrawn event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    costs_book_on_bill_withdrawn(state, head, &event, tail);
}

static void costs_book_thunk_income_vat_set(void *state, const ev_head *head, const unsigned char *payload) {
    money_costs_income_vat_set event;
    memcpy(&event, payload, sizeof event);
    costs_book_on_income_vat_set(state, head, &event);
}

static void costs_book_thunk_person_set(void *state, const ev_head *head, const unsigned char *payload) {
    money_costs_person_set event;
    memcpy(&event, payload, sizeof event);
    costs_book_on_person_set(state, head, &event);
}

static const ev_fold costs_book_folds[] = {
    {.kind = MONEY_COSTS_LINE_ADDED, .least = sizeof(money_costs_line_added), .entry = &money_costs_line_added_entry,
     .fold = costs_book_thunk_line_added},
    {.kind = MONEY_COSTS_LINE_RENAMED, .least = sizeof(money_costs_line_renamed), .entry = &money_costs_line_renamed_entry,
     .fold = costs_book_thunk_line_renamed},
    {.kind = MONEY_COSTS_POSITION_SET, .least = sizeof(money_costs_position_set), .entry = &money_costs_position_set_entry,
     .fold = costs_book_thunk_position_set},
    {.kind = MONEY_COSTS_RATE_SET, .least = sizeof(money_costs_rate_set), .entry = &money_costs_rate_set_entry,
     .fold = costs_book_thunk_rate_set},
    {.kind = MONEY_COSTS_USUAL_SET, .least = sizeof(money_costs_usual_set), .entry = &money_costs_usual_set_entry,
     .fold = costs_book_thunk_usual_set},
    {.kind = MONEY_COSTS_ENTRY_SET, .least = sizeof(money_costs_entry_set), .entry = &money_costs_entry_set_entry,
     .fold = costs_book_thunk_entry_set},
    {.kind = MONEY_COSTS_BILL_SET, .least = sizeof(money_costs_bill_set), .entry = &money_costs_bill_set_entry,
     .fold = costs_book_thunk_bill_set},
    {.kind = MONEY_COSTS_BILL_WITHDRAWN, .least = sizeof(money_costs_bill_withdrawn), .entry = &money_costs_bill_withdrawn_entry,
     .fold = costs_book_thunk_bill_withdrawn},
    {.kind = MONEY_COSTS_INCOME_VAT_SET, .least = sizeof(money_costs_income_vat_set),
     .entry = &money_costs_income_vat_set_entry, .fold = costs_book_thunk_income_vat_set},
    {.kind = MONEY_COSTS_PERSON_SET, .least = sizeof(money_costs_person_set), .entry = &money_costs_person_set_entry,
     .fold = costs_book_thunk_person_set},
};

static const ev_selector costs_selectors[] = {
    {.name = "money.costs", .offset = offsetof(costs_state, book), .bytes = sizeof(costs_book), .folds = costs_book_folds,
     .fold_count = sizeof costs_book_folds / sizeof costs_book_folds[0]},
};

const ev_module costs_module = {
    .name = "money.costs",
    .selectors = costs_selectors,
    .selector_count = sizeof costs_selectors / sizeof costs_selectors[0],
    .state_bytes = sizeof(costs_state),
};
