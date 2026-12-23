#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { EMPTY_ARGUMENTS = 256 };

static const char empty_blob[] =
    ",\"text_blob\":{\"hash\":\"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855\",\"bytes\":0}";
static char empty_post[CLUB_LIFE_POST_CHARS];

static bool empty_open(uint8_t channel) {
    return club_life_begun_unsent(channel) && club_life_twins_id(CLUB_LIFE_THIS_WEEK, empty_post);
}

static bool empty_edit(const char *more) {
    char arguments[EMPTY_ARGUMENTS];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"edit\",\"post_id\":\"%s\"%s", empty_post, more);
    return club_life_call("posting", arguments);
}

static bool empty_is_told(void) {
    if (strstr(club_life_reply(), "blob reference") == NULL && strstr(club_life_reply(), "text") != NULL) return true;
    (void)fprintf(stderr, "answer: %.600s\n", club_life_reply());
    return false;
}

static void empty_is_refused(ctest_t *test, uint8_t channel, const char *more) {
    CHECK(test, empty_open(channel));
    CHECK(test, !empty_edit(more) && empty_is_told());
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "Lineup: Band 02") && club_life_approve(empty_post));
    CHECK(test, club_life_twins_now(CLUB_LIFE_THIS_WEEK) && club_life_begun_settled(1));
}

static bool empty_live_and_renamed(uint8_t channel) {
    if (!club_life_begun_live(channel) || !club_life_twins_id(CLUB_LIFE_THIS_WEEK, empty_post)) return false;
    return club_life_twins_rename(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_TWINS_SOON_S);
}

static void empty_live_post_keeps_its_text(ctest_t *test, uint8_t channel) {
    CHECK(test, empty_live_and_renamed(channel));
    CHECK(test, !empty_edit(",\"text\":\"\"") && empty_is_told());
    CHECK(test, club_life_approve(empty_post) && club_life_begun_settled(1));
    CHECK(test, club_life_begun_edits() == 1u && !club_life_twins_has_old_title(CLUB_LIFE_THIS_WEEK));
}

static void club_life_empty_telegram_a_short_text_still_goes(ctest_t *test) {
    CHECK(test, empty_open(CLUB_LIFE_TWINS_TELEGRAM));
    CHECK(test, empty_edit(",\"text\":\" \\u2764\\ufe0f \"") && club_life_approve(empty_post));
    CHECK(test, club_life_twins_now(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S));
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=live"));
}

static void club_life_empty_telegram_text(ctest_t *test) {
    empty_is_refused(test, CLUB_LIFE_TWINS_TELEGRAM, ",\"text\":\"\"");
}

static void club_life_empty_google_text(ctest_t *test) {
    empty_is_refused(test, CLUB_LIFE_TWINS_GOOGLE, ",\"text\":\"\"");
}

static void club_life_empty_facebook_text(ctest_t *test) {
    empty_is_refused(test, CLUB_LIFE_TWINS_FACEBOOK, ",\"text\":\"\"");
}

static void club_life_empty_telegram_spaces(ctest_t *test) {
    empty_is_refused(test, CLUB_LIFE_TWINS_TELEGRAM, ",\"text\":\"   \"");
}

static void club_life_empty_telegram_line_breaks(ctest_t *test) {
    empty_is_refused(test, CLUB_LIFE_TWINS_TELEGRAM, ",\"text\":\"\\n\\r\\n\\t\"");
}

static void club_life_empty_telegram_no_break_spaces(ctest_t *test) {
    empty_is_refused(test, CLUB_LIFE_TWINS_TELEGRAM, ",\"text\":\"\\u00a0\\u2003\\u3000\"");
}

static void club_life_empty_telegram_invisible_letters(ctest_t *test) {
    empty_is_refused(test, CLUB_LIFE_TWINS_TELEGRAM, ",\"text\":\"\\u200b\\u200e\\u2060\\ufeff\"");
}

static void club_life_empty_telegram_no_text_at_all(ctest_t *test) {
    empty_is_refused(test, CLUB_LIFE_TWINS_TELEGRAM, "");
}

static void club_life_empty_telegram_blob(ctest_t *test) {
    empty_is_refused(test, CLUB_LIFE_TWINS_TELEGRAM, empty_blob);
}

static void club_life_empty_telegram_live_post_keeps_its_text(ctest_t *test) {
    empty_live_post_keeps_its_text(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_empty_google_live_post_keeps_its_text(ctest_t *test) {
    empty_live_post_keeps_its_text(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_empty_facebook_live_post_keeps_its_text(ctest_t *test) {
    empty_live_post_keeps_its_text(test, CLUB_LIFE_TWINS_FACEBOOK);
}

CTEST_SUITE("club_life_empty",
            {"telegram_text", club_life_empty_telegram_text},
            {"google_text", club_life_empty_google_text},
            {"facebook_text", club_life_empty_facebook_text},
            {"telegram_spaces", club_life_empty_telegram_spaces},
            {"telegram_line_breaks", club_life_empty_telegram_line_breaks},
            {"telegram_no_break_spaces", club_life_empty_telegram_no_break_spaces},
            {"telegram_invisible_letters", club_life_empty_telegram_invisible_letters},
            {"telegram_no_text_at_all", club_life_empty_telegram_no_text_at_all},
            {"telegram_blob", club_life_empty_telegram_blob},
            {"telegram_live_post_keeps_its_text", club_life_empty_telegram_live_post_keeps_its_text},
            {"google_live_post_keeps_its_text", club_life_empty_google_live_post_keeps_its_text},
            {"facebook_live_post_keeps_its_text", club_life_empty_facebook_live_post_keeps_its_text},
            {"telegram_a_short_text_still_goes", club_life_empty_telegram_a_short_text_still_goes})
