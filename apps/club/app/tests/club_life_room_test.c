#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_posting.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum { ROOM_OTHERS = 130, ROOM_EARLY = 20, ROOM_PASS_S = 600, ROOM_LATER_S = 3600, ROOM_SOON_S = 300, ROOM_WORDS = 96 };

static char room_post[CLUB_LIFE_POST_CHARS];
static const char room_full[] = "list of posts is full and does not hold this one";
static const char room_by_hand[] = "correct or delete it there by hand";

static bool room_open(uint8_t channel) {
    if (channel == CLUB_LIFE_TWINS_GOOGLE) return club_life_twins_both();
    return club_life_twins_open(channel);
}

static bool room_write_others(uint32_t late_s) {
    char key[CLUB_LIFE_POST_CHARS];
    char other[CLUB_LIFE_POST_CHARS];
    for (uint32_t number = 0; number < ROOM_OTHERS; number++) {
        (void)snprintf(key, sizeof key, "other-%u", (unsigned)number);
        if (!club_life_compose(key, number < ROOM_EARLY ? CLUB_LIFE_DAY_S : late_s, other)) return false;
    }
    return true;
}

static bool room_publish_others(void) {
    char key[CLUB_LIFE_POST_CHARS];
    char other[CLUB_LIFE_POST_CHARS];
    for (uint32_t number = 0; number < ROOM_OTHERS; number++) {
        (void)snprintf(key, sizeof key, "sent-%u", (unsigned)number);
        if (!club_life_compose(key, CLUB_LIFE_DAY_S, other) || !club_life_approve(other) || !club_life_schedule(other, ROOM_SOON_S)) return false;
    }
    return club_life_pass(ROOM_SOON_S + ROOM_LATER_S);
}

static uint32_t room_edits(void) {
    return club_life_telegram.edits + club_life_google.edits;
}

static uint32_t room_sends(void) {
    return club_life_telegram.sends + club_life_google.posts;
}

