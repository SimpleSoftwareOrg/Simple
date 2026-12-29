#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/posts_kit.h"
#include "ctest/ctest.h"

enum {
    NEVER_LINES = 1024,
    NEVER_HOURS = 4,
    NEVER_IN_S = 10800,
    NEVER_HOUR_MS = 3600000,
    NEVER_MINUTE_MS = 60000,
    NEVER_SOON_S = 120,
    NEVER_AHEAD_S = 432000,
    NEVER_BROKEN = 99,
    NEVER_ANSWERS_CUT = 3,
    NEVER_HOLDS_CUT = 3
};

static uint32_t never_sent_in_hours(void) {
    const uint32_t before = keys_kit_sent.posts;
    return posts_kit_run(NEVER_HOURS, NEVER_HOUR_MS) ? keys_kit_sent.posts - before : NEVER_BROKEN;
}

static bool never_refused_page(void) {
    return posts_kit_fact("unsaid", "refused") && posts_kit_fact("state", "not_sent");
}

typedef struct never_answer {
    const char *sent;
    const char *seen;
    bool stops;
    uint8_t reserved[7];
} never_answer;

static const never_answer never_answers[] = {{"Bad Request: CHAT_ADMIN_REQUIRED now", "ADMIN", .stops = false},
                                             {"chat_write_forbidden for this one", "forbidden", .stops = true},
                                             {"Q_Z", "Q Z", .stops = false},
                                             {"Forbidden: bot action=none was kicked", "kicked", .stops = false},
                                             {"0123456789abcdef0123456789abcdef is wrong here", "wrong here", .stops = false},
                                             {"\\u0417\\u0430\\u043f_\\u0440\\u0435", "\u0417\u0430\u043f", .stops = false},
                                             {"nope", "nope", .stops = false}};

static bool never_answered(const char *words) {
    static char answer[256];
    bool ran;
    const int written = snprintf(answer, sizeof answer, "{\"ok\":false,\"error_code\":400,\"description\":\"%s\"}", words);
    if (written <= 0 || (size_t)written >= sizeof answer || !posts_kit_open(0u)) return false;
    keys_kit_sent.wrong = answer;
    ran = posts_kit_plan(POSTS_KIT_WAITING, NEVER_SOON_S) && posts_kit_run(12u, NEVER_MINUTE_MS);
    keys_kit_sent.wrong = NULL;
    return ran;
}

static bool never_seen(const char *words) {
    if (!posts_kit_look("/posts", "page01") || page_kit_says(words)) return false;
    return posts_kit_look_at(POSTS_KIT_WAITING, "page01") && !page_kit_says(words);
}

static bool never_of_the_post(const char *action) {
    char words[160];
    (void)snprintf(words, sizeof words, "\"action\":\"%s\",\"post_id\":\"%s\"", action, posts_kit_numbers[POSTS_KIT_WAITING]);
    return posts_kit_call(words);
}

static void never_answer_judged(ctest_t *test, const never_answer *answer) {
    CHECK(test, never_answered(answer->sent));
    CHECK(test, posts_kit_look("/posts", "page01") && posts_kit_fact_of(posts_kit_numbers[POSTS_KIT_WAITING], "unsaid", answer->stops ? "usual" : "refused"));
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01"));
    CHECK(test, answer->stops ? posts_kit_fact("state", "stopped") : never_refused_page());
    CHECK(test, never_seen(answer->seen));
}

static void t_a_rewritten_answer_never_stands_there(ctest_t *test) {
    for (size_t index = 0; index < NEVER_ANSWERS_CUT; index++) never_answer_judged(test, &never_answers[index]);
}

static void t_a_strange_answer_never_stands_there(ctest_t *test) {
    for (size_t index = NEVER_ANSWERS_CUT; index < sizeof never_answers / sizeof *never_answers; index++) {
        never_answer_judged(test, &never_answers[index]);
    }
}

static void t_what_becomes_of_a_refused_post_repeats_nothing(ctest_t *test) {
    CHECK(test, never_answered("Bad Request: CHAT_ADMIN_REQUIRED now"));
    CHECK(test, posts_kit_call("\"action\":\"switch_set\",\"channel\":1,\"enabled\":false"));
    CHECK(test, never_seen("ADMIN"));
    CHECK(test, never_of_the_post("withdraw") && never_seen("ADMIN"));
    CHECK(test, posts_kit_run(NEVER_HOURS, NEVER_HOUR_MS) && never_seen("ADMIN"));
}

