#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

enum { AHEAD_EVENTS = 3, AHEAD_DAY_S = 86400, AHEAD_ROUTE = 1, AHEAD_SECOND = 2, AHEAD_CHANNEL = 1, AHEAD_SHORT = 5 };

static uint8_t ahead_ids[AHEAD_EVENTS][16];

static drafting_ahead ahead_now(const editorial_route_form_set *form) {
    posting_route_form changed;
    drafting_outlook look = {.state = drafting_bench_state(), .content = drafting_bench_places(),
                             .now_utc = drafting_bench_state()->last_now_utc};
    if (form != NULL) {
        memcpy(&changed, form, sizeof changed);
        look.form = &changed;
    }
    return drafting_look_ahead(&look);
}

static editorial_route_form_set ahead_form(uint8_t parts, uint16_t text_max) {
    return (editorial_route_form_set){.route_id = AHEAD_ROUTE, .channel = AHEAD_CHANNEL, .enabled = 1u, .parts = parts,
                                      .image_max = 4u, .text_max_chars = text_max};
}

static void ahead_tick(ctest_t *test) {
    drafting_bench_forget();
    drafting_bench_advance(1);
    CHECK_EQ_I64(test, drafting_bench_tick(1u), EVTEST_OK);
}

static void ahead_open(ctest_t *test) {
    const drafting_bench_route route = {.route_id = AHEAD_ROUTE, .channel = AHEAD_CHANNEL, .brand = 1u, .kind_mask = 1u,
                                        .enabled = 1u, .lang = "en"};
    CHECK(test, drafting_bench_open());
    CHECK_EQ_I64(test, drafting_bench_set_zone(), EVTEST_OK);
    for (uint32_t index = 0; index < AHEAD_EVENTS; index++) {
        calendar_event_set event = {.brand = 1u, .status = 1u};
        event.start_utc = DRAFTING_BENCH_START_UTC + AHEAD_DAY_S * ((int64_t)index + 1);
        event.end_utc = event.start_utc + 3600;
        drafting_bench_event_id(ahead_ids[index], index + 1u);
        memcpy(event.event_id, ahead_ids[index], sizeof event.event_id);
        CHECK_EQ_I64(test, drafting_bench_put_name(event.event_id, "Harbour Night"), EVTEST_OK);
        CHECK_EQ_I64(test, drafting_bench_put_event(&event), EVTEST_OK);
    }
    CHECK_EQ_I64(test, drafting_bench_enable_channel(AHEAD_CHANNEL, 1u, "one"), EVTEST_OK);
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
}

static void ahead_drafted(ctest_t *test) {
    ahead_open(test);
    ahead_tick(test);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), AHEAD_EVENTS);
    CHECK(test, drafting_bench_fold_emitted_drafts());
}

static void ahead_post_id(ctest_t *test, uint32_t index, uint8_t post_id[16]) {
    CHECK(test, drafting_post_id(ahead_ids[index], AHEAD_CHANNEL, "en", post_id));
}

static void t_two_rules_for_one_place_count_once(ctest_t *test) {
    const drafting_bench_route twin = {.route_id = AHEAD_SECOND, .channel = AHEAD_CHANNEL, .brand = 1u, .kind_mask = 1u,
                                       .enabled = 1u, .lang = "en"};
    ahead_open(test);
    CHECK_EQ_I64(test, drafting_bench_set_route(&twin), EVTEST_OK);
    CHECK_EQ_U64(test, ahead_now(NULL).fresh, AHEAD_EVENTS);
    ahead_tick(test);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    CHECK_EQ_U64(test, drafting_bench_state()->post_count, AHEAD_EVENTS);
    CHECK_EQ_U64(test, ahead_now(NULL).fresh, 0u);
}

static void ahead_withdraw(ctest_t *test, uint32_t index) {
    editorial_post_withdrawn gone = {.revision = 1u, .reason = EDITORIAL_WITHDRAW_PERSON, .actor = 1u};
    ahead_post_id(test, index, gone.post_id);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_WITHDRAWN, &gone, sizeof gone, true), EVTEST_OK);
}

static void t_a_withdrawn_post_is_not_counted(ctest_t *test) {
    const editorial_route_form_set form = ahead_form(EDITORIAL_FORM_PART_TITLE, 0u);
    ahead_drafted(test);
    CHECK_EQ_U64(test, ahead_now(&form).anew, AHEAD_EVENTS);
    ahead_withdraw(test, 0u);
    CHECK_EQ_U64(test, ahead_now(&form).anew, AHEAD_EVENTS - 1u);
    CHECK_EQ_I64(test, drafting_bench_set_form(&form), EVTEST_OK);
    CHECK_EQ_U64(test, ahead_now(NULL).anew, AHEAD_EVENTS - 1u);
    ahead_tick(test);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), AHEAD_EVENTS - 1u);
}

static bool ahead_is_behind(ctest_t *test) {
    uint8_t post_id[16];
    ahead_post_id(test, 0u, post_id);
    return drafting_is_behind(drafting_bench_state(), drafting_bench_places(), post_id);
}

static void ahead_fold_stale(ctest_t *test) {
    uint32_t len = 0;
    for (uint32_t nth = 0; nth < AHEAD_EVENTS; nth++) {
        const unsigned char *raw = drafting_bench_record(EDITORIAL_STALE_WANTED, nth, &len);
        editorial_post_stale fact = {0};
        CHECK(test, raw != NULL && len == sizeof fact);
        if (raw == NULL || len != sizeof fact) return;
        memcpy(&fact, raw, sizeof fact);
        memset(fact.reserved, 0, sizeof fact.reserved);
        CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_POST_STALE, &fact, sizeof fact, true), EVTEST_OK);
    }
}

static void t_a_draft_that_cannot_be_written_is_behind_only_until_the_tick(ctest_t *test) {
    const editorial_route_form_set form = ahead_form(EDITORIAL_FORM_PART_TITLE, AHEAD_SHORT);
    ahead_drafted(test);
    CHECK(test, !ahead_is_behind(test));
    CHECK_EQ_U64(test, ahead_now(&form).anew, 0u);
    CHECK_EQ_I64(test, drafting_bench_set_form(&form), EVTEST_OK);
    CHECK(test, ahead_is_behind(test));
    ahead_tick(test);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_EDIT_WANTED), 0u);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_STALE_WANTED), AHEAD_EVENTS);
    ahead_fold_stale(test);
    CHECK_EQ_U64(test, drafting_bench_state()->posts[0].state, EDITORIAL_POST_STALE_STATE);
    CHECK(test, !ahead_is_behind(test));
}

CTEST_SUITE("drafting_ahead",
            {"two_rules_for_one_place_count_once", t_two_rules_for_one_place_count_once},
            {"a_withdrawn_post_is_not_counted", t_a_withdrawn_post_is_not_counted},
            {"a_draft_that_cannot_be_written_is_behind_only_until_the_tick",
             t_a_draft_that_cannot_be_written_is_behind_only_until_the_tick})
