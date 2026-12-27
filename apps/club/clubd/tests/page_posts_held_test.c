#include <stdio.h>
#include <stdlib.h>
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

static const char held_no_del[] = "\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,"
                                  "\"text_max_chars\":2200,\"image_rule\":1,\"langs\":[\"en\"],\"name\":\"tg_main\",\"flags\":0";
static const char *const HELD_NAMES[] = {"Owner Example", "Bar Example", "Door Example", "Coat Example", "caller0", "page01"};
static char held_ids[12][POSTS_KIT_DIGITS + 1];
static char held_saved[PAGE_KIT_REPLY_BYTES];
static char held_args[384];
static char held_hash[65];
static char held_rest[128];

static bool held_copy_id(const char *mark, char out[POSTS_KIT_DIGITS + 1]) {
    const char *place = strstr(keys_kit_reply, mark);
    if (place == NULL || strspn(place + strlen(mark), "0123456789abcdef") < POSTS_KIT_DIGITS) return false;
    memcpy(out, place + strlen(mark), POSTS_KIT_DIGITS);
    out[POSTS_KIT_DIGITS] = '\0';
    return true;
}

static bool held_open_no_del(void) {
    const int written = snprintf(posts_held_lines, sizeof posts_held_lines, "PAGE_BLOCKS=on\n%s", keys_kit_lines);
    if (written <= 0 || (size_t)written >= sizeof posts_held_lines || !page_kit_start(posts_held_lines)) return false;
    if (!page_kit_club() || !keys_kit_channel_ready()) return false;
    return posts_held_call("\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,\"dst_start_month\":3,"
                           "\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1") &&
           posts_held_call(held_no_del) && keys_kit_change("PUT", "", keys_kit_first) == 200;
}

static bool held_make_post(uint32_t idx, int64_t day_off, const char *text) {
    const long long start = (long long)(hostsim_wall_ms(&clubd_kit_sim) / 1000) + day_off * 86400;
    (void)snprintf(held_args, sizeof held_args,
                   "\"action\":\"compose\",\"key\":\"held-%u\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,\"text\":\"%s\"",
                   (unsigned)idx, start, text);
    return keys_kit_call("caller01", "posting", held_args) && held_copy_id("post: ", held_ids[idx]);
}

static bool held_post_act(const char *action, const char *post_id, const char *rest) {
    (void)snprintf(held_args, sizeof held_args, "\"action\":\"%s\",\"post_id\":\"%s\"%s", action, post_id, rest);
    return keys_kit_call("caller01", "posting", held_args);
}

static bool held_send_and_withdraw(uint32_t idx) {
    const char *place;
    if (!held_make_post(idx, (int64_t)idx + 2, "Old online post.")) return false;
    if (!held_post_act("show", held_ids[idx], "")) return false;
    place = strstr(keys_kit_reply, "content_hash: ");
    if (place == NULL || strspn(place + 14, "0123456789abcdef") < 64) return false;
    memcpy(held_hash, place + 14, 64);
    held_hash[64] = '\0';
    (void)snprintf(held_rest, sizeof held_rest, ",\"content_hash\":\"%s\"", held_hash);
    if (!held_post_act("approve", held_ids[idx], held_rest)) return false;
    (void)snprintf(held_rest, sizeof held_rest, ",\"due_utc\":%lld", (long long)(hostsim_wall_ms(&clubd_kit_sim) / 1000) + 120);
    if (!held_post_act("schedule", held_ids[idx], held_rest)) return false;
    if (!posts_kit_run(12u, 60000u)) return false;
    return held_post_act("withdraw", held_ids[idx], "");
}

static bool held_parse_next(char list_name[32], char after[POSTS_KIT_DIGITS + 1], uint32_t *rest_out) {
    const char *show = strstr(page_kit_reply, "\"Show ");
    const char *list_at = strstr(page_kit_reply, "\"list\":\"");
    const char *after_at = list_at == NULL ? NULL : strstr(list_at, "\"after\":\"");
    size_t list_len;
    if (show == NULL || list_at == NULL || after_at == NULL) return false;
    *rest_out = (uint32_t)strtoul(show + 6, NULL, 10);
    list_len = strcspn(list_at + 8, "\"");
    if (list_len >= 32u || strspn(after_at + 9, "0123456789abcdef") < POSTS_KIT_DIGITS) return false;
    memcpy(list_name, list_at + 8, list_len);
    list_name[list_len] = '\0';
    memcpy(after, after_at + 9, POSTS_KIT_DIGITS);
    after[POSTS_KIT_DIGITS] = '\0';
    return true;
}

static uint32_t held_mark_ids(ctest_t *test, uint32_t total, uint8_t *seen, uint32_t *got) {
    const char *cursor = page_kit_reply;
    uint32_t on_page = 0u;
    while ((cursor = strstr(cursor, "\"open\":\"/posts/")) != NULL) {
        cursor += 15;
        on_page += 1u;
        for (uint32_t idx = 0u; idx < total; idx++) {
            if (strncmp(cursor, held_ids[idx], POSTS_KIT_DIGITS) != 0) continue;
            CHECK_EQ_U64(test, seen[idx], 0u);
            seen[idx] = 1u;
            *got += 1u;
        }
    }
    return on_page;
}

