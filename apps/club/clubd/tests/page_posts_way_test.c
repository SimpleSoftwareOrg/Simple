#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/posts_kit.h"
#include "ctest/ctest.h"

enum {
    WAY_HOURS = 4,
    WAY_IN_S = 10800,
    WAY_HOUR_MS = 3600000,
    WAY_MINUTE_MS = 60000,
    WAY_SOON_S = 120,
    WAY_PAUSE_SOON_S = 1200,
    WAY_PAUSED_MS = 240000,
    WAY_OK = 200,
    WAY_BROKEN = 99,
    WAY_LINES_BYTES = 8192,
    WAY_FEW = 5,
    WAY_WHILE = 21
};

typedef struct way_row {
    const char *off;
    const char *again;
    const char *words;
    const char *short_words;
} way_row;

static const char way_too_many[] = "{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests: retry after 90000\","
                                   "\"parameters\":{\"retry_after\":90000}}";
static const char way_plain_refusal[] = "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: these are words of the service\"}";
static const char way_enabled[] = "\"action\":\"channel_set\",\"channel\":1,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"tg_main\"";
static const char way_long_enough[] = "\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,"
                                      "\"text_max_chars\":2200,\"image_rule\":1,\"langs\":[\"en\"],\"name\":\"tg_main\"";
static const way_row way_by_hand = {"\"action\":\"channel_set\",\"channel\":1,\"mode\":2,\"enabled\":true,\"lang_count\":1,\"name\":\"tg_main\"", way_enabled,
                                    "Goes out by hand: somebody has to post it.", "Goes out by hand: somebody has to post it."};
static const way_row way_at_the_desk = {
    "\"action\":\"channel_set\",\"channel\":1,\"mode\":3,\"enabled\":true,\"lang_count\":1,\"name\":\"tg_main\"", way_enabled,
    "Goes out at the desk: somebody has to post it.", "Goes out at the desk: somebody has to post it."};
static const way_row way_too_long = {"\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,"
                                     "\"text_max_chars\":10,\"image_rule\":1,\"langs\":[\"en\"],\"name\":\"tg_main\"", way_long_enough,
                                     "Does not go out: its text is longer than ", "Too long"};
static const char way_stopped[] = "{\"id\":\"stopped\",";
static const char way_no_key[] = " bot is missing.";

static uint32_t way_sent_later(void) {
    const uint32_t before = keys_kit_sent.posts;
    return posts_kit_run(WAY_HOURS, WAY_HOUR_MS) ? keys_kit_sent.posts - before : WAY_BROKEN;
}

static bool way_says_both(const char *short_words, const char *words) {
    if (!posts_kit_look("/posts", "page01") || !page_kit_says(short_words)) return false;
    return posts_kit_look_at(POSTS_KIT_WAITING, "page01") && page_kit_says(words) && page_kit_says("Planned for") && !page_kit_says("Goes out\"");
}

static bool way_says(const char *words) {
    return way_says_both(words, words);
}

static bool way_row_says(const way_row *row) {
    return way_says_both(row->short_words, row->words);
}

static bool way_is_plain(void) {
    if (!posts_kit_look("/posts", "page01") || page_kit_says("Does not go out") || page_kit_says("somebody has to post it")) return false;
    return posts_kit_look_at(POSTS_KIT_WAITING, "page01") && page_kit_says("Goes out\"") && !page_kit_says("Planned for");
}

static bool way_runs_again(const char *again) {
    return posts_kit_call(again) && posts_kit_call("\"action\":\"switch_set\",\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true");
}

static void way_check_comes_and_goes(ctest_t *test, const way_row *row) {
    CHECK(test, posts_kit_open(WAY_IN_S) && way_is_plain());
    CHECK(test, posts_kit_call(row->off) && way_row_says(row));
    CHECK(test, way_runs_again(row->again) && way_is_plain());
    CHECK_EQ_U64(test, way_sent_later(), 1u);
}

static void way_check_stays(ctest_t *test, const way_row *row) {
    CHECK(test, posts_kit_open(WAY_IN_S) && posts_kit_call(row->off) && way_row_says(row));
    CHECK_EQ_U64(test, way_sent_later(), 0u);
}

static void t_by_hand_and_back(ctest_t *test) {
    way_check_comes_and_goes(test, &way_by_hand);
}

static void t_by_hand_is_not_sent_by_simple(ctest_t *test) {
    way_check_stays(test, &way_by_hand);
}

static void t_at_the_desk_and_back(ctest_t *test) {
    way_check_comes_and_goes(test, &way_at_the_desk);
}

