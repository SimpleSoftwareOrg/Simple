#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/editorial/posts/tests/posts_rows_kit.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_event_times/tests/posting_order_kit.h"

static posts_state posts_order_first;

static bool posts_order_tell(const order_kit_step *step, order_kit_way way) {
    calendar_event_set event = order_kit_event(step, way);
    ev_head head = {.kind = POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, .len = 16, .seq = 1, .cause = step->source_seq,
                    .time_us = step->time_us};
    test_make_id(event.event_id, 0xE0, 1);
    if (order_kit_removes(step, way)) return posts_fold(&test_state, &head, event.event_id);
    head.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET;
    head.len = sizeof event;
    return posts_fold(&test_state, &head, &event);
}

static void posts_order_check(ctest_t *test, const order_kit_step *highest, order_kit_way way) {
    calendar_event_set event = order_kit_event(highest, way);
    const posts_event_images *row = posts_rows_find(1);
    int64_t end_utc = 0;
    test_make_id(event.event_id, 0xE0, 1);
    if (order_kit_removes(highest, way)) {
        CHECK(test, row == NULL);
        CHECK(test, !posting_event_times_end(&test_state.times, event.event_id, &end_utc));
        return;
    }
    CHECK(test, posting_event_times_end(&test_state.times, event.event_id, &end_utc));
    CHECK_EQ_I64(test, end_utc, event.end_utc);
    CHECK(test, row != NULL);
    if (row != NULL) CHECK_EQ_I64(test, row->event_end_s, event.end_utc);
}

static void posts_order_run(ctest_t *test, uint32_t which, order_kit_way way) {
    test_reset();
    posts_rows_set_source(50);
    CHECK(test, posts_rows_image_at(1, ORDER_KIT_NOW_S));
    for (uint32_t place = 0; place < ORDER_KIT_STEPS; place++) {
        order_kit_step step = order_kit_at(which, place);
        order_kit_step highest = order_kit_highest(which, place);
        CHECK(test, posts_order_tell(&step, way));
        posts_order_check(test, &highest, way);
    }
    CHECK_EQ_U64(test, test_state.unapplied, 0);
}

static void t_posts_order_the_highest_number_decides_the_end(ctest_t *test) {
    for (uint32_t run = 0; run < ORDER_KIT_CASES * ORDER_KIT_WAYS; run++) {
        posts_order_run(test, run / ORDER_KIT_WAYS, (order_kit_way)(run % ORDER_KIT_WAYS));
        posts_order_first = test_state;
        posts_order_run(test, run / ORDER_KIT_WAYS, (order_kit_way)(run % ORDER_KIT_WAYS));
        CHECK_EQ_I64(test, memcmp(&posts_order_first, &test_state, sizeof test_state), 0);
    }
}

static void t_posts_order_a_tick_sets_now_back(ctest_t *test) {
    ev_head head = {.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET, .seq = 1, .time_us = (int64_t)(ORDER_KIT_NOW_S + 300 * 86400) * 1000000};
    clock_tick tick = {.at_s = ORDER_KIT_NOW_S};
    test_reset();
    posting_event_times_see(&test_state.times, head.time_us);
    head.time_us = (int64_t)ORDER_KIT_NOW_S * 1000000;
    head.kind = EDITORIAL_CLOCK_TICK;
    head.len = sizeof tick;
    for (uint16_t index = 0; index < posts_module.selectors[0].fold_count; index++) {
        const ev_fold *fold = &posts_module.selectors[0].folds[index];
        if (fold->kind == head.kind) fold->fold(&test_state, &head, (const unsigned char *)&tick);
    }
    CHECK_EQ_I64(test, posting_event_times_now(&test_state.times), ORDER_KIT_NOW_S);
}

CTEST_SUITE("posts_order", {"the_highest_number_decides_the_end", t_posts_order_the_highest_number_decides_the_end},
            {"a_tick_sets_now_back", t_posts_order_a_tick_sets_now_back})
