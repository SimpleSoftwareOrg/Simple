#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"
#include "systems/posting/editorial/drafting/tests/drafting_evict_kit.h"

enum {
    DRAFTING_HISTORY_EVENTS = 210,
    DRAFTING_HISTORY_COMING = DRAFTING_HISTORY_EVENTS - 9,
    DRAFTING_HISTORY_MIX = DRAFTING_HISTORY_EVENTS + 1
};

static drafting_state drafting_history_first;
static drafting_state drafting_history_second;

static calendar_event_set drafting_history_event(uint32_t number) {
    int64_t start_utc = DRAFTING_BENCH_START_UTC + ((int64_t)number - DRAFTING_HISTORY_COMING) * 86400 + 3600;
    calendar_event_set event = {.start_utc = start_utc, .end_utc = start_utc + 7200, .brand = 1, .status = 1};
    drafting_evict_id(event.event_id, number);
    return event;
}

static void t_history_then_upcoming_events_all_get_drafts(ctest_t *test) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = "en"};
    drafting_bench_draft_view draft;
    uint8_t event_id[16];
    CHECK(test, drafting_bench_open());
    CHECK_EQ_I64(test, drafting_bench_enable_channel(1, 1, "one"), EVTEST_OK);
    for (uint32_t number = 1; number <= DRAFTING_HISTORY_EVENTS; number++) {
        calendar_event_set event = drafting_history_event(number);
        CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
        CHECK_EQ_I64(test, drafting_bench_put_name(event.event_id, "Evening"), EVTEST_OK);
    }
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_I64(test, drafting_bench_tick(DRAFTING_BENCH_START_UTC), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 10);
    for (uint32_t nth = 0; nth < 10; nth++) {
        CHECK(test, drafting_bench_read_draft(EDITORIAL_DRAFT_WANTED, nth, &draft));
        drafting_evict_id(event_id, DRAFTING_HISTORY_COMING + nth);
        CHECK_EQ_MEM(test, draft.req.event_id, 16, event_id, 16);
    }
    CHECK_EQ_U64(test, drafting_unapplied_count(drafting_bench_state()), 0);
}

static bool drafting_history_replay(drafting_state *state) {
    drafting_init(state);
    for (uint32_t number = 1; number <= DRAFTING_HISTORY_EVENTS; number++) {
        calendar_event_set event = drafting_history_event((number * 37u) % DRAFTING_HISTORY_MIX);
        if (!drafting_evict_put_now(state, (number * 37u) % DRAFTING_HISTORY_MIX, event.end_utc)) return false;
        if (number % 5u == 0 && !drafting_evict_name(state, number, 4)) return false;
        if (number % 7u == 0 && !drafting_evict_post(state, number, EDITORIAL_POST_DRAFT)) return false;
    }
    return true;
}

static void t_history_folded_twice_gives_equal_states(ctest_t *test) {
    memset(&drafting_history_second, 0xA5, sizeof drafting_history_second);
    CHECK(test, drafting_history_replay(&drafting_history_first));
    CHECK(test, drafting_history_replay(&drafting_history_second));
    CHECK_EQ_U64(test, drafting_history_first.event_count, DRAFTING_EVENTS_CAP);
    CHECK_EQ_I64(test, memcmp(&drafting_history_first, &drafting_history_second, sizeof drafting_history_first), 0);
    for (uint32_t number = DRAFTING_HISTORY_COMING; number <= DRAFTING_HISTORY_EVENTS; number++) {
        CHECK(test, drafting_evict_holds(&drafting_history_first, number));
    }
}

CTEST_SUITE("drafting_evict_history",
            {"upcoming_events_all_get_drafts", t_history_then_upcoming_events_all_get_drafts},
            {"folded_twice_gives_equal_states", t_history_folded_twice_gives_equal_states})
