#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/tests/posts_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum {
    COUNT_ARENA = 524288,
    COUNT_LINES = 1024,
    COUNT_ARGS = 512,
    COUNT_TARGET = 256,
    COUNT_EXTRA_POSTS = 7,
    COUNT_DAY_S = 86400,
    COUNT_WAIT_KEY = 81,
    COUNT_UNSENT_KEY = 84
};

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char count_arena_bytes[COUNT_ARENA];
static char count_lines[COUNT_LINES];
static char count_args[COUNT_ARGS];
static char count_target[COUNT_TARGET];
static char count_extra_id[POSTS_KIT_DIGITS + 1];

static bool count_open_posts(void) {
    int written = snprintf(count_lines, sizeof count_lines, "PAGE_BLOCKS=on\n%s", keys_kit_lines);
    return written > 0 && (size_t)written < sizeof count_lines && posts_kit_club(count_lines);
}

static bool count_open_quiet_posts(void) {
    int written = snprintf(count_lines, sizeof count_lines, "PAGE_BLOCKS=on\n%s", keys_kit_lines);
    if (written <= 0 || (size_t)written >= sizeof count_lines || !page_kit_start(count_lines)) return false;
    if (!keys_kit_call("caller01", "people", "\"action\":\"update\",\"person\":1,\"name\":\"Owner Example\"")) return false;
    if (!keys_kit_call("caller01", "people", "\"action\":\"update\",\"person\":2,\"name\":\"Bar Example\"")) return false;
    if (!keys_kit_channel_ready() || keys_kit_change("PUT", "", keys_kit_first) != 200) return false;
    return keys_kit_call("caller01", "posting",
                         "\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,\"dst_start_month\":3,"
                         "\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1") &&
           strstr(keys_kit_reply, "efused") == NULL;
}

static bool count_compose_extra(uint32_t number) {
    long long start = (long long)(hostsim_wall_ms(&clubd_kit_sim) / 1000) + (long long)(number + 5u) * COUNT_DAY_S;
    (void)snprintf(count_args, sizeof count_args,
                   "\"action\":\"compose\",\"key\":\"extra-%u\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,"
                   "\"text\":\"Extra post %u.\"",
                   (unsigned)number, start, (unsigned)number);
    return keys_kit_call("caller01", "posting", count_args) && strstr(keys_kit_reply, "post: ") != NULL;
}

static bool count_take_first_extra(void) {
    const char *place = strstr(keys_kit_reply, "post: ");
    if (place == NULL || strspn(place + 6, "0123456789abcdef") < POSTS_KIT_DIGITS) return false;
    memcpy(count_extra_id, place + 6, POSTS_KIT_DIGITS);
    count_extra_id[POSTS_KIT_DIGITS] = '\0';
    return true;
}

static bool count_approve_extra(void) {
    char hash[65];
    const char *place;
    (void)snprintf(count_args, sizeof count_args, "\"action\":\"show\",\"post_id\":\"%s\"", count_extra_id);
    if (!keys_kit_call("caller01", "posting", count_args)) return false;
    place = strstr(keys_kit_reply, "content_hash: ");
    if (place == NULL || strspn(place + 14, "0123456789abcdef") < 64) return false;
    memcpy(hash, place + 14, 64);
    hash[64] = '\0';
    (void)snprintf(count_args, sizeof count_args, "\"action\":\"approve\",\"post_id\":\"%s\",\"content_hash\":\"%s\"", count_extra_id, hash);
    if (!keys_kit_call("caller01", "posting", count_args)) return false;
    (void)snprintf(count_args, sizeof count_args, "\"action\":\"schedule\",\"post_id\":\"%s\",\"due_utc\":%lld", count_extra_id,
                   (long long)(hostsim_wall_ms(&clubd_kit_sim) / 1000) + 2 * COUNT_DAY_S);
    return keys_kit_call("caller01", "posting", count_args);
}

static const json_value_t *count_line_json(uint32_t wanted_line) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    const char *start = page_kit_reply;
    const char *end;
    if (!core_arena_init(&arena, count_arena_bytes, sizeof count_arena_bytes)) return NULL;
    for (uint32_t line = 0; line < wanted_line; line++) {
        start = strchr(start, '\n');
        if (start == NULL) return NULL;
        start++;
    }
    end = strchr(start, '\n');
    core_str_t slice = {.ptr = start, .len = end == NULL ? strlen(start) : (size_t)(end - start)};
    return json_parse(&arena, slice, NULL, (json_output_t){&root, NULL}) == JSON_OK ? root : NULL;
}

