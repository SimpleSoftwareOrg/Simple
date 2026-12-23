#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"
#include "systems/posting/shared/posting_event_times/tests/posting_order_kit.h"

typedef struct order_wanted {
    uint32_t stales;
    uint32_t withdraws;
} order_wanted;

static drafting_state order_before;

static evtest_rc order_tell(const order_kit_step *step, order_kit_way way) {
    calendar_event_set event = order_kit_event(step, way);
    drafting_bench_set_source(step->source_seq);
    drafting_bench_set_time_us(step->time_us);
    if (order_kit_removes(step, way)) return drafting_bench_remove_event(event.event_id);
    return drafting_bench_put_event(&event);
}

static void order_check_held(ctest_t *test, const order_kit_step *highest, order_kit_way way) {
    calendar_event_set event = order_kit_event(highest, way);
    const drafting_event *held = drafting_event_find(drafting_bench_state(), event.event_id);
    CHECK(test, (held == NULL) == order_kit_removes(highest, way));
    if (held == NULL) return;
    CHECK_EQ_I64(test, held->core.start_utc, event.start_utc);
    CHECK_EQ_I64(test, held->core.end_utc, event.end_utc);
    CHECK_EQ_U64(test, held->core.status, event.status);
}

static bool order_open_with_approved_post(void) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = "en"};
    order_kit_step known = order_kit_at(0, 0);
    calendar_event_set event = order_kit_event(&known, ORDER_KIT_MOVED);
    editorial_post_approved approved = {.revision = 1, .person = 7};
    if (!drafting_bench_open()) return false;
    if (drafting_bench_enable_channel(1, 1, "one") != EVTEST_OK) return false;
    if (drafting_bench_set_route(&route) != EVTEST_OK) return false;
    if (order_tell(&known, ORDER_KIT_MOVED) != EVTEST_OK) return false;
    if (drafting_bench_count(EDITORIAL_DRAFT_WANTED) != 1 || !drafting_bench_fold_emitted_drafts()) return false;
    if (!drafting_post_id(event.event_id, 1, "en", approved.post_id)) return false;
    drafting_bench_forget();
    return drafting_bench_fold(EDITORIAL_POST_APPROVED, &approved, sizeof approved, true) == EVTEST_OK;
}

static order_wanted order_wants(uint32_t which, uint32_t place, order_kit_way way) {
    order_kit_step step = order_kit_at(which, place);
    order_kit_step highest = order_kit_highest(which, place);
    if (step.source_seq != highest.source_seq || step.date == ORDER_KIT_DATE_KNOWN) return (order_wanted){0, 0};
    if (step.date == ORDER_KIT_DATE_LAST && way != ORDER_KIT_MOVED) return (order_wanted){0, 1};
    return (order_wanted){1, 0};
}

static void order_run(ctest_t *test, uint32_t which, order_kit_way way) {
    CHECK(test, order_open_with_approved_post());
    for (uint32_t place = 1; place < ORDER_KIT_STEPS; place++) {
        order_kit_step step = order_kit_at(which, place);
        order_kit_step highest = order_kit_highest(which, place);
        order_wanted wanted = order_wants(which, place, way);
        drafting_bench_forget();
        CHECK_EQ_I64(test, order_tell(&step, way), EVTEST_OK);
        order_check_held(test, &highest, way);
        CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), wanted.stales);
        CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_WITHDRAW_WANTED), wanted.withdraws);
        CHECK_EQ_U64(test, drafting_bench_total() - drafting_bench_count(EDITORIAL_CLOCK_WAKE), wanted.stales + wanted.withdraws);
    }
}

static void t_the_highest_number_decides_after_approval(ctest_t *test) {
    for (uint32_t run = 0; run < ORDER_KIT_CASES * ORDER_KIT_WAYS; run++) {
        order_run(test, run / ORDER_KIT_WAYS, (order_kit_way)(run % ORDER_KIT_WAYS));
        order_before = *drafting_bench_state();
        CHECK(test, drafting_bench_refold());
        CHECK_EQ_I64(test, memcmp(&order_before, drafting_bench_state(), sizeof order_before), 0);
    }
}

static void t_a_new_event_of_a_clock_set_back_waits_for_the_tick(ctest_t *test) {
    order_kit_step late = {.source_seq = 130, .time_us = (int64_t)(ORDER_KIT_NOW_S - 60) * 1000000};
    calendar_event_set event = order_kit_event(&late, ORDER_KIT_MOVED);
    CHECK(test, order_open_with_approved_post());
    event.event_id[15] = 2;
    drafting_bench_set_source(late.source_seq);
    drafting_bench_set_time_us(late.time_us);
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK(test, drafting_event_find(drafting_bench_state(), event.event_id) != NULL);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    drafting_bench_set_time(ORDER_KIT_NOW_S + 1);
    CHECK_EQ_I64(test, drafting_bench_tick(ORDER_KIT_NOW_S + 1), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 1);
}

CTEST_SUITE("drafting_order",
            {"the_highest_number_decides_after_approval", t_the_highest_number_decides_after_approval},
            {"a_new_event_of_a_clock_set_back_waits_for_the_tick", t_a_new_event_of_a_clock_set_back_waits_for_the_tick})