typedef struct never_hold {
    const char *change;
    uint32_t after_s;
    uint32_t minutes;
} never_hold;

static const char never_no_address[] = "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":1,\"destinations\":[]";
static const never_hold never_holds[] = {
    {"\"action\":\"switch_set\",\"channel\":1,\"enabled\":false", NEVER_SOON_S, 12u},
    {"\"action\":\"switch_set\",\"channel\":1,\"enabled\":false", NEVER_IN_S, 1u},
    {"\"action\":\"channel_set\",\"channel\":1,\"mode\":1,\"enabled\":false,\"lang_count\":1,\"name\":\"tg_main\"", NEVER_SOON_S, 12u},
    {"\"action\":\"channel_set\",\"channel\":1,\"mode\":2,\"enabled\":true,\"lang_count\":1,\"name\":\"tg_main\"", NEVER_SOON_S, 12u},
    {"\"action\":\"channel_set\",\"channel\":1,\"mode\":3,\"enabled\":true,\"lang_count\":1,\"name\":\"tg_main\"", NEVER_SOON_S, 12u},
    {never_no_address, NEVER_IN_S, 1u}};

static bool never_held(const never_hold *hold) {
    return posts_kit_open(hold->after_s) && posts_kit_call(hold->change) && posts_kit_run(hold->minutes, NEVER_MINUTE_MS);
}

static void never_hold_judged(ctest_t *test, const never_hold *hold) {
    CHECK(test, never_held(hold));
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01") && !posts_kit_fact("leaves", "goes"));
}

static void t_only_what_goes_out_says_so(ctest_t *test) {
    for (size_t index = 0; index < NEVER_HOLDS_CUT; index++) never_hold_judged(test, &never_holds[index]);
}

static void t_what_a_person_sends_does_not_say_goes_out(ctest_t *test) {
    for (size_t index = NEVER_HOLDS_CUT; index < sizeof never_holds / sizeof *never_holds; index++) never_hold_judged(test, &never_holds[index]);
}

static bool never_quiet(void) {
    char words[120];
    const long long today = (long long)((hostsim_wall_ms(&clubd_kit_sim) / 1000 + 7200) / 86400);
    for (long long day = today; day < today + 2; day++) {
        (void)snprintf(words, sizeof words, "\"action\":\"rule_set\",\"kind\":\"quiet_date_add\",\"local_day\":%lld", day);
        if (!posts_kit_call(words)) return false;
    }
    return posts_kit_run(1u, NEVER_MINUTE_MS);
}

static void t_a_quiet_day_does_not_say_goes_out(ctest_t *test) {
    CHECK(test, posts_kit_open(NEVER_IN_S) && never_quiet());
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01") && !posts_kit_fact("leaves", "goes") && posts_kit_fact("leaves", "planned"));
}

static bool never_club_without_a_key(void) {
    static char lines[NEVER_LINES];
    char words[320];
    const char *place;
    const int written = snprintf(lines, sizeof lines, "PAGE_BLOCKS=on\n%s", keys_kit_lines);
    if (written <= 0 || (size_t)written >= sizeof lines || !page_kit_start(lines) || !page_kit_club() || !keys_kit_channel_ready()) return false;
    (void)snprintf(words, sizeof words, "\"action\":\"compose\",\"key\":\"nokey\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,"
                                        "\"text\":\"Never had a key for this one.\"", (long long)(hostsim_wall_ms(&clubd_kit_sim) / 1000) + NEVER_AHEAD_S);
    if (!keys_kit_call("caller01", "posting", words)) return false;
    place = strstr(keys_kit_reply, "post: ");
    if (place == NULL) return false;
    (void)snprintf(posts_kit_numbers[POSTS_KIT_WAITING], sizeof posts_kit_numbers[0], "%.32s", place + 6);
    return posts_kit_plan(POSTS_KIT_WAITING, NEVER_IN_S);
}

static void t_a_key_that_nobody_told_here_is_not_known(ctest_t *test) {
    CHECK(test, never_club_without_a_key() && posts_kit_look_at(POSTS_KIT_WAITING, "page01"));
    CHECK(test, posts_kit_fact("way_out", "unchecked") && !posts_kit_fact("leaves", "goes"));
    CHECK_EQ_U64(test, never_sent_in_hours(), 0u);
}

static void t_who_may_not_approve_is_not_told_to(ctest_t *test) {
    CHECK(test, posts_kit_open(NEVER_IN_S) && posts_kit_call(never_no_address) && posts_kit_run(1u, NEVER_MINUTE_MS));
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01") && page_kit_says("then call schedule"));
    CHECK(test, posts_kit_call("\"action\":\"approvers_set\",\"person\":1,\"enabled\":false"));
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01"));
    CHECK(test, !page_kit_says("approve it again") && !page_kit_says("call schedule"));
}

