#include "apps/club/clubd/tests/page_press_ask_sheet_kit.h"

#include <stdio.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"

enum { SHEET_KIT_ARENA_BYTES = 262144, SHEET_KIT_FEED_BYTES = 1024, SHEET_KIT_DUE_S = 600 };

sheet_kit_feed sheet_kit_feed_now;
char sheet_kit_show[SHEET_KIT_SHOW_BYTES];
char sheet_kit_lines[SHEET_KIT_LINES_BYTES];
char sheet_kit_answer[SHEET_KIT_ANSWER_BYTES];
char sheet_kit_hash[PAGE_ASK_HASH_HEX + 1];

static const char sheet_kit_club_lines[] =
    "PAGE_BLOCKS=on\nPAGE_PRESS=knowhow,posting\nD1_IMAGE_BASE=https://images.example/club/\n";

static char sheet_kit_args[SHEET_KIT_ARGS_BYTES];
static _Alignas(16) unsigned char sheet_kit_arena[SHEET_KIT_ARENA_BYTES];

static https_outcome sheet_kit_pictures(const https_exchange *given, https_reply *reply) {
    static char body[SHEET_KIT_FEED_BYTES];
    int written = snprintf(body, sizeof body,
                           "{\"success\":true,\"result\":[{\"success\":true,\"results\":[{\"id\":\"e1000000-0000-0000-0000-000000000004\","
                           "\"images\":\"[{\\\"variant\\\":\\\"poster\\\",\\\"storage_path\\\":\\\"%s\\\",\\\"sort_order\\\":0},"
                           "{\\\"variant\\\":\\\"%s\\\",\\\"storage_path\\\":\\\"b.jpg\\\",\\\"sort_order\\\":1}]\"}]}]}",
                           sheet_kit_feed_now.path, sheet_kit_feed_now.variant);
    if (written <= 0 || (size_t)written >= sizeof body || (size_t)written > given->capacity) return HTTPS_TOO_LARGE;
    memcpy(given->answer, body, (size_t)written);
    reply->exchanged = 1u;
    reply->status = 200u;
    reply->body_len = (size_t)written;
    return HTTPS_ANSWERED;
}

static void sheet_kit_patch(unsigned char *answer, size_t len) {
    const size_t span = sheet_kit_feed_now.from == NULL ? 0 : strlen(sheet_kit_feed_now.from);
    for (size_t place = 0; span > 0 && place + span <= len; place++) {
        if (memcmp(answer + place, sheet_kit_feed_now.from, span) == 0) memcpy(answer + place, sheet_kit_feed_now.other, span);
    }
}

static https_outcome sheet_kit_serve(void *context, const https_exchange *given, https_reply *reply) {
    https_outcome outcome;
    (void)context;
    if (core_str_find(given->wire->body, core_str_from_cstr("FROM q")) != CORE_NPOS) return sheet_kit_pictures(given, reply);
    outcome = keys_kit_serve(&keys_kit_sent, given, reply);
    if (outcome == HTTPS_ANSWERED && core_str_find(given->wire->body, core_str_from_cstr("FROM event)")) != CORE_NPOS) {
        sheet_kit_patch(given->answer, reply->body_len);
    }
    return outcome;
}

bool sheet_kit_call(const char *words) {
    return keys_kit_call("caller01", "posting", words);
}

bool sheet_kit_on_post(const char *action, const char *post, const char *more) {
    int written = snprintf(sheet_kit_args, sizeof sheet_kit_args, "\"action\":\"%s\",\"post_id\":\"%s\"%s", action, post, more);
    return written > 0 && (size_t)written < sizeof sheet_kit_args && sheet_kit_call(sheet_kit_args);
}

bool sheet_kit_run(uint64_t milliseconds) {
    return hostsim_run_for(&clubd_kit_sim, milliseconds) == HOSTSIM_RUNNING;
}

static const hostsim_serve_ops sheet_kit_serve_ops = {.serve = sheet_kit_serve};