static void t_at_the_desk_is_not_sent_by_simple(ctest_t *test) {
    way_check_stays(test, &way_at_the_desk);
}

static void t_a_text_too_long_and_back(ctest_t *test) {
    way_check_comes_and_goes(test, &way_too_long);
}

static void t_a_text_too_long_is_not_sent(ctest_t *test) {
    way_check_stays(test, &way_too_long);
}

static bool way_paused(uint32_t after_s) {
    bool ran;
    if (!posts_kit_open(0u) || !posts_kit_plan(POSTS_KIT_WAITING, after_s)) return false;
    keys_kit_sent.wrong = way_too_many;
    ran = posts_kit_plan(POSTS_KIT_EMOJI, WAY_SOON_S) && posts_kit_run(1u, WAY_PAUSED_MS);
    keys_kit_sent.wrong = NULL;
    return ran;
}

static const char *const way_closed[] = {"\"action\":\"switch_set\",\"channel\":1,\"enabled\":false",
                                         "\"action\":\"channel_set\",\"channel\":1,\"mode\":1,\"enabled\":false,\"lang_count\":1,\"name\":\"tg_main\""};

static bool way_long_and_due(const char *closed) {
    if (!posts_kit_open(0u) || !posts_kit_plan(POSTS_KIT_WAITING, WAY_SOON_S)) return false;
    return posts_kit_call(closed) && posts_kit_call(way_too_long.off) && posts_kit_call(closed) && posts_kit_run(WAY_FEW, WAY_MINUTE_MS);
}

static void t_a_text_too_long_behind_a_closed_channel(ctest_t *test) {
    for (size_t index = 0u; index < sizeof way_closed / sizeof way_closed[0]; index++) {
        CHECK(test, posts_kit_open(WAY_IN_S) && posts_kit_call(way_too_long.off) && posts_kit_call(way_closed[index]));
        CHECK(test, way_row_says(&way_too_long));
        CHECK(test, way_long_and_due(way_closed[index]) && way_row_says(&way_too_long));
        CHECK(test, !page_kit_says(way_stopped));
    }
}

static void t_a_text_too_long_without_a_key(ctest_t *test) {
    CHECK(test, posts_kit_open(WAY_IN_S) && posts_kit_call(way_too_long.off) && keys_kit_change("POST", "/remove", "") == WAY_OK);
    CHECK(test, way_row_says(&way_too_long));
}

static void t_a_due_post_without_a_key_is_not_stopped(ctest_t *test) {
    CHECK(test, way_paused(WAY_PAUSE_SOON_S) && keys_kit_change("POST", "/remove", "") == WAY_OK && posts_kit_run(WAY_WHILE, WAY_MINUTE_MS));
    CHECK(test, posts_kit_look("/posts", "page01") && page_kit_says("\"No key\"") && !page_kit_says(way_stopped));
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01") && page_kit_says("\"No key\"") && !page_kit_says(way_stopped));
}

static void t_a_key_removed_and_set_again(ctest_t *test) {
    CHECK(test, posts_kit_open(WAY_IN_S) && way_is_plain());
    CHECK(test, keys_kit_change("POST", "/remove", "") == WAY_OK && way_says(way_no_key));
    CHECK(test, keys_kit_change("PUT", "", keys_kit_first) == WAY_OK && way_is_plain());
    CHECK_EQ_U64(test, way_sent_later(), 1u);
}

static void t_a_key_that_stays_away_sends_nothing(ctest_t *test) {
    CHECK(test, posts_kit_open(WAY_IN_S) && keys_kit_change("POST", "/remove", "") == WAY_OK && way_says(way_no_key));
    CHECK_EQ_U64(test, way_sent_later(), 0u);
}

static void t_a_key_the_service_refuses_stops_the_channel(ctest_t *test) {
    CHECK(test, posts_kit_open(WAY_IN_S));
    keys_kit_sent.refused = "1000000001";
    CHECK(test, posts_kit_plan(POSTS_KIT_EMOJI, WAY_SOON_S) && posts_kit_run(12u, WAY_MINUTE_MS));
    CHECK(test, way_says("Does not go out: ") && page_kit_says(" is stopped."));
    CHECK_EQ_U64(test, way_sent_later(), 0u);
}

static void t_a_pause_makes_it_later(ctest_t *test) {
    CHECK(test, way_paused(WAY_PAUSE_SOON_S) && way_says("Goes out later than planned: ") && page_kit_says(" asked for a pause until Fri 15 Jan, 11:"));
    CHECK_EQ_U64(test, way_sent_later(), 2u);
}

