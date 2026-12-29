#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"
#include "systems/posting/editorial/drafting/tests/drafting_evict_kit.h"

enum {
    DRAFTING_YEAR_EVENTS = 312,
    DRAFTING_YEAR_STEP_S = 28 * 3600,
    DRAFTING_YEAR_LEAD_S = 29 * 86400,
    DRAFTING_YEAR_OPEN = 24
};

static drafting_state drafting_year_before;

static calendar_event_set drafting_year_event(uint32_t number) {
    int64_t start_utc = DRAFTING_BENCH_START_UTC + DRAFTING_YEAR_LEAD_S + (int64_t)number * DRAFTING_YEAR_STEP_S;
    calendar_event_set event = {.start_utc = start_utc, .end_utc = start_utc + 7200, .brand = 1, .status = 1};
    drafting_evict_id(event.event_id, number);
    return event;
}

static bool drafting_year_open(void) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = "en"};
    if (!drafting_bench_open()) return false;
    if (drafting_bench_enable_channel(1, 1, "one") != EVTEST_OK) return false;
    return drafting_bench_set_route(&route) == EVTEST_OK;
}

static bool drafting_year_announce(uint32_t number) {
    calendar_event_set event = drafting_year_event(number);
    drafting_bench_set_time(event.start_utc - DRAFTING_YEAR_LEAD_S);
    drafting_bench_forget();
    if (drafting_bench_put_event(&event) != EVTEST_OK) return false;
    if (drafting_bench_count(EDITORIAL_DRAFT_WANTED) != 1 || drafting_bench_total() != 1) return false;
    return drafting_bench_fold_emitted_drafts();
}

static bool drafting_year_schedule(const uint8_t post_id[16]) {
    editorial_post_approved approved = {.revision = 1, .person = 7};
    editorial_post_scheduled scheduled = {.revision = 1, .channel = 1};
    memcpy(approved.post_id, post_id, 16);
    memcpy(scheduled.post_id, post_id, 16);
    if (drafting_bench_fold(EDITORIAL_POST_APPROVED, &approved, sizeof approved, true) != EVTEST_OK) return false;
    return drafting_bench_fold(EDITORIAL_POST_SCHEDULED, &scheduled, sizeof scheduled, true) == EVTEST_OK;
}

static bool drafting_year_publish(uint32_t number) {
    calendar_event_set event = drafting_year_event(number);
    editorial_pub_due due = {.revision = 1, .channel = 1, .mode = 1};
    editorial_pub_live live = {.channel = 1, .actor = 1};
    const drafting_pub *pub;
    if (!drafting_post_id(event.event_id, 1, "en", due.post_id)) return false;
    if (!drafting_year_schedule(due.post_id)) return false;
    drafting_evict_id(due.pub_id, number);
    due.pub_id[0] = 0xB1u;
    memcpy(live.pub_id, due.pub_id, 16);
    if (drafting_bench_fold(EDITORIAL_PUB_DUE, &due, sizeof due, true) != EVTEST_OK) return false;
    if (drafting_bench_fold(EDITORIAL_PUB_LIVE, &live, sizeof live, true) != EVTEST_OK) return false;
    pub = drafting_pub_find(drafting_bench_state(), due.pub_id);
    return pub != NULL && pub->state == EDITORIAL_PUB_LIVE_STATE;
}

static uint32_t drafting_year_upcoming_held(uint32_t newest) {
    uint32_t held = 0;
    uint32_t oldest = newest > DRAFTING_YEAR_OPEN ? newest - DRAFTING_YEAR_OPEN : 1;
    for (uint32_t number = oldest; number <= newest; number++) {
        if (drafting_evict_holds(drafting_bench_state(), number)) held += 1u;
    }
    return held;
}

static void drafting_year_run(ctest_t *test, uint32_t published_of_five) {
    CHECK(test, drafting_year_open());
    for (uint32_t number = 1; number <= DRAFTING_YEAR_EVENTS; number++) {
        uint32_t due = number > DRAFTING_YEAR_OPEN ? number - DRAFTING_YEAR_OPEN : 0;
        CHECK(test, drafting_year_announce(number));
        CHECK_EQ_U64(test, drafting_year_upcoming_held(number), number > 24 ? 25 : number);
        if (due > 0 && due % 5u < published_of_five) CHECK(test, drafting_year_publish(due));
    }
    CHECK_EQ_U64(test, drafting_unapplied_count(drafting_bench_state()), 0);
    CHECK_EQ_U64(test, drafting_bench_state()->event_count, DRAFTING_EVENTS_CAP);
}

static void drafting_year_check_replay(ctest_t *test) {
    drafting_year_before = *drafting_bench_state();
    CHECK(test, drafting_bench_refold());
    CHECK_EQ_I64(test, memcmp(&drafting_year_before, drafting_bench_state(), sizeof drafting_year_before), 0);
}

static void t_year_of_published_posts_drafts_every_event(ctest_t *test) {
    drafting_year_run(test, 5);
    drafting_year_check_replay(test);
}

static void t_year_with_forgotten_drafts_drafts_every_event(ctest_t *test) {
    drafting_year_run(test, 3);
    drafting_year_check_replay(test);
}

static void t_year_freed_event_sent_again_wants_nothing(ctest_t *test) {
    calendar_event_set event = drafting_year_event(1);
    drafting_year_run(test, 5);
    CHECK(test, !drafting_evict_holds(drafting_bench_state(), 1));
    drafting_bench_forget();
    event.end_utc += 60;
    CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_total(), 0);
}

static void t_year_freed_event_keeps_its_draft_while_a_route_covers_it(ctest_t *test) {
    drafting_bench_route other = {.route_id = 2, .channel = 1, .brand = 1, .kind_mask = 1, .lang = "bg"};
    drafting_bench_route own = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .lang = "en"};
    drafting_year_run(test, 0);
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_set_route(&other), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 0);
    CHECK_EQ_I64(test, drafting_bench_set_route(&own), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), 64);
}

CTEST_SUITE("drafting_year",
            {"of_published_posts_drafts_every_event", t_year_of_published_posts_drafts_every_event},
            {"with_forgotten_drafts_drafts_every_event", t_year_with_forgotten_drafts_drafts_every_event},
            {"freed_event_sent_again_wants_nothing", t_year_freed_event_sent_again_wants_nothing},
            {"freed_event_keeps_its_draft_while_a_route_covers_it",
             t_year_freed_event_keeps_its_draft_while_a_route_covers_it})