static const char *count_block_text(uint32_t key) {
    static char field[32];
    static char held[32];
    const json_value_t *line = count_line_json(1);
    const json_value_t *body = json_obj_get(line, core_str_from_cstr("createSurface"));
    const json_value_t *data = json_obj_get(body, core_str_from_cstr("dataModel"));
    const json_value_t *entry;
    const json_value_t *value;
    core_str_t text = {0};
    (void)snprintf(field, sizeof field, "b%u", (unsigned)key);
    entry = json_obj_get(data, core_str_from_cstr(field));
    value = json_obj_get(entry, core_str_from_cstr("_count"));
    if (value == NULL || !json_get_str(value, &text)) return "<missing>";
    if (text.len >= sizeof held) return "<long>";
    memcpy(held, text.ptr, text.len);
    held[text.len] = '\0';
    return held;
}

static size_t count_stay_rows(uint32_t key) {
    static char wanted[16];
    core_str_t path = {0};
    (void)snprintf(wanted, sizeof wanted, "/b%u", (unsigned)key);
    for (uint32_t index = 1; index < 8; index++) {
        const json_value_t *line = count_line_json(index);
        const json_value_t *upd = json_obj_get(line, core_str_from_cstr("updateDataModel"));
        if (upd == NULL || !json_get_str(json_obj_get(upd, core_str_from_cstr("path")), &path)) continue;
        if (!core_str_eq(path, core_str_from_cstr(wanted))) continue;
        const json_value_t *posts = json_obj_get(json_obj_get(upd, core_str_from_cstr("value")), core_str_from_cstr("posts"));
        return json_len(json_obj_get(posts, core_str_from_cstr("rows")));
    }
    return 0;
}

static bool count_build_holds(char *into, size_t capacity) {
    const json_value_t *head = count_line_json(0);
    core_str_t surface = {0};
    core_str_t stamp = {0};
    const json_value_t *weight = json_obj_get(head, core_str_from_cstr("weight"));
    int64_t nums[4] = {0};
    if (!json_get_str(json_obj_get(head, core_str_from_cstr("surface")), &surface)) return false;
    if (!json_get_str(json_obj_get(head, core_str_from_cstr("stamp")), &stamp)) return false;
    if (json_len(weight) != 4) return false;
    for (size_t index = 0; index < 4; index++) {
        if (!json_get_i64(json_at(weight, index), &nums[index])) return false;
    }
    int written = snprintf(into, capacity, "%.*s.%.*s.%lld.%lld.%lld.%lld", (int)surface.len, surface.ptr, (int)stamp.len, stamp.ptr,
                           (long long)nums[0], (long long)nums[1], (long long)nums[2], (long long)nums[3]);
    return written > 0 && (size_t)written < capacity;
}

static const char *count_lead_text(uint32_t key) {
    static char field[32];
    static char held[128];
    const json_value_t *line = count_line_json(1);
    const json_value_t *data = json_obj_get(json_obj_get(line, core_str_from_cstr("createSurface")), core_str_from_cstr("dataModel"));
    core_str_t text = {0};
    (void)snprintf(field, sizeof field, "b%u", (unsigned)key);
    const json_value_t *lead = json_obj_get(json_obj_get(data, core_str_from_cstr(field)), core_str_from_cstr("_lead"));
    if (lead == NULL || json_len(lead) == 0) return "";
    if (!json_get_str(json_obj_get(json_at(lead, 0), core_str_from_cstr("text")), &text)) return "<missing>";
    size_t copy = text.len < sizeof held - 1u ? text.len : sizeof held - 1u;
    memcpy(held, text.ptr, copy);
    held[copy] = '\0';
    return held;
}