static void t_a_pause_beyond_the_limit_loses_it(ctest_t *test) {
    CHECK(test, way_paused(WAY_PAUSE_SOON_S) && posts_kit_call("\"action\":\"limits_set\",\"missed_limit_s\":600"));
    CHECK(test, way_says("Does not go out: ") && page_kit_says(" asked for a pause that ends too late for it."));
    CHECK_EQ_U64(test, way_sent_later(), 0u);
}

static void t_a_pause_that_is_over_by_then_says_nothing(ctest_t *test) {
    CHECK(test, way_paused(WAY_IN_S) && way_is_plain());
    CHECK_EQ_U64(test, way_sent_later(), 2u);
}

static void way_check_no_reason(ctest_t *test, const char *change) {
    CHECK(test, posts_kit_open(WAY_IN_S) && posts_kit_call(change) && way_is_plain());
    CHECK_EQ_U64(test, way_sent_later(), 1u);
}

static void t_a_route_switched_off_still_sends(ctest_t *test) {
    way_check_no_reason(test, "\"action\":\"route_set\",\"route_id\":1,\"channel\":1,\"brand\":1,\"kind_mask\":1,\"enabled\":false,\"lang\":\"en\"");
}

static void t_another_rule_for_pictures_still_sends(ctest_t *test) {
    way_check_no_reason(test, "\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,"
                              "\"text_max_chars\":2200,\"image_rule\":2,\"langs\":[\"en\"],\"name\":\"tg_main\"");
}

static bool way_refused_page(const char *words) {
    return page_kit_says("Refused by the channel. Ask Claude what the channel answered.") && page_kit_says(words) && !page_kit_says("words of the service");
}

static bool way_refused_row(void) {
    return page_kit_says("Not sent") && page_kit_says(posts_kit_numbers[POSTS_KIT_WAITING]) && !page_kit_says("words of the service");
}

static bool way_open_with_viewer(void) {
    static char lines[WAY_LINES_BYTES];
    const int written = snprintf(lines, sizeof lines, "PAGE_BLOCKS=on\nPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n%s", keys_kit_lines);
    return written > 0 && (size_t)written < sizeof lines && posts_kit_club(lines);
}

static void t_words_of_the_service_never_stand_there(ctest_t *test) {
    CHECK(test, way_open_with_viewer());
    keys_kit_sent.wrong = way_plain_refusal;
    CHECK(test, posts_kit_plan(POSTS_KIT_WAITING, WAY_SOON_S) && posts_kit_run(12u, WAY_MINUTE_MS));
    CHECK(test, posts_kit_look("/posts", "page01") && way_refused_row());
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01") && way_refused_page("Not sent"));
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    CHECK(test, posts_kit_look("/posts", "service_reader") && way_refused_row());
}

CTEST_SUITE("clubd_page_posts_way",
            {"by_hand_and_back", t_by_hand_and_back}, {"by_hand_is_not_sent_by_simple", t_by_hand_is_not_sent_by_simple},
            {"at_the_desk_and_back", t_at_the_desk_and_back}, {"at_the_desk_is_not_sent_by_simple", t_at_the_desk_is_not_sent_by_simple},
            {"a_text_too_long_and_back", t_a_text_too_long_and_back}, {"a_text_too_long_is_not_sent", t_a_text_too_long_is_not_sent},
            {"a_text_too_long_behind_a_closed_channel", t_a_text_too_long_behind_a_closed_channel},
            {"a_text_too_long_without_a_key", t_a_text_too_long_without_a_key},
            {"a_due_post_without_a_key_is_not_stopped", t_a_due_post_without_a_key_is_not_stopped},
            {"a_key_removed_and_set_again", t_a_key_removed_and_set_again}, {"a_key_that_stays_away_sends_nothing", t_a_key_that_stays_away_sends_nothing},
            {"a_key_the_service_refuses_stops_the_channel", t_a_key_the_service_refuses_stops_the_channel},
            {"a_pause_makes_it_later", t_a_pause_makes_it_later}, {"a_pause_beyond_the_limit_loses_it", t_a_pause_beyond_the_limit_loses_it},
            {"a_pause_that_is_over_by_then_says_nothing", t_a_pause_that_is_over_by_then_says_nothing},
            {"a_route_switched_off_still_sends", t_a_route_switched_off_still_sends},
            {"another_rule_for_pictures_still_sends", t_another_rule_for_pictures_still_sends},
            {"words_of_the_service_never_stand_there", t_words_of_the_service_never_stand_there})
