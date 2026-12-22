#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_event_times/tests/posting_order_kit.h"

static posting_content_state pc_order_state;
static posting_content_state pc_order_first;

static void pc_order_tell(const order_kit_step *step, order_kit_way way) {
    calendar_event_set event = order_kit_event(step, way);
    const ev_selector *selector = &posting_content_module.selectors[0];
    const void *payload = &event;
    ev_head head = {.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET, .len = sizeof event, .seq = 1,
                    .cause = step->source_seq, .time_us = step->time_us};
    if (order_kit_removes(step, way)) {
        head.kind = POSTING_FOREIGN_CALENDAR_EVENT_REMOVED;
        head.len = 16;
        payload = event.event_id;
    }
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == head.kind) selector->folds[index].fold(&pc_order_state, &head, payload);
    }
}

static void pc_order_check(ctest_t *test, const order_kit_step *highest, order_kit_way way) {
    calendar_event_set event = order_kit_event(highest, way);
    const posting_content_event *held = &pc_order_state.events[0];
    if (order_kit_removes(highest, way)) {
        CHECK_EQ_U64(test, held->used, 0);
        return;
    }
    CHECK_EQ_U64(test, held->used, 1);
    CHECK_EQ_I64(test, held->start_utc, event.start_utc);
    CHECK_EQ_I64(test, held->end_utc, event.end_utc);
    CHECK_EQ_U64(test, held->status, event.status);
}

static void pc_order_run(ctest_t *test, uint32_t which, order_kit_way way) {
    memset(&pc_order_state, 0, sizeof pc_order_state);
    for (uint32_t place = 0; place < ORDER_KIT_STEPS; place++) {
        order_kit_step step = order_kit_at(which, place);
        order_kit_step highest = order_kit_highest(which, place);
        pc_order_tell(&step, way);
        pc_order_check(test, &highest, way);
    }
    CHECK_EQ_U64(test, pc_order_state.unapplied, 0);
}

static void t_pc_order_the_highest_number_decides_date_and_status(ctest_t *test) {
    for (uint32_t run = 0; run < ORDER_KIT_CASES * ORDER_KIT_WAYS; run++) {
        pc_order_run(test, run / ORDER_KIT_WAYS, (order_kit_way)(run % ORDER_KIT_WAYS));
        pc_order_first = pc_order_state;
        pc_order_run(test, run / ORDER_KIT_WAYS, (order_kit_way)(run % ORDER_KIT_WAYS));
        CHECK_EQ_I64(test, memcmp(&pc_order_first, &pc_order_state, sizeof pc_order_state), 0);
    }
}

static void t_pc_order_a_tick_sets_now_back(ctest_t *test) {
    ev_head head = {.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET, .seq = 1, .time_us = (int64_t)ORDER_KIT_NOW_S * 1000000};
    clock_tick tick = {.at_s = ORDER_KIT_NOW_S};
    memset(&pc_order_state, 0, sizeof pc_order_state);
    posting_event_times_see(&pc_order_state.times, head.time_us + INT64_C(300) * 86400 * 1000000);
    head.kind = EDITORIAL_CLOCK_TICK;
    head.len = sizeof tick;
    for (uint16_t index = 0; index < posting_content_module.selectors[0].fold_count; index++) {
        const ev_fold *fold = &posting_content_module.selectors[0].folds[index];
        if (fold->kind == head.kind) fold->fold(&pc_order_state, &head, (const unsigned char *)&tick);
    }
    CHECK_EQ_I64(test, posting_event_times_now(&pc_order_state.times), ORDER_KIT_NOW_S);
}

CTEST_SUITE("posting_content_order",
            {"the_highest_number_decides_date_and_status", t_pc_order_the_highest_number_decides_date_and_status},
            {"a_tick_sets_now_back", t_pc_order_a_tick_sets_now_back})
