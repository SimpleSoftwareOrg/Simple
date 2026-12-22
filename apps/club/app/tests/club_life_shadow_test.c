#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_google.h"
#include "apps/club/app/tests/club_life_shadow.h"
#include "ctest/ctest.h"

enum {
    SHADOW_NEXT_FIRST = 11,
    SHADOW_NEXT_LAST = 15,
    SHADOW_FIRST_SEND_DAY = 18,
    SHADOW_LATE_S = 60,
    SHADOW_KEPT = 3,
    SHADOW_ANSWER = 4096
};

static const uint32_t shadow_kept[SHADOW_KEPT] = {12, 16, 23};
static char shadow_before[SHADOW_KEPT][SHADOW_ANSWER];

static void shadow_nothing_left(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_google.posts + club_life_google.others, 0);
}

static void shadow_sent(ctest_t *test, uint32_t count, const char *title) {
    const club_life_google_post *last = &club_life_google.made[count - 1u];
    int64_t noon = HOSTSIM_WALL_START + (int64_t)(SHADOW_FIRST_SEND_DAY + count - 1u) * CLUB_LIFE_DAY_S + CLUB_LIFE_SHADOW_NOON_S;
    CHECK_EQ_U64(test, club_life_google.posts, count);
    CHECK(test, strstr(last->body, title) != NULL);
    CHECK(test, last->wall_s >= noon && last->wall_s <= noon + SHADOW_LATE_S);
}

static void club_life_shadow_two_weeks_and_two_updates_change_no_draft(ctest_t *test) {
    CHECK(test, club_life_shadow_first_day());
    for (uint32_t index = 0; index < SHADOW_KEPT; index++) {
        CHECK(test, club_life_day_show(shadow_kept[index]));
        (void)snprintf(shadow_before[index], sizeof shadow_before[index], "%s", club_life_reply());
    }
    CHECK(test, club_life_shadow_two_weeks());
    for (uint32_t index = 0; index < SHADOW_KEPT; index++) {
        CHECK(test, club_life_day_show(shadow_kept[index]));
        CHECK_EQ_STR(test, club_life_reply(), shadow_before[index]);
    }
    shadow_nothing_left(test);
}

static void shadow_approve_next_week(ctest_t *test) {
    for (uint32_t number = SHADOW_NEXT_FIRST; number <= SHADOW_NEXT_LAST; number++) {
        CHECK(test, club_life_day_approve(number));
    }
}

static void club_life_shadow_switched_on_only_the_next_post_leaves(ctest_t *test) {
    uint32_t gone = 1;
    CHECK(test, club_life_shadow_first_day() && club_life_shadow_two_weeks());
    shadow_nothing_left(test);
    CHECK(test, club_life_shadow_switch_on());
    CHECK_EQ_U64(test, club_life_google.posts, 0);
    shadow_approve_next_week(test);
    CHECK(test, club_life_shadow_past_noon(SHADOW_FIRST_SEND_DAY));
    shadow_sent(test, 1, "\"title\":\"Night 11\"");
    CHECK(test, club_life_shadow_start_with_keys());
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK_EQ_U64(test, club_life_google.posts, 1);
    CHECK(test, club_life_shadow_past_noon(SHADOW_FIRST_SEND_DAY + 1u));
    shadow_sent(test, 2, "\"title\":\"Night 12\"");
    CHECK(test, club_life_list_count("alerts", "kind=post_gone", &gone));
    CHECK_EQ_U64(test, gone, 0);
}

CTEST_SUITE("club_life_shadow",
            {"two_weeks_and_two_updates_change_no_draft", club_life_shadow_two_weeks_and_two_updates_change_no_draft},
            {"switched_on_only_the_next_post_leaves", club_life_shadow_switched_on_only_the_next_post_leaves})
