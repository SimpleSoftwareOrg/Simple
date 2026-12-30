#include "ctest/ctest.h"
#include "systems/posting/editorial/switch_source/switch_source.h"
#include "systems/posting/editorial/switch_source/tests/switch_source_kit.h"
#include "systems/posting/shared/posting_last_look/posting_last_look.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

static void switch_source_quiet_compare(ctest_t *test, int32_t day, bool is_quiet, bool is_date) {
    posting_content_post *post;
    posting_content_pub *pub;
    switch_list_item item;
    posting_last_look_post look;
    const int64_t now_utc = (int64_t)day * 86400 + 1000;
    const uint64_t order = is_quiet ? 3u : 1u;
    switch_source_kit_clear();
    switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, 0u);
    post = switch_source_kit_post(1u, 1u);
    CHECK(test, switch_source_kit_approve(post, PC_FORM_SEND));
    pub = switch_source_kit_pub(2u, post);
    pub->due_utc = (int64_t)day * 86400 + 7200;
    if (is_date) {
        switch_source_kit_quiet_day(day, order);
    } else {
        switch_source_kit_state()->last_look.channels[0].weekday_order[posting_zone_weekday(day)] = order;
    }
    CHECK(test, switch_source_kit_call(1u, now_utc, (uint32_t)POSTING_CONTENT_POSTS_CAP, &item));
    look = (posting_last_look_post){.order = pub->order, .due_utc = pub->due_utc, .due_day = day, .today = day,
                                    .channel = 1u, .reserved = {0}};
    CHECK_EQ_U64(test, item.waits, is_quiet ? SWITCH_LIST_WAITS_QUIET_DAY : SWITCH_LIST_WAITS_NOTHING);
    CHECK_EQ_U64(test, posting_last_look_why(&switch_source_kit_state()->last_look, &look, now_utc),
                 is_quiet ? POSTING_STAY_QUIET : POSTING_STAY_NOT);
}

static void switch_source_quiet_test_weekdays(ctest_t *test) {
    for (uint32_t day = 0u; day < POSTING_LAST_LOOK_WEEKDAYS; day++) {
        switch_source_quiet_compare(test, (int32_t)day, true, false);
        switch_source_quiet_compare(test, (int32_t)day, false, false);
    }
}

static void switch_source_quiet_test_date(ctest_t *test) {
    switch_source_quiet_compare(test, 4, true, true);
    switch_source_quiet_compare(test, 4, false, true);
}

CTEST_SUITE("switch_source_quiet",
    {"weekdays", switch_source_quiet_test_weekdays},
    {"date", switch_source_quiet_test_date})