static void held_seed_batch(ctest_t *test, uint32_t left_num, uint32_t wait_num) {
    CHECK(test, held_open_no_del());
    for (uint32_t idx = 0u; idx < left_num; idx++) CHECK(test, held_send_and_withdraw(idx));
    for (uint32_t idx = 0u; idx < wait_num; idx++) CHECK(test, held_make_post(left_num + idx, 10 + (int64_t)idx, "Waiting post."));
}

static void held_walk_count(ctest_t *test, uint32_t left_num, uint32_t wait_num) {
    const uint32_t total = left_num + wait_num;
    uint8_t seen[12] = {0};
    uint32_t got = 0u;
    uint32_t all_rows = 0u;
    uint32_t first_rest = 0u;
    uint32_t first_rows = 0u;
    char addr[96] = "/posts";
    held_seed_batch(test, left_num, wait_num);
    for (uint32_t turn = 0u; turn <= total + 3u; turn++) {
        char list_name[32];
        char after[POSTS_KIT_DIGITS + 1];
        uint32_t rest = 0u;
        CHECK(test, posts_kit_look(addr, "page01"));
        all_rows += held_mark_ids(test, total, seen, &got);
        if (turn == 0u) first_rows = all_rows;
        if (!held_parse_next(list_name, after, &rest)) break;
        if (turn == 0u) first_rest = rest;
        (void)snprintf(addr, sizeof addr, "/posts?after=%s.%s", list_name, after);
    }
    CHECK_EQ_U64(test, got, total);
    CHECK_EQ_U64(test, first_rest, all_rows - first_rows);
}

static void t_still_online_small_counts(ctest_t *test) {
    static const uint32_t counts[4] = {0u, 1u, 5u, 6u};
    for (uint32_t idx = 0u; idx < 4u; idx++) held_walk_count(test, counts[idx], 0u);
}

static void t_still_online_eight_and_waiting(ctest_t *test) {
    held_walk_count(test, 8u, 0u);
    held_walk_count(test, 8u, 2u);
}

static void held_open_viewer_club(ctest_t *test) {
    const int written = snprintf(posts_held_lines, sizeof posts_held_lines,
                                 "PAGE_BLOCKS=on\nPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n%s", keys_kit_lines);
    CHECK(test, written > 0 && (size_t)written < sizeof posts_held_lines);
    CHECK(test, page_kit_start(posts_held_lines));
    CHECK(test, page_kit_club());
    CHECK(test, keys_kit_channel_ready());
    CHECK(test, posts_held_call(held_no_del));
    CHECK(test, posts_held_call("\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,\"dst_start_month\":3,"
                                "\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1"));
    CHECK_EQ_U64(test, keys_kit_change("PUT", "", keys_kit_first), 200u);
}

static void held_check_no_words(ctest_t *test, const char *token, const char *hidden) {
    CHECK(test, posts_kit_look("/posts", token));
    CHECK(test, !page_kit_says("still online"));
    CHECK(test, !page_kit_says(hidden));
}

static void t_staff_and_viewer_and_repeat_looks(ctest_t *test) {
    held_open_viewer_club(test);
    for (uint32_t idx = 0u; idx < 6u; idx++) CHECK(test, held_send_and_withdraw(idx));
    CHECK(test, posts_kit_look("/posts", "page01"));
    memcpy(held_saved, page_kit_reply, sizeof held_saved);
    CHECK(test, posts_kit_look("/posts", "page01"));
    CHECK_EQ_STR(test, page_kit_reply, held_saved);
    held_check_no_words(test, "page02", held_ids[0]);
    CHECK(test, posts_kit_role("0"));
    held_check_no_words(test, "page01", held_ids[0]);
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    CHECK(test, posts_kit_look("/posts", "service_reader"));
    CHECK(test, page_kit_says("Taken back, but still online"));
    for (size_t index = 0; index < sizeof HELD_NAMES / sizeof HELD_NAMES[0]; index++) CHECK(test, !page_kit_says(HELD_NAMES[index]));
}

CTEST_SUITE("clubd_page_posts_held", {"who_may_not_approve_is_told_so_and_is_refused", t_who_may_not_approve_is_told_so_and_is_refused},
            {"a_reader_is_told_every_right_he_lacks", t_a_reader_is_told_every_right_he_lacks},
            {"a_switch_off_and_on_again", t_a_switch_off_and_on_again},
            {"a_channel_disabled_and_enabled_again", t_a_channel_disabled_and_enabled_again},
            {"a_description_disabled_and_enabled_again", t_a_description_disabled_and_enabled_again},
            {"a_switch_that_stays_off_sends_nothing", t_a_switch_that_stays_off_sends_nothing},
            {"a_disabled_channel_sends_nothing", t_a_disabled_channel_sends_nothing},
            {"a_disabled_description_sends_nothing", t_a_disabled_description_sends_nothing},
            {"still_online_small_counts", t_still_online_small_counts},
            {"still_online_eight_and_waiting", t_still_online_eight_and_waiting},
            {"staff_and_viewer_and_repeat_looks", t_staff_and_viewer_and_repeat_looks})
