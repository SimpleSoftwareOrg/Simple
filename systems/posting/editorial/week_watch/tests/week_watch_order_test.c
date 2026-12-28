#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/week_watch/week_watch.h"
#include "systems/posting/shared/posting_event_times/tests/posting_order_kit.h"

static week_watch_state week_order_state;

static const week_watch_event *week_order_find(const uint8_t *event_id) {
    for (uint32_t index = 0; index < WEEK_WATCH_EVENTS; index++) {
        const week_watch_event *event = &week_order_state.events[index];
        if (event->has_core == 0 && event->name_len == 0) continue;
        if (memcmp(event->event_id, event_id, WEEK_WATCH_ID_BYTES) == 0) return event;
    }
    return NULL;
}

static void week_order_name_of(const order_kit_step *step, char out[WEEK_WATCH_NAME_MAX], uint32_t *length) {
    int written = snprintf(out, WEEK_WATCH_NAME_MAX, "Show %llu", (unsigned long long)step->source_seq);
    *length = written > 0 ? (uint32_t)written : 0u;
}

static void week_order_tell(const order_kit_step *step, order_kit_way way) {
    calendar_event_set event = order_kit_event(step, way);
    posting_event_fact fact = {.event_id = event.event_id, .source_seq = step->source_seq, .time_us = step->time_us,
                               .end_utc = event.end_utc, .kind = POSTING_EVENT_CORE};
    if (order_kit_removes(step, way)) {
        fact.kind = POSTING_EVENT_REMOVED;
        week_watch_event_removed(&week_order_state, &fact);
        return;
    }
    week_watch_event core = {.start_utc = event.start_utc, .end_utc = event.end_utc, .status = event.status,
                             .brand = event.brand};
    char name[WEEK_WATCH_NAME_MAX];
    uint32_t length = 0;
    memcpy(core.event_id, event.event_id, WEEK_WATCH_ID_BYTES);
    week_watch_event_core(&week_order_state, &fact, &core);
    week_order_name_of(step, name, &length);
    fact.kind = POSTING_EVENT_NAME;
    fact.end_utc = 0;
    week_watch_event_name(&week_order_state, &fact, name, length);
}

static void week_order_check(ctest_t *test, const order_kit_step *highest, order_kit_way way) {
    calendar_event_set event = order_kit_event(highest, way);
    const week_watch_event *held = week_order_find(event.event_id);
    if (order_kit_removes(highest, way)) {
        CHECK(test, held == NULL);
        return;
    }
    char name[WEEK_WATCH_NAME_MAX];
    uint32_t length = 0;
    week_order_name_of(highest, name, &length);
    CHECK(test, held != NULL);
    if (held == NULL) return;
    CHECK_EQ_I64(test, held->start_utc, event.start_utc);
    CHECK_EQ_I64(test, held->end_utc, event.end_utc);
    CHECK_EQ_U64(test, held->status, event.status);
    CHECK_EQ_U64(test, held->has_core, 1u);
    CHECK_EQ_U64(test, held->name_len, length);
    CHECK_EQ_MEM(test, held->name, held->name_len, name, length);
}

static void week_order_run(ctest_t *test, uint32_t which, order_kit_way way) {
    memset(&week_order_state, 0, sizeof week_order_state);
    for (uint32_t place = 0; place < ORDER_KIT_STEPS; place++) {
        order_kit_step step = order_kit_at(which, place);
        order_kit_step highest = order_kit_highest(which, place);
        week_order_tell(&step, way);
        week_order_check(test, &highest, way);
    }
}

static void t_case_0_moved(ctest_t *test) { week_order_run(test, 0u, ORDER_KIT_MOVED); }
static void t_case_0_cancelled(ctest_t *test) { week_order_run(test, 0u, ORDER_KIT_CANCELLED); }
static void t_case_0_removed(ctest_t *test) { week_order_run(test, 0u, ORDER_KIT_REMOVED); }
static void t_case_1_moved(ctest_t *test) { week_order_run(test, 1u, ORDER_KIT_MOVED); }
static void t_case_1_cancelled(ctest_t *test) { week_order_run(test, 1u, ORDER_KIT_CANCELLED); }
static void t_case_1_removed(ctest_t *test) { week_order_run(test, 1u, ORDER_KIT_REMOVED); }
static void t_case_2_moved(ctest_t *test) { week_order_run(test, 2u, ORDER_KIT_MOVED); }
static void t_case_2_cancelled(ctest_t *test) { week_order_run(test, 2u, ORDER_KIT_CANCELLED); }
static void t_case_2_removed(ctest_t *test) { week_order_run(test, 2u, ORDER_KIT_REMOVED); }
static void t_case_3_moved(ctest_t *test) { week_order_run(test, 3u, ORDER_KIT_MOVED); }
static void t_case_3_cancelled(ctest_t *test) { week_order_run(test, 3u, ORDER_KIT_CANCELLED); }
static void t_case_3_removed(ctest_t *test) { week_order_run(test, 3u, ORDER_KIT_REMOVED); }
static void t_case_4_moved(ctest_t *test) { week_order_run(test, 4u, ORDER_KIT_MOVED); }
static void t_case_4_cancelled(ctest_t *test) { week_order_run(test, 4u, ORDER_KIT_CANCELLED); }
static void t_case_4_removed(ctest_t *test) { week_order_run(test, 4u, ORDER_KIT_REMOVED); }
static void t_case_5_moved(ctest_t *test) { week_order_run(test, 5u, ORDER_KIT_MOVED); }
static void t_case_5_cancelled(ctest_t *test) { week_order_run(test, 5u, ORDER_KIT_CANCELLED); }
static void t_case_5_removed(ctest_t *test) { week_order_run(test, 5u, ORDER_KIT_REMOVED); }

CTEST_SUITE("week_watch_order",
            {"case_0_moved", t_case_0_moved}, {"case_0_cancelled", t_case_0_cancelled}, {"case_0_removed", t_case_0_removed},
            {"case_1_moved", t_case_1_moved}, {"case_1_cancelled", t_case_1_cancelled}, {"case_1_removed", t_case_1_removed},
            {"case_2_moved", t_case_2_moved}, {"case_2_cancelled", t_case_2_cancelled}, {"case_2_removed", t_case_2_removed},
            {"case_3_moved", t_case_3_moved}, {"case_3_cancelled", t_case_3_cancelled}, {"case_3_removed", t_case_3_removed},
            {"case_4_moved", t_case_4_moved}, {"case_4_cancelled", t_case_4_cancelled}, {"case_4_removed", t_case_4_removed},
            {"case_5_moved", t_case_5_moved}, {"case_5_cancelled", t_case_5_cancelled}, {"case_5_removed", t_case_5_removed})