static const char never_no_del[] = "\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,"
                                   "\"text_max_chars\":2200,\"image_rule\":1,\"langs\":[\"en\"],\"name\":\"tg_main\",\"flags\":0";
static const char never_can_del[] = "\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,"
                                    "\"text_max_chars\":2200,\"image_rule\":1,\"langs\":[\"en\"],\"name\":\"tg_main\",\"flags\":3";
static const char never_still_del[] = "\"what\":\"left\"";
static char never_ids[12][POSTS_KIT_DIGITS + 1];
static char never_args[384];
static char never_hash[65];
static char never_rest[128];
static char never_list_name[32];
static char never_after[POSTS_KIT_DIGITS + 1];
static char never_addr[96];

static bool never_copy_hex(const char *mark, char out[POSTS_KIT_DIGITS + 1]) {
    const char *place = strstr(keys_kit_reply, mark);
    if (place == NULL || strspn(place + strlen(mark), "0123456789abcdef") < POSTS_KIT_DIGITS) return false;
    memcpy(out, place + strlen(mark), POSTS_KIT_DIGITS);
    out[POSTS_KIT_DIGITS] = '\0';
    return true;
}

static bool never_compose_id(const char *key, int64_t day_off, const char *text, char out[POSTS_KIT_DIGITS + 1]) {
    const long long start = (long long)(hostsim_wall_ms(&clubd_kit_sim) / 1000) + day_off * 86400;
    (void)snprintf(never_args, sizeof never_args,
                   "\"action\":\"compose\",\"key\":\"%s\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,\"text\":\"%s\"",
                   key, start, text);
    return keys_kit_call("caller01", "posting", never_args) && never_copy_hex("post: ", out);
}

static bool never_post_cmd(const char *action, const char *post_id, const char *rest) {
    (void)snprintf(never_args, sizeof never_args, "\"action\":\"%s\",\"post_id\":\"%s\"%s", action, post_id, rest);
    return keys_kit_call("caller01", "posting", never_args);
}

static bool never_approve_id(const char *post_id) {
    const char *place;
    if (!never_post_cmd("show", post_id, "")) return false;
    place = strstr(keys_kit_reply, "content_hash: ");
    if (place == NULL || strspn(place + 14, "0123456789abcdef") < 64) return false;
    memcpy(never_hash, place + 14, 64);
    never_hash[64] = '\0';
    (void)snprintf(never_rest, sizeof never_rest, ",\"content_hash\":\"%s\"", never_hash);
    return never_post_cmd("approve", post_id, never_rest);
}

static bool never_plan_id(const char *post_id, uint32_t after_s) {
    if (!never_approve_id(post_id)) return false;
    (void)snprintf(never_rest, sizeof never_rest, ",\"due_utc\":%lld", (long long)(hostsim_wall_ms(&clubd_kit_sim) / 1000) + after_s);
    return never_post_cmd("schedule", post_id, never_rest);
}

static bool never_open_plain(const char *desc) {
    static char lines[NEVER_LINES];
    const int written = snprintf(lines, sizeof lines, "PAGE_BLOCKS=on\n%s", keys_kit_lines);
    if (written <= 0 || (size_t)written >= sizeof lines || !page_kit_start(lines)) return false;
    if (!page_kit_club() || !keys_kit_channel_ready()) return false;
    return posts_kit_call("\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,\"dst_start_month\":3,"
                          "\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1") &&
           posts_kit_call(desc) && keys_kit_change("PUT", "", keys_kit_first) == 200;
}

static bool never_parse_next(char list_out[32], char after_out[POSTS_KIT_DIGITS + 1], uint32_t *rest_out) {
    const char *list_at = strstr(page_kit_reply, "\"list\":\"");
    const char *after_at = list_at == NULL ? NULL : strstr(list_at, "\"after\":\"");
    size_t list_len;
    if (list_at == NULL || after_at == NULL) return false;
    *rest_out = posts_kit_rest();
    if (*rest_out == 0u) return false;
    list_len = strcspn(list_at + 8, "\"");
    if (list_len >= 32u || strspn(after_at + 9, "0123456789abcdef") < POSTS_KIT_DIGITS) return false;
    memcpy(list_out, list_at + 8, list_len);
    list_out[list_len] = '\0';
    memcpy(after_out, after_at + 9, POSTS_KIT_DIGITS);
    after_out[POSTS_KIT_DIGITS] = '\0';
    return true;
}

