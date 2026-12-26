#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/posts_kit.h"
#include "ctest/ctest.h"

enum { POSTS_HELD_LINES = 1024, POSTS_HELD_STOPS = 3, POSTS_HELD_HOURS = 4, POSTS_HELD_SOON_S = 10800, POSTS_HELD_HOUR_MS = 3600000, POSTS_HELD_BROKEN = 99 };

typedef struct posts_held_stop {
    const char *off;
    const char *again;
    const char *words;
} posts_held_stop;

static const posts_held_stop posts_held_stops[POSTS_HELD_STOPS] = {
    {"\"action\":\"switch_set\",\"channel\":1,\"enabled\":false", "\"action\":\"switch_set\",\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true",
     " is switched off."},
    {"\"action\":\"channel_set\",\"channel\":1,\"mode\":1,\"enabled\":false,\"lang_count\":1,\"name\":\"tg_main\"",
     "\"action\":\"channel_set\",\"channel\":1,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"tg_main\"", " is disabled."},
    {"\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":false,\"text_max_chars\":2200,"
     "\"image_rule\":1,\"langs\":[\"en\"],\"name\":\"tg_main\"",
     "\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,\"text_max_chars\":2200,"
     "\"image_rule\":1,\"langs\":[\"en\"],\"name\":\"tg_main\"", " is disabled."}};
static char posts_held_lines[POSTS_HELD_LINES];

static bool posts_held_open(void) {
    const int written = snprintf(posts_held_lines, sizeof posts_held_lines, "PAGE_BLOCKS=on\n%s", keys_kit_lines);
    return written > 0 && (size_t)written < sizeof posts_held_lines && posts_kit_club(posts_held_lines);
}

static bool posts_held_call(const char *words) {
    return keys_kit_call("caller01", "posting", words) && strstr(keys_kit_reply, "efused") == NULL;
}

static bool posts_held_way(posts_kit_which which, const char *words) {
    return posts_kit_look_at(which, "page01") && page_kit_says(words);
}

static bool posts_held_ways(const char *approve, const char *send) {
    return posts_held_way(POSTS_KIT_WAITING, approve) && posts_held_way(POSTS_KIT_NOT_SENT, send);
}

static bool posts_held_rights(const char *role, bool may_approve) {
    static const char *const wanted[] = {"\"action\":\"approvers_set\",\"person\":1,\"enabled\":false",
                                         "\"action\":\"approvers_set\",\"person\":1,\"enabled\":true"};
    return posts_kit_role(role) && posts_held_call(wanted[may_approve ? 1 : 0]);
}

static const char posts_held_yes[] = "I want to approve it.";
static const char posts_held_no_yes[] = "Give me the approver right in posting.";

static void t_who_may_not_approve_is_told_so_and_is_refused(ctest_t *test) {
    CHECK(test, posts_held_open() && posts_held_ways(posts_held_yes, "Send the post"));
    CHECK(test, posts_held_rights("2", false));
    CHECK(test, posts_held_ways(posts_held_no_yes, "To send it after all you need the approver right in posting.") && !page_kit_says("Send the post"));
    CHECK(test, posts_held_way(POSTS_KIT_WAITING, "You may read posts, but not approve them yet.") && !page_kit_says(posts_held_yes));
    CHECK(test, !posts_kit_plan(POSTS_KIT_WAITING, POSTS_HELD_SOON_S));
    CHECK(test, strstr(keys_kit_reply, "efused") != NULL);
}

static void t_a_reader_is_told_every_right_he_lacks(ctest_t *test) {
    CHECK(test, posts_held_open() && posts_held_rights("1", false));
    CHECK(test, posts_held_ways(posts_held_no_yes, "Give me the role of an editor and the approver right in posting."));
    CHECK(test, posts_held_rights("1", true));
    CHECK(test, posts_held_ways(posts_held_yes, "Give me the role of an editor in posting."));
    CHECK(test, posts_held_rights("2", true) && posts_held_ways(posts_held_yes, "Send the post"));
    CHECK(test, posts_kit_plan(POSTS_KIT_WAITING, POSTS_HELD_SOON_S));
}