static bool sheet_kit_watch(void) {
    sheet_kit_feed_now = (sheet_kit_feed){.variant = "wide", .path = "a.jpg"};
    clubd_kit_sim.config.serve = &sheet_kit_serve_ops;
    return sheet_kit_call("\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,"
                          "\"enabled\":true,\"text_max_chars\":8192,\"image_rule\":1,\"flags\":3,\"langs\":[\"en\"],\"name\":\"tg_main\"");
}

bool clubd_sheet_kit_start(void) {
    return page_ask_start(sheet_kit_club_lines) && sheet_kit_watch();
}

bool sheet_kit_start_bare(void) {
    static char lines[SHEET_KIT_ARGS_BYTES];
    int written = snprintf(lines, sizeof lines, "%s%s", sheet_kit_club_lines, keys_kit_lines);
    if (written <= 0 || (size_t)written >= sizeof lines) return false;
    if (!page_kit_start(lines) || !page_kit_club() || !keys_kit_channel_ready()) return false;
    page_ask_install_ports();
    return sheet_kit_call("\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,\"dst_start_month\":3,"
                          "\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1") &&
           sheet_kit_watch();
}

static bool sheet_kit_read_json(const char *reply, const json_value_t **root) {
    static core_arena_t arena;
    CORE_ARENA_START(&arena, sheet_kit_arena);
    return json_parse(&arena, core_str_from_cstr(reply), NULL, (json_output_t){root, NULL}) == JSON_OK;
}

static bool sheet_kit_keep(core_str_t text, char *into, size_t capacity) {
    if (text.len >= capacity) return false;
    memcpy(into, text.ptr, text.len);
    into[text.len] = '\0';
    return true;
}

bool sheet_kit_show_post(const char *post) {
    const json_value_t *root = NULL;
    const char *mark;
    core_str_t text = {0};
    if (!sheet_kit_on_post("show", post, "") || !sheet_kit_read_json(keys_kit_reply, &root)) return false;
    const json_value_t *result = json_obj_get(root, core_str_from_cstr("result"));
    const json_value_t *first = json_at(json_obj_get(result, core_str_from_cstr("content")), 0);
    if (!json_get_str(json_obj_get(first, core_str_from_cstr("text")), &text)) return false;
    if (!sheet_kit_keep(text, sheet_kit_show, sizeof sheet_kit_show)) return false;
    mark = strstr(sheet_kit_show, "content_hash: ");
    if (mark == NULL) return false;
    return sheet_kit_keep((core_str_t){mark + strlen("content_hash: "), PAGE_ASK_HASH_HEX}, sheet_kit_hash, sizeof sheet_kit_hash);
}

static const char *sheet_kit_last_post(const char *end) {
    const char *last = NULL;
    const char *found = strstr(keys_kit_reply, "post ");
    while (found != NULL && found < end) {
        last = found;
        found = strstr(found + 1, "post ");
    }
    return last;
}

bool sheet_kit_find(const char *title, char out_id[POSTS_KIT_DIGITS + 1]) {
    const char *end;
    const char *last;
    if (!sheet_kit_call("\"action\":\"waiting\"")) return false;
    end = strstr(keys_kit_reply, title);
    last = end == NULL ? NULL : sheet_kit_last_post(end);
    if (last == NULL) return false;
    return sheet_kit_keep((core_str_t){last + strlen("post "), POSTS_KIT_DIGITS}, out_id, POSTS_KIT_DIGITS + 1);
}

bool sheet_kit_switch_on(void) {
    return sheet_kit_call("\"action\":\"switch_set\",\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true");
}

bool sheet_kit_event(char out_id[POSTS_KIT_DIGITS + 1]) {
    static const char channel[] =
        "\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":5,\"enabled\":true,"
        "\"text_max_chars\":8192,\"image_rule\":1,\"image_max\":4,\"flags\":35,\"langs\":[\"en\"],\"name\":\"tg_main\"";
    static const char places[] =
        "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":1,\"destinations\":[{\"kind\":1,\"value\":\"-1009998887776\"},"
        "{\"kind\":8,\"value\":\"https://club.example/events/\"}]";
    static const char rhythm[] =
        "\"action\":\"rule_set\",\"kind\":\"cadence\",\"channel\":1,\"lead_s\":86400,\"min_gap_s\":0,\"max_per_day\":3,"
        "\"pref_hour\":10,\"pref_minute\":30,\"quiet_weekdays\":0,\"forbid_prices\":false,\"order_rank\":0";
    if (!sheet_kit_call(channel) || !sheet_kit_call(places) || !sheet_kit_switch_on() || !sheet_kit_run(SHEET_KIT_HOUR_MS)) return false;
    if (!sheet_kit_call(rhythm) || !sheet_kit_run(SHEET_KIT_TWO_MINUTES_MS)) return false;
    return sheet_kit_find("title=Paper Lanterns", out_id);
}