static const char *count_stay_lead_text(uint32_t key) {
    static char wanted[16];
    static char held[128];
    core_str_t path = {0};
    core_str_t text = {0};
    (void)snprintf(wanted, sizeof wanted, "/b%u", (unsigned)key);
    for (uint32_t index = 1; index < 8; index++) {
        const json_value_t *upd = json_obj_get(count_line_json(index), core_str_from_cstr("updateDataModel"));
        if (upd == NULL || !json_get_str(json_obj_get(upd, core_str_from_cstr("path")), &path)) continue;
        if (!core_str_eq(path, core_str_from_cstr(wanted))) continue;
        const json_value_t *lead = json_obj_get(json_obj_get(upd, core_str_from_cstr("value")), core_str_from_cstr("_lead"));
        if (lead == NULL || json_len(lead) == 0) return "";
        if (!json_get_str(json_obj_get(json_at(lead, 0), core_str_from_cstr("text")), &text)) return "<missing>";
        size_t copy = text.len < sizeof held - 1u ? text.len : sizeof held - 1u;
        memcpy(held, text.ptr, copy);
        held[copy] = '\0';
        return held;
    }
    return "<missing>";
}

static void t_posts_only_waiting_and_not_sent_get_counts(ctest_t *test) {
    CHECK(test, count_open_posts());
    CHECK(test, posts_kit_look("/posts", "page01"));
    CHECK_EQ_STR(test, count_block_text(COUNT_UNSENT_KEY), "1");
    CHECK(test, strstr(count_lead_text(COUNT_WAIT_KEY), "posts wait") != NULL);
    CHECK(test, !page_kit_says("\"_b81__head\"") && page_kit_says("\"_b84__head\""));
    CHECK(test, !page_kit_says("\"_b82__head\"") && !page_kit_says("\"_b83__head\""));
    CHECK(test, !page_kit_says("\"_b81__count\"") && page_kit_says("\"_b84__count\""));
}

static void t_empty_posts_show_no_number(ctest_t *test) {
    CHECK(test, count_open_quiet_posts());
    CHECK(test, posts_kit_look("/posts", "page01"));
    CHECK_EQ_STR(test, count_block_text(COUNT_UNSENT_KEY), "");
    CHECK_EQ_STR(test, count_lead_text(COUNT_WAIT_KEY), "");
}

static void t_cut_waiting_list_shows_plus(ctest_t *test) {
    CHECK(test, count_open_quiet_posts());
    for (uint32_t index = 0; index < 5; index++) CHECK(test, count_compose_extra(index));
    CHECK(test, posts_kit_look("/posts", "page01"));
    CHECK_EQ_STR(test, count_lead_text(COUNT_WAIT_KEY), "# 5 posts wait");
    CHECK(test, count_compose_extra(5));
    CHECK(test, posts_kit_look("/posts", "page01"));
    CHECK_EQ_STR(test, count_lead_text(COUNT_WAIT_KEY), "# 6 posts wait");
}

static bool count_next_address(void) {
    const char *place = strstr(page_kit_reply, "\"id\":\"press\",\"list\":\"b81\",\"after\":\"");
    if (place == NULL) return false;
    place = strstr(place, "\"after\":\"") + 9;
    (void)snprintf(count_target, sizeof count_target, "/posts?after=b81.%.*s", (int)strcspn(place, "\""), place);
    return true;
}

static void t_a_walk_says_what_one_press_brings_and_counts_from_the_start(ctest_t *test) {
    static const char *const buttons[] = {"\"Show the next 5 of 13\"", "\"Show the next 5 of 8\"", "\"Show 3 more\""};
    CHECK(test, count_open_quiet_posts());
    for (uint32_t index = 0; index < 18; index++) CHECK(test, count_compose_extra(index));
    (void)snprintf(count_target, sizeof count_target, "/posts");
    for (size_t page = 0; page < 4; page++) {
        CHECK(test, posts_kit_look(count_target, "page01"));
        CHECK_EQ_STR(test, count_lead_text(COUNT_WAIT_KEY), "# 18 posts wait");
        if (page < sizeof buttons / sizeof buttons[0]) CHECK(test, page_kit_says(buttons[page]) && count_next_address());
    }
    CHECK(test, !count_next_address());
}

static void t_owner_without_posting_role_gets_no_count_trace(ctest_t *test) {
    CHECK(test, count_open_posts() && posts_kit_role("0"));
    CHECK(test, posts_kit_look("/posts", "page01"));
    CHECK(test, !page_kit_says("\"_count\"") && !page_kit_says("\"_b81__head\"") && !page_kit_says("_b81__count"));
}