static uint32_t posts_held_sent_in(uint32_t hours) {
    const uint32_t before = keys_kit_sent.posts;
    for (uint32_t hour = 0; hour < hours; hour++) {
        if (hostsim_run_for(&clubd_kit_sim, POSTS_HELD_HOUR_MS) != HOSTSIM_RUNNING) return POSTS_HELD_BROKEN;
    }
    return keys_kit_sent.posts - before;
}

static bool posts_held_held(const char *words) {
    if (!posts_kit_look("/posts", "page01") || !page_kit_says(words) || !page_kit_says("Does not go out: ")) return false;
    return posts_held_way(POSTS_KIT_WAITING, words) && page_kit_says("Planned for") && !page_kit_says("Goes out");
}

static bool posts_held_goes(void) {
    if (!posts_kit_look("/posts", "page01") || page_kit_says("Does not go out")) return false;
    return posts_held_way(POSTS_KIT_WAITING, "Goes out") && !page_kit_says("Does not go out");
}

static void posts_held_check_stop(ctest_t *test, uint32_t which) {
    const posts_held_stop *stop = &posts_held_stops[which];
    CHECK(test, posts_held_open() && posts_kit_plan(POSTS_KIT_WAITING, POSTS_HELD_SOON_S) && posts_held_goes());
    CHECK(test, posts_held_call(stop->off) && posts_held_held(stop->words));
    CHECK(test, posts_held_call(stop->again) && posts_held_goes());
    CHECK_EQ_U64(test, posts_held_sent_in(POSTS_HELD_HOURS), 1u);
}

static void posts_held_check_kept(ctest_t *test, uint32_t which) {
    CHECK(test, posts_held_open() && posts_kit_plan(POSTS_KIT_WAITING, POSTS_HELD_SOON_S) && posts_held_call(posts_held_stops[which].off));
    CHECK(test, posts_held_held(posts_held_stops[which].words));
    CHECK_EQ_U64(test, posts_held_sent_in(POSTS_HELD_HOURS), 0u);
}

static void t_a_switch_off_and_on_again(ctest_t *test) {
    posts_held_check_stop(test, 0u);
}

static void t_a_channel_disabled_and_enabled_again(ctest_t *test) {
    posts_held_check_stop(test, 1u);
}

static void t_a_description_disabled_and_enabled_again(ctest_t *test) {
    posts_held_check_stop(test, 2u);
}

static void t_a_switch_that_stays_off_sends_nothing(ctest_t *test) {
    posts_held_check_kept(test, 0u);
}

static void t_a_disabled_channel_sends_nothing(ctest_t *test) {
    posts_held_check_kept(test, 1u);
}

static void t_a_disabled_description_sends_nothing(ctest_t *test) {
    posts_held_check_kept(test, 2u);
}

CTEST_SUITE("clubd_page_posts_held", {"who_may_not_approve_is_told_so_and_is_refused", t_who_may_not_approve_is_told_so_and_is_refused},
            {"a_reader_is_told_every_right_he_lacks", t_a_reader_is_told_every_right_he_lacks},
            {"a_switch_off_and_on_again", t_a_switch_off_and_on_again},
            {"a_channel_disabled_and_enabled_again", t_a_channel_disabled_and_enabled_again},
            {"a_description_disabled_and_enabled_again", t_a_description_disabled_and_enabled_again},
            {"a_switch_that_stays_off_sends_nothing", t_a_switch_that_stays_off_sends_nothing},
            {"a_disabled_channel_sends_nothing", t_a_disabled_channel_sends_nothing},
            {"a_disabled_description_sends_nothing", t_a_disabled_description_sends_nothing})