bool sheet_kit_compose(const char *key, const char *text, char out_id[POSTS_KIT_DIGITS + 1]) {
    return page_ask_compose(key, text, out_id);
}

bool sheet_kit_approve(const char *post) {
    char more[PAGE_ASK_HASH_HEX + 32];
    if (!sheet_kit_show_post(post)) return false;
    int written = snprintf(more, sizeof more, ",\"content_hash\":\"%s\"", sheet_kit_hash);
    return written > 0 && (size_t)written < sizeof more && sheet_kit_on_post("approve", post, more);
}

static bool sheet_kit_put(core_buf_t *joined, const json_value_t *value) {
    core_str_t line = {0};
    if (!json_get_str(value, &line)) return false;
    core_buf_put_str(joined, line);
    core_buf_put_str(joined, core_str_from_cstr("|"));
    return true;
}

static bool sheet_kit_put_all(core_buf_t *joined, const json_value_t *rows) {
    if (rows == NULL) return false;
    for (size_t index = 0; index < json_len(rows); index++) {
        if (!sheet_kit_put(joined, json_at(rows, index))) return false;
    }
    return true;
}

static bool sheet_kit_join(const json_value_t *root) {
    core_buf_t joined;
    const json_value_t *text = json_obj_get(root, core_str_from_cstr("text"));
    if (!core_buf_init(&joined, sheet_kit_lines, sizeof sheet_kit_lines - 1u)) return false;
    if (!sheet_kit_put_all(&joined, json_obj_get(root, core_str_from_cstr("lines")))) return false;
    if (text != NULL && !sheet_kit_put(&joined, json_obj_get(text, core_str_from_cstr("words")))) return false;
    if (!sheet_kit_put_all(&joined, json_obj_get(root, core_str_from_cstr("more")))) return false;
    sheet_kit_lines[core_buf_len(&joined)] = '\0';
    return !core_buf_overflow(&joined);
}

bool sheet_kit_ask_seen(const char *post, const char *seen) {
    const json_value_t *root = NULL;
    char number[PAGE_ASK_NUMBER_HEX + 1];
    sheet_kit_lines[0] = '\0';
    if (page_ask_tap_post(post, seen, "page01") != 200u) return false;
    if (!sheet_kit_keep(core_str_from_cstr(page_kit_reply), sheet_kit_answer, sizeof sheet_kit_answer)) return false;
    if (!sheet_kit_read_json(page_kit_reply, &root) || !sheet_kit_join(root)) return false;
    return page_ask_read_number(number) && page_ask_no(number, "page01") == 200u;
}

bool sheet_kit_ask(const char *post) {
    return sheet_kit_show_post(post) && sheet_kit_ask_seen(post, sheet_kit_hash);
}

bool sheet_kit_live_correction(char out_id[POSTS_KIT_DIGITS + 1]) {
    char more[64];
    if (!sheet_kit_compose("correct", "Doors open at nine.", out_id) || !sheet_kit_approve(out_id)) return false;
    int written = snprintf(more, sizeof more, ",\"due_utc\":%lld",
                           (long long)(hostsim_wall_ms(&clubd_kit_sim) / 1000 + SHEET_KIT_DUE_S));
    if (written <= 0 || (size_t)written >= sizeof more || !sheet_kit_on_post("schedule", out_id, more)) return false;
    return sheet_kit_run(SHEET_KIT_HOUR_MS) && sheet_kit_on_post("edit", out_id, ",\"text\":\"Doors open at ten.\"");
}
