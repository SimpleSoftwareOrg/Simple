#include <stdio.h>

#include "apps/club/app/tests/club_life_kit.h"
#include "apps/club/app/tests/club_life_play.h"
#include "ctest/ctest.h"

static void club_life_late_open(ctest_t *test, uint32_t gap_s) {
    static char channel[512];
    CHECK(test, club_life_start(CLUB_LIFE_HAS_KEY));
    for (uint32_t number = 0; number < CLUB_LIFE_SETUP_CALLS; number++) {
        CHECK(test, club_life_setup(number));
    }
    (void)snprintf(channel, sizeof channel,
                   "\"action\":\"channel_desc_set\",\"channel\":10,\"mode\":1,\"outcome_class\":2,\"service\":1,"
                   "\"enabled\":true,\"langs\":[\"en\"],\"name\":\"telegram_test\",\"flags\":3,\"text_max_chars\":4096,"
                   "\"caption_max_chars\":1024,\"image_rule\":1,\"image_max\":1,\"min_gap_s\":%u", (unsigned)gap_s);
    CHECK(test, club_life_call("posting", channel));
    CHECK(test, club_life_switch(true));
}

static void club_life_late_plan(ctest_t *test, uint32_t count) {
    char key[16];
    char post[CLUB_LIFE_POST_CHARS];
    for (uint32_t number = 1; number <= count; number++) {
        (void)snprintf(key, sizeof key, "wait-%02u", (unsigned)number);
        CHECK(test, club_life_compose(key, CLUB_LIFE_DAY_S, post));
        CHECK(test, club_life_approve(post));
        CHECK(test, club_life_schedule(post, 600));
    }
}

static void club_life_late_a_gap_holds_after_the_stop(ctest_t *test) {
    club_life_late_open(test, 600);
    club_life_telegram.side = CLUB_LIFE_SIDE_401;
    club_life_late_plan(test, 3);
    CHECK(test, club_life_pass(900));
    CHECK_EQ_U64(test, club_life_telegram.sends, 1);
    club_life_telegram.side = CLUB_LIFE_SIDE_WELL;
    CHECK(test, club_life_switch(true));
    CHECK(test, club_life_pass(1800));
    CHECK_EQ_U64(test, club_life_telegram.sends, 4);
    CHECK(test, club_life_telegram.asked[2].true_ms - club_life_telegram.asked[1].true_ms >= 599000);
    CHECK(test, club_life_telegram.asked[3].true_ms - club_life_telegram.asked[2].true_ms >= 599000);
}

static void club_life_late_seventy_waiting_posts_all_leave(ctest_t *test) {
    club_life_late_open(test, 0);
    club_life_telegram.side = CLUB_LIFE_SIDE_401;
    club_life_late_plan(test, 70);
    CHECK(test, club_life_pass(900));
    CHECK_EQ_U64(test, club_life_telegram.sends, 1);
    club_life_telegram.side = CLUB_LIFE_SIDE_WELL;
    CHECK(test, club_life_switch(true));
    CHECK(test, club_life_pass(1200));
    CHECK_EQ_U64(test, club_life_telegram.sends, 71);
}

static void club_life_late_refused_key_repaired_a_day_later(ctest_t *test) {
    CHECK_EQ_STR(test, club_life_play(&(club_life_row){{SIDE_SAYS_401, POST_NOW, QUIET_DAY}}), "");
}

CTEST_SUITE("club_life_late",
            {"refused_key_repaired_a_day_later", club_life_late_refused_key_repaired_a_day_later},
            {"a_gap_holds_after_the_stop", club_life_late_a_gap_holds_after_the_stop},
            {"seventy_waiting_posts_all_leave", club_life_late_seventy_waiting_posts_all_leave})
