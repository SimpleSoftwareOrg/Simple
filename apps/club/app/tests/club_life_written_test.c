#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { WRITTEN_LONG_S = 2700, WRITTEN_WORDS = 1501, WRITTEN_CALL = 2048 };

static const char written_words[] = "Words by hand";
static char written_post[CLUB_LIFE_POST_CHARS];
static char written_call[WRITTEN_CALL];

static bool written_compose(const char *text) {
    static const char before[] = "post: ";
    (void)snprintf(written_call, sizeof written_call,
                   "\"action\":\"compose\",\"key\":\"written\",\"channel\":3,\"lang\":\"en\",\"brand\":1,"
                   "\"start_utc\":%lld,\"text\":\"%s\"", (long long)(club_life_wall() + CLUB_LIFE_DAY_S), text);
    if (!club_life_call("posting", written_call) || strstr(club_life_reply(), before) == NULL) return false;
    memset(written_post, 0, sizeof written_post);
    memcpy(written_post, strstr(club_life_reply(), before) + strlen(before), sizeof written_post - 1u);
    return true;
}

static void written_planned(ctest_t *test) {
    CHECK(test, club_life_twins_open(CLUB_LIFE_TWINS_GOOGLE) && written_compose(written_words));
    CHECK(test, club_life_show(written_post));
    CHECK(test, strstr(club_life_reply(), "button: none (a written post has none; Google archives") != NULL);
    CHECK(test, club_life_approve(written_post));
}

static void club_life_written_google_goes_out_without_a_button(ctest_t *test) {
    written_planned(test);
    CHECK(test, club_life_schedule(written_post, CLUB_LIFE_TWINS_SOON_S) && club_life_pass(WRITTEN_LONG_S));
    CHECK_EQ_U64(test, club_life_google.posts, 1);
    CHECK(test, strstr(club_life_google.made[0].body, "\"topicType\":\"STANDARD\"") != NULL);
    CHECK(test, strstr(club_life_google.made[0].body, written_words) != NULL);
    CHECK(test, strstr(club_life_google.made[0].body, "\"event\"") == NULL);
    CHECK(test, strstr(club_life_google.made[0].body, "callToAction") == NULL);
    CHECK(test, club_life_pass(2u * CLUB_LIFE_DAY_S));
    CHECK_EQ_U64(test, club_life_google.posts, 1);
    CHECK(test, !club_life_told("\"action\":\"alerts\"", "written by a person"));
}

static void club_life_written_google_a_lost_answer_is_left_to_a_person(ctest_t *test) {
    written_planned(test);
    club_life_google.lose_posts = 1;
    CHECK(test, club_life_schedule(written_post, CLUB_LIFE_TWINS_SOON_S) && club_life_pass(2u * CLUB_LIFE_DAY_S));
    CHECK_EQ_U64(test, club_life_google.posts, 1);
    CHECK_EQ_U64(test, club_life_google.deletes, 0);
    CHECK(test, club_life_told("\"action\":\"alerts\"", "kind=pub_wait"));
    CHECK(test, strstr(club_life_reply(), "the channel's answer was lost; the post may be online") != NULL);
}

static void club_life_written_google_a_text_too_long_is_refused(ctest_t *test) {
    static char text[WRITTEN_WORDS + 1];
    memset(text, 'a', WRITTEN_WORDS);
    CHECK(test, club_life_twins_open(CLUB_LIFE_TWINS_GOOGLE));
    CHECK(test, !written_compose(text));
    CHECK(test, strstr(club_life_reply(), "the channel allows 1500") != NULL);
    CHECK(test, club_life_pass(WRITTEN_LONG_S));
    CHECK_EQ_U64(test, club_life_google.posts, 0);
}

CTEST_SUITE("club_life_written",
            {"google_goes_out_without_a_button", club_life_written_google_goes_out_without_a_button},
            {"google_a_lost_answer_is_left_to_a_person", club_life_written_google_a_lost_answer_is_left_to_a_person},
            {"google_a_text_too_long_is_refused", club_life_written_google_a_text_too_long_is_refused})