static bool never_resolve_first(const char *outcome) {
    char pub[POSTS_KIT_DIGITS + 1];
    char args[160];
    if (!keys_kit_call("caller01", "posting", "\"action\":\"alerts\"") || !never_copy_hex("action=resolve pub_id=", pub)) return false;
    (void)snprintf(args, sizeof args, "\"action\":\"resolve\",\"pub_id\":\"%s\",\"outcome\":\"%s\"", pub, outcome);
    return keys_kit_call("caller01", "posting", args);
}

static bool never_send_lost(const char *post_id) {
    bool ran;
    keys_kit_sent.lost = true;
    ran = never_plan_id(post_id, NEVER_SOON_S) && posts_kit_run(12u, NEVER_MINUTE_MS);
    keys_kit_sent.lost = false;
    return ran;
}

static const char *never_first_open(void) {
    return strstr(page_kit_reply, "\"to_post\":\"/posts/");
}

static bool never_first_is(const char *post_id) {
    const char *first = never_first_open();
    return first != NULL && strncmp(first + sizeof "\"to_post\":\"/posts/" - 1u, post_id, POSTS_KIT_DIGITS) == 0;
}

static void never_collect_page_ids(ctest_t *test, uint32_t total, uint8_t *seen, uint32_t *got) {
    const char *cursor = page_kit_reply;
    while ((cursor = strstr(cursor, "\"to_post\":\"/posts/")) != NULL) {
        cursor += sizeof "\"to_post\":\"/posts/" - 1u;
        for (uint32_t idx = 0u; idx < total; idx++) {
            if (strncmp(cursor, never_ids[idx], POSTS_KIT_DIGITS) != 0) continue;
            CHECK_EQ_U64(test, seen[idx], 0u);
            seen[idx] = 1u;
            *got += 1u;
        }
    }
}

static uint32_t never_count_open(void) {
    uint32_t on_page = 0u;
    const char *cursor = page_kit_reply;
    while ((cursor = strstr(cursor, "\"to_post\":\"/posts/")) != NULL) {
        cursor += sizeof "\"to_post\":\"/posts/" - 1u;
        on_page += 1u;
    }
    return on_page;
}

static void never_seed_waiting(ctest_t *test, uint32_t count) {
    for (uint32_t idx = 0u; idx < count; idx++) {
        (void)snprintf(never_rest, sizeof never_rest, "wait-%u", idx);
        CHECK(test, never_compose_id(never_rest, (int64_t)idx + 2, "Waiting post here.", never_ids[idx]));
    }
}

static void never_check_posts_says(ctest_t *test, const char *first, const char *second, bool want_second) {
    CHECK(test, posts_kit_look("/posts", "page01"));
    CHECK(test, page_kit_says(first));
    CHECK(test, page_kit_says(second) == want_second);
}

static uint32_t never_step_page(ctest_t *test, uint32_t total, uint8_t *seen, uint32_t *got) {
    uint32_t on_page;
    CHECK(test, posts_kit_look(never_addr, "page01"));
    on_page = never_count_open();
    never_collect_page_ids(test, total, seen, got);
    return on_page;
}

static bool never_after_turn(ctest_t *test, uint32_t turn, uint32_t *first_rest, bool resolve_first) {
    uint32_t rest = 0u;
    if (!never_parse_next(never_list_name, never_after, &rest)) return false;
    if (turn == 0u) *first_rest = rest;
    if (turn == 0u && resolve_first) CHECK(test, never_resolve_first("online"));
    (void)snprintf(never_addr, sizeof never_addr, "/posts?after=%s.%s", never_list_name, never_after);
    return true;
}

static void never_walk_all_pages(ctest_t *test, uint32_t total, const char *first_id, bool resolve_first) {
    uint8_t seen[12] = {0};
    uint32_t got = 0u;
    uint32_t all_rows = 0u;
    uint32_t first_rows = 0u;
    uint32_t first_rest = 0u;
    (void)snprintf(never_addr, sizeof never_addr, "/posts");
    for (uint32_t turn = 0u; turn < 8u; turn++) {
        const uint32_t on_page = never_step_page(test, total, seen, &got);
        all_rows += on_page;
        if (turn == 0u) {
            CHECK(test, never_first_is(first_id));
            first_rows = on_page;
        }
        if (!never_after_turn(test, turn, &first_rest, resolve_first)) break;
    }
    CHECK_EQ_U64(test, got, total);
    if (!resolve_first) CHECK_EQ_U64(test, first_rest, all_rows - first_rows);
}