static void room_unsent(ctest_t *test, uint8_t channel) {
    CHECK(test, room_open(channel) && club_life_twins_id(CLUB_LIFE_THIS_WEEK, room_post));
    CHECK(test, club_life_twins_plan_in(CLUB_LIFE_LAST_WEEK, ROOM_LATER_S) && club_life_approve(room_post));
    CHECK(test, room_write_others(CLUB_LIFE_DAY_S) && club_life_twins_restart());
    CHECK(test, club_life_pass(ROOM_LATER_S + ROOM_PASS_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
    CHECK(test, club_life_twins_now(CLUB_LIFE_THIS_WEEK) && club_life_pass(ROOM_PASS_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
}

static bool room_live(uint8_t channel) {
    if (!room_open(channel) || !club_life_twins_plan(CLUB_LIFE_THIS_WEEK) || !club_life_pass(ROOM_PASS_S)) return false;
    return club_life_twins_id(CLUB_LIFE_THIS_WEEK, room_post) && club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 1u;
}

static void room_withdrawn(ctest_t *test) {
    CHECK(test, club_life_withdraw(room_post) && club_life_pass(ROOM_PASS_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
}

static void room_corrected(ctest_t *test, uint8_t channel) {
    CHECK(test, room_live(channel) && room_write_others(CLUB_LIFE_DAY_S) && club_life_twins_restart());
    CHECK(test, club_life_twins_rename(CLUB_LIFE_THIS_WEEK) && club_life_pass(ROOM_PASS_S));
    CHECK(test, club_life_approve(room_post) && club_life_pass(ROOM_PASS_S));
    CHECK_EQ_U64(test, room_edits(), 1);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK(test, !club_life_twins_has_old_title(CLUB_LIFE_THIS_WEEK));
    room_withdrawn(test);
}

static bool room_moved_beside_others(uint8_t channel) {
    if (!room_live(channel) || !club_life_twins_move(CLUB_LIFE_THIS_WEEK) || !club_life_pass(ROOM_PASS_S)) return false;
    return room_publish_others() && club_life_twins_restart();
}

static void room_beside_messages(ctest_t *test, uint8_t channel) {
    CHECK(test, room_moved_beside_others(channel));
    CHECK_EQ_U64(test, room_sends(), ROOM_OTHERS + 1u);
    CHECK(test, club_life_twins_draft(CLUB_LIFE_THIS_WEEK, "Band 02 plays later") && club_life_approve(room_post));
    CHECK(test, club_life_pass(ROOM_LATER_S));
    CHECK_EQ_U64(test, room_edits(), 1);
    CHECK_EQ_U64(test, room_sends(), ROOM_OTHERS + 1u);
    CHECK(test, club_life_withdraw(room_post) && club_life_pass(ROOM_PASS_S));
}

static void room_lose_rows(ctest_t *test) {
    uint32_t bytes = 0;
    const void *held = hostsim_state(&club_sim_host, CLUB_POSTING, "posting.content", &bytes);
    posting_content_state *content = NULL;
    CHECK_EQ_U64(test, bytes, sizeof *content);
    memcpy(&content, &held, sizeof held);
    if (content != NULL) memset(content->posts, 0, sizeof content->posts);
}

static void room_refused(ctest_t *test, const char *action, const char *rest) {
    char arguments[ROOM_WORDS + CLUB_LIFE_POST_CHARS];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"%s\",\"post_id\":\"%s\"%s", action, room_post, rest);
    (void)club_life_call("posting", arguments);
    CHECK(test, strstr(club_life_reply(), room_full) != NULL && strstr(club_life_reply(), room_by_hand) != NULL);
}

static void room_still_one(ctest_t *test) {
    CHECK(test, club_life_pass(ROOM_LATER_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK_EQ_U64(test, (uint64_t)club_life_telegram.sends + club_life_google.posts, 1);
    CHECK_EQ_U64(test, room_edits(), 0);
}

static void room_lost(ctest_t *test, uint8_t channel) {
    CHECK(test, room_live(channel) && club_life_pass(ROOM_LATER_S));
    CHECK(test, club_life_twins_rename(CLUB_LIFE_THIS_WEEK));
    room_lose_rows(test);
    CHECK(test, club_life_twins_move(CLUB_LIFE_THIS_WEEK));
    room_refused(test, "show", "");
    CHECK(test, !club_life_approve(room_post));
    (void)club_life_twins_now(CLUB_LIFE_THIS_WEEK);
    room_still_one(test);
    room_refused(test, "edit", ",\"text\":\"Band 02 plays later\"");
    room_refused(test, "withdraw", "");
    room_still_one(test);
}

static void club_life_room_unsent_posts_go_out_on_telegram(ctest_t *test) {
    room_unsent(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_room_unsent_posts_go_out_on_google(ctest_t *test) {
    room_unsent(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_room_a_live_post_is_corrected_on_telegram(ctest_t *test) {
    room_corrected(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_room_a_live_post_is_corrected_on_google(ctest_t *test) {
    room_corrected(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void room_looked_at(ctest_t *test, bool is_gone, uint64_t alerts) {
    CHECK(test, room_live(CLUB_LIFE_TWINS_GOOGLE) && room_write_others(3u * CLUB_LIFE_DAY_S) && club_life_twins_restart());
    club_life_google.made[0].gone = is_gone;
    CHECK(test, club_life_twins_quiet(CLUB_LIFE_DAY_S) && club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "kind=post_gone"), alerts);
    CHECK_EQ_U64(test, club_life_google.posts, 1);
}

static void club_life_room_a_look_confirms_a_post_that_is_there(ctest_t *test) {
    room_looked_at(test, false, 0u);
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "confirmed=1"));
}

static void club_life_room_a_look_still_finds_a_post_gone(ctest_t *test) {
    room_looked_at(test, true, 1u);
}

static void club_life_room_a_confirmed_post_that_goes_later_is_told(ctest_t *test) {
    CHECK(test, room_live(CLUB_LIFE_TWINS_GOOGLE));
    CHECK(test, club_life_twins_quiet(CLUB_LIFE_DAY_S) && club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "confirmed=1"));
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "kind=post_gone"), 0);
    club_life_google.made[0].gone = true;
    CHECK(test, club_life_twins_quiet(CLUB_LIFE_DAY_S) && club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "kind=post_gone"), 1);
}

static void club_life_room_without_its_row_nothing_is_sent_on_telegram(ctest_t *test) {
    room_lost(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_room_without_its_row_nothing_is_sent_on_google(ctest_t *test) {
    room_lost(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_room_beside_many_messages_one_change_on_telegram(ctest_t *test) {
    room_beside_messages(test, CLUB_LIFE_TWINS_TELEGRAM);
    CHECK_EQ_U64(test, club_life_telegram.deletes, 1);
}

static void club_life_room_beside_many_messages_one_change_on_google(ctest_t *test) {
    room_beside_messages(test, CLUB_LIFE_TWINS_GOOGLE);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
}

CTEST_SUITE("club_life_room",
            {"beside_many_messages_one_change_on_telegram", club_life_room_beside_many_messages_one_change_on_telegram},
            {"beside_many_messages_one_change_on_google", club_life_room_beside_many_messages_one_change_on_google},
            {"unsent_posts_go_out_on_telegram", club_life_room_unsent_posts_go_out_on_telegram},
            {"unsent_posts_go_out_on_google", club_life_room_unsent_posts_go_out_on_google},
            {"a_live_post_is_corrected_on_telegram", club_life_room_a_live_post_is_corrected_on_telegram},
            {"a_live_post_is_corrected_on_google", club_life_room_a_live_post_is_corrected_on_google},
            {"a_look_confirms_a_post_that_is_there", club_life_room_a_look_confirms_a_post_that_is_there},
            {"a_look_still_finds_a_post_gone", club_life_room_a_look_still_finds_a_post_gone},
            {"a_confirmed_post_that_goes_later_is_told", club_life_room_a_confirmed_post_that_goes_later_is_told},
            {"without_its_row_nothing_is_sent_on_telegram", club_life_room_without_its_row_nothing_is_sent_on_telegram},
            {"without_its_row_nothing_is_sent_on_google", club_life_room_without_its_row_nothing_is_sent_on_google})
