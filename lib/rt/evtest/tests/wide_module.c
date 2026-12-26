#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/tests/wide_parts.h"

wide_state evtest_wide_states[WIDE_STATES];

static const ev_field order_fields[] = {
    {.name = "act", .scalar = EV_U32, .offset = offsetof(wide_order, act), .count = 1, .bounded = true, .low = 0,
     .high = WIDE_HIGH},
    {.name = "place", .scalar = EV_U32, .offset = offsetof(wide_order, place), .count = 1, .bounded = true, .low = 0,
     .high = WIDE_FAR},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(wide_order, offset), .count = 1, .bounded = true,
     .low = 0, .high = WIDE_BYTES - 1},
    {.name = "value", .scalar = EV_U32, .offset = offsetof(wide_order, value), .count = 1, .bounded = true, .low = 0,
     .high = 255},
};

static const ev_entry go_entry = {.name = "wide.go", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                  .fixed_bytes = sizeof(wide_order), .fields = order_fields, .field_count = 4};

static const ev_entry far_entry = {.name = "far.go", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(wide_order), .fields = order_fields, .field_count = 4};

static const ev_entry *const wide_entries[] = {&go_entry};

static const ev_entry *const far_entries[] = {&far_entry};

const ev_catalog evtest_wide_catalog = {.name = "fixture.wide", .scope = 1, .entries = wide_entries,
                                        .entry_count = 1};

const ev_catalog evtest_wide_far_catalog = {.name = "fixture.far", .scope = 1, .entries = far_entries,
                                            .entry_count = 1};

const ev_kind_ref evtest_wide_inputs[] = {{.kind = WIDE_GO, .entry = &go_entry}};

const ev_kind_ref evtest_wide_far_inputs[] = {{.kind = WIDE_GO, .entry = &far_entry}};

static unsigned char *place_of(const wide_order *order) {
    if (order->place >= WIDE_STATES || order->offset >= WIDE_BYTES) return NULL;
    return &evtest_wide_states[order->place].bytes[order->offset];
}

static void write_as(const wide_order *order, wide_act act) {
    unsigned char *place = place_of(order);
    if (place != NULL && order->act == act) memset(place, (int32_t)order->value, 1);
}

static void write_and_back(const wide_order *order) {
    unsigned char *place = place_of(order);
    if (place == NULL || order->act != WIDE_AND_BACK) return;
    memset(place, (int32_t)order->value, 1);
    memset(place, 0, 1);
}

static void hand_on_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    wide_order order;
    memcpy(&order, payload, sizeof order);
    (void)view;
    (void)head;
    (void)out;
    write_as(&order, WIDE_BY_HANDLER);
    write_and_back(&order);
}

static void kept_on_go(void *state, const ev_head *head, const unsigned char *payload) {
    unsigned char *kept = state;
    wide_order order;
    memcpy(&order, payload, sizeof order);
    (void)head;
    kept[0]++;
    write_as(&order, WIDE_BY_FOLD);
}

static void idle_on_go(void *state, const ev_head *head, const unsigned char *payload) {
    (void)state;
    (void)head;
    (void)payload;
}

static const ev_handler hand_handlers[] = {
    {.kind = WIDE_GO, .least = sizeof(wide_order), .entry = &go_entry, .handle = hand_on_go}};

static const ev_fold hand_folds[] = {
    {.kind = WIDE_GO, .least = sizeof(wide_order), .entry = &go_entry, .fold = kept_on_go}};

static const ev_fold near_folds[] = {
    {.kind = WIDE_GO, .least = sizeof(wide_order), .entry = &go_entry, .fold = idle_on_go}};

static const ev_fold far_folds[] = {
    {.kind = WIDE_GO, .least = sizeof(wide_order), .entry = &far_entry, .fold = idle_on_go}};

static const ev_selector hand_selectors[] = {
    {.name = "wide.kept", .offset = 0, .bytes = WIDE_KEPT_BYTES, .folds = hand_folds, .fold_count = 1}};

static const ev_selector near_selectors[] = {
    {.name = "wide.near", .offset = 0, .bytes = WIDE_BYTES, .folds = near_folds, .fold_count = 1}};

static const ev_selector far_selectors[] = {
    {.name = "far.kept", .offset = 0, .bytes = WIDE_BYTES, .folds = far_folds, .fold_count = 1}};

const ev_module evtest_wide_modules[WIDE_STATES] = {
    {.name = "wide.hand", .handlers = hand_handlers, .handler_count = 1, .selectors = hand_selectors,
     .selector_count = 1, .state_bytes = WIDE_BYTES},
    {.name = "wide.near", .selectors = near_selectors, .selector_count = 1, .state_bytes = WIDE_BYTES},
    {.name = "far.keep", .selectors = far_selectors, .selector_count = 1, .state_bytes = WIDE_BYTES}};