static bool count_setup_must_read(void) {
    const knowhow_book *book;
    if (!page_kit_start("PAGE_BLOCKS=on\n") || !page_kit_club()) return false;
    if (!keys_kit_call("caller01", "knowhow", "\"action\":\"create\",\"title\":\"Closing\",\"body\":\"Lock up.\"")) return false;
    book = clubd_page_state(&clubd_kit_sim.memory.pages.ports, "knowhow.book", sizeof(knowhow_book));
    if (book == NULL || book->count != 1) return false;
    (void)snprintf(count_args, sizeof count_args, "\"action\":\"require\",\"everyone\":true,\"article\":%u", (unsigned)book->articles[0].article);
    if (!keys_kit_call("caller01", "knowhow", count_args)) return false;
    (void)snprintf(count_args, sizeof count_args, "\"action\":\"read\",\"article\":%u,\"version\":1", (unsigned)book->articles[0].article);
    return keys_kit_call("caller02", "knowhow", count_args);
}

static const char COUNT_ONE_TO_READ[] = "\"to_read_count\":1";

static void t_two_people_keep_no_count_from_the_first(ctest_t *test) {
    CHECK(test, count_setup_must_read());
    CHECK(test, posts_kit_look("/knowhow", "page01"));
    CHECK(test, page_kit_says(COUNT_ONE_TO_READ));
    CHECK(test, posts_kit_look("/knowhow", "page02"));
    CHECK(test, !page_kit_says("to_read_count\":"));
    CHECK(test, posts_kit_look("/knowhow", "page01"));
    CHECK(test, page_kit_says(COUNT_ONE_TO_READ));
}

static bool count_compose_three(void) {
    return count_open_quiet_posts() && count_compose_extra(0) && count_take_first_extra() && count_compose_extra(1) && count_compose_extra(2);
}

static void t_refresh_in_place_updates_count_and_rows_together(ctest_t *test) {
    static char holds[COUNT_TARGET];
    CHECK(test, count_compose_three());
    CHECK(test, posts_kit_look("/posts", "page01"));
    CHECK(test, page_kit_says("\"how\":\"new\""));
    CHECK_EQ_STR(test, count_lead_text(COUNT_WAIT_KEY), "# 3 posts wait");
    CHECK(test, count_build_holds(holds, sizeof holds));
    CHECK(test, count_approve_extra());
    (void)snprintf(count_target, sizeof count_target, "/look?at=/posts&from=/posts&holds=%s&wide=412&line=38", holds);
    clubd_kit_sim.client_count = 0;
    CHECK_EQ_U64(test, page_kit_get(count_target, "page01"), 200);
    CHECK(test, page_kit_says("\"how\":\"stay\"") && !page_kit_says("\"createSurface\""));
    CHECK_EQ_STR(test, count_stay_lead_text(COUNT_WAIT_KEY), "# 2 posts wait");
    CHECK_EQ_U64(test, count_stay_rows(COUNT_WAIT_KEY), 2);
}

static void t_no_other_page_gets_a_count(ctest_t *test) {
    static const char *const pages[] = {"/", "/nights", "/shifts", "/menu"};
    CHECK(test, count_open_posts());
    for (size_t index = 0; index < sizeof pages / sizeof pages[0]; index++) {
        CHECK(test, posts_kit_look(pages[index], "page01"));
        CHECK(test, !page_kit_says("\"_count\"") && !page_kit_says("__count\""));
    }
}

CTEST_SUITE("clubd_page_posts_count", {"posts_only_waiting_and_not_sent_get_counts", t_posts_only_waiting_and_not_sent_get_counts},
            {"empty_posts_show_no_number", t_empty_posts_show_no_number}, {"cut_waiting_list_shows_plus", t_cut_waiting_list_shows_plus},
            {"a_walk_says_what_one_press_brings_and_counts_from_the_start", t_a_walk_says_what_one_press_brings_and_counts_from_the_start},
            {"owner_without_posting_role_gets_no_count_trace", t_owner_without_posting_role_gets_no_count_trace},
            {"two_people_keep_no_count_from_the_first", t_two_people_keep_no_count_from_the_first},
            {"refresh_in_place_updates_count_and_rows_together", t_refresh_in_place_updates_count_and_rows_together},
            {"no_other_page_gets_a_count", t_no_other_page_gets_a_count})