static void t_lost_post_with_moved_night_stands_first(ctest_t *test) {
    CHECK(test, never_open_plain(never_no_del));
    never_seed_waiting(test, 7u);
    CHECK(test, never_compose_id("lost-far", 20, "Far lost post.", never_ids[7]));
    CHECK(test, never_send_lost(never_ids[7]));
    CHECK(test, never_compose_id("lost-mid", 15, "Mid lost post.", never_ids[8]));
    CHECK(test, never_send_lost(never_ids[8]));
    never_walk_all_pages(test, 9u, never_ids[8], false);
}

static void t_not_sure_becomes_sure_between_pages(ctest_t *test) {
    CHECK(test, never_open_plain(never_no_del));
    never_seed_waiting(test, 6u);
    CHECK(test, never_compose_id("doubt-one", 14, "First doubt post.", never_ids[6]));
    CHECK(test, never_send_lost(never_ids[6]));
    CHECK(test, never_compose_id("doubt-two", 18, "Second doubt post.", never_ids[7]));
    CHECK(test, never_send_lost(never_ids[7]));
    never_walk_all_pages(test, 8u, never_ids[6], true);
}

static void never_prepare_sent(ctest_t *test, const char *desc, const char *key, char post_id[POSTS_KIT_DIGITS + 1]) {
    CHECK(test, never_open_plain(desc));
    CHECK(test, never_compose_id(key, 1, "First text.", post_id));
    CHECK(test, never_plan_id(post_id, NEVER_SOON_S));
    CHECK(test, posts_kit_run(12u, NEVER_MINUTE_MS));
}

static void t_taken_back_still_online_with_new_text(ctest_t *test) {
    char post_id[POSTS_KIT_DIGITS + 1];
    never_prepare_sent(test, never_no_del, "tb-1", post_id);
    CHECK(test, never_post_cmd("withdraw", post_id, ""));
    never_check_posts_says(test, never_still_del, never_still_del, true);
    CHECK(test, never_post_cmd("edit", post_id, ",\"text\":\"Second text here.\""));
    never_check_posts_says(test, "\"state\":\"needs_a_yes\"", never_still_del, true);
    CHECK(test, never_approve_id(post_id));
    never_check_posts_says(test, "\"state\":\"no_time_yet\"", never_still_del, true);
    CHECK(test, never_resolve_first("not_online"));
    never_check_posts_says(test, "/posts", never_still_del, false);
}

static void t_channel_that_can_delete_says_nothing(ctest_t *test) {
    char post_id[POSTS_KIT_DIGITS + 1];
    never_prepare_sent(test, never_can_del, "cd-1", post_id);
    CHECK(test, never_post_cmd("withdraw", post_id, ""));
    CHECK(test, posts_kit_run(4u, NEVER_MINUTE_MS));
    CHECK(test, never_post_cmd("edit", post_id, ",\"text\":\"Second text here.\""));
    never_check_posts_says(test, "\"state\":\"needs_a_yes\"", never_still_del, false);
    CHECK(test, never_approve_id(post_id));
    never_check_posts_says(test, "\"state\":\"no_time_yet\"", never_still_del, false);
}

CTEST_SUITE("clubd_page_posts_never", {"a_rewritten_answer_never_stands_there", t_a_rewritten_answer_never_stands_there},
            {"a_strange_answer_never_stands_there", t_a_strange_answer_never_stands_there},
            {"what_becomes_of_a_refused_post_repeats_nothing", t_what_becomes_of_a_refused_post_repeats_nothing},
            {"only_what_goes_out_says_so", t_only_what_goes_out_says_so},
            {"what_a_person_sends_does_not_say_goes_out", t_what_a_person_sends_does_not_say_goes_out},
            {"a_quiet_day_does_not_say_goes_out", t_a_quiet_day_does_not_say_goes_out},
            {"a_key_that_nobody_told_here_is_not_known", t_a_key_that_nobody_told_here_is_not_known},
            {"who_may_not_approve_is_not_told_to", t_who_may_not_approve_is_not_told_to},
            {"lost_post_with_moved_night_stands_first", t_lost_post_with_moved_night_stands_first},
            {"not_sure_becomes_sure_between_pages", t_not_sure_becomes_sure_between_pages},
            {"taken_back_still_online_with_new_text", t_taken_back_still_online_with_new_text},
            {"channel_that_can_delete_says_nothing", t_channel_that_can_delete_says_nothing})
