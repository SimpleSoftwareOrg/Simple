#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/live_words/live_words.h"

static char live_room[256];

static const char *live_says(live_words_case item) {
    posting_view_buf buf = {.data = live_room, .cap = sizeof live_room - 1u};
    memset(live_room, 0, sizeof live_room);
    live_words_do(&buf, &item);
    return buf.overflow ? "" : live_room;
}

static void t_live_words_lead_to_the_new_version(ctest_t *test) {
    live_words_case item = {.reason = POSTING_ALERT_REASON_EVENT, .post_state = EDITORIAL_POST_DRAFT, .can_edit = 1};
    CHECK_EQ_STR(test, live_words_action(&item), "show");
    CHECK_EQ_STR(test, live_says(item), "a new version is ready: look at it with show, then approve it");
    item.post_state = EDITORIAL_POST_STALE_STATE;
    CHECK_EQ_STR(test, live_says(item), "look at it with show, call edit with the right text, then approve it");
    item.post_state = EDITORIAL_POST_APPROVED_STATE;
    CHECK_EQ_STR(test, live_says(item), "nothing, the new version is approved and replaces the old text by itself");
}

static void t_live_words_name_the_hand_only_when_nothing_else_works(ctest_t *test) {
    for (uint8_t reason = POSTING_ALERT_REASON_EVENT; reason <= POSTING_ALERT_REASON_EVENT_HIDDEN; reason++) {
        live_words_case item = {.reason = reason, .post_state = EDITORIAL_POST_STALE_STATE, .can_delete = 1};
        CHECK(test, strstr(live_says(item), "by hand") == NULL);
        CHECK(test, strstr(live_room, "call withdraw to take it down") != NULL);
        item.can_delete = 0;
        CHECK(test, strstr(live_says(item), "this channel cannot ") != NULL);
        CHECK(test, strstr(live_room, "remove it by hand in the channel and call withdraw") != NULL);
        CHECK_EQ_STR(test, live_words_action(&item), reason == POSTING_ALERT_REASON_EVENT ? "show" : "withdraw");
    }
}

static void t_live_words_cover_only_a_changed_event(ctest_t *test) {
    CHECK(test, live_words_covers(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_EVENT));
    CHECK(test, live_words_covers(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_EVENT_HIDDEN));
    CHECK(test, !live_words_covers(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_EVENT_HIDDEN + 1u));
    CHECK(test, !live_words_covers(POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_REASON_ADDRESS));
    CHECK(test, !live_words_covers(POSTING_ALERT_PUB_ATTENTION, 1u));
    CHECK(test, !live_words_covers(POSTING_ALERT_POST_MISSED, POSTING_ALERT_REASON_EVENT));
}

CTEST_SUITE("live_words",
            {"lead_to_the_new_version", t_live_words_lead_to_the_new_version},
            {"name_the_hand_only_when_nothing_else_works", t_live_words_name_the_hand_only_when_nothing_else_works},
            {"cover_only_a_changed_event", t_live_words_cover_only_a_changed_event})
