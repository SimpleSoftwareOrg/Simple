#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"

enum {
    WEEK_EDITOR = 20,
    WEEK_VIEWER = 21,
    WEEK_STRANGER = 22,
    WEEK_COMPOSE_TOOL = 22,
    WEEK_SHOW_TOOL = 1,
    WEEK_MON_11_UTC = 1799625600,
    WEEK_DAY_S = 86400,
    WEEK_HOUR_S = 3600,
    WEEK_SOFIA_S = 7200
};

static posting_bench week_bench;
static uint64_t week_starts;
static unsigned char week_call_buf[CALL_REQUEST_BYTES + 16384];
static char week_reply[24576];
static char week_saved[24576];
static char week_escaped[2048];
static char week_args[256];
static char week_json[16384];

static bool week_read_reply(bool *is_error) {
    const posting_bench_record *rec = posting_bench_first_kind(&week_bench, EDITORIAL_CALL_REPLY);
    call_reply reply;
    core_buf_t out;
    if (rec == NULL || rec->head.len < sizeof reply) return false;
    memcpy(&reply, rec->payload, sizeof reply);
    *is_error = reply.is_error != 0;
    if (!core_buf_init(&out, week_reply, sizeof week_reply - 1u)) return false;
    if (rows_render(rec->payload + sizeof reply, rec->head.len - CALL_REPLY_BYTES, &out) != ROWS_RENDERED) return false;
    week_reply[out.len] = '\0';
    return true;
}

typedef struct week_chan_cfg {
    uint8_t channel;
    uint8_t service;
    uint16_t text_max;
    uint16_t cap_max;
    uint16_t reserved;
} week_chan_cfg;

typedef struct week_event_cfg {
    uint32_t num;
    int64_t start_utc;
    uint8_t brand;
    uint8_t status;
    const char *title;
    const char *slug;
    uint8_t extra_brands;
} week_event_cfg;

typedef struct week_call_cfg {
    uint32_t person;
    uint8_t caller;
    uint16_t tool;
    const char *args;
} week_call_cfg;

static bool week_call(ctest_t *test, const week_call_cfg *cfg) {
    call_request req;
    size_t args_len = strlen(cfg->args);
    bool is_error = true;
    memset(week_reply, 0, sizeof week_reply);
    memset(&req, 0, sizeof req);
    req.ticket = (call_ticket){.conn = 9000u, .person = cfg->person, .tool = cfg->tool, .caller = cfg->caller};
    req.starts = week_starts;
    req.address = (call_address){.system = 1u, .slot = EDITORIAL_SCOPE};
    req.args_bytes = (uint32_t)args_len;
    memcpy(week_call_buf, &req, sizeof req);
    memcpy(week_call_buf + sizeof req, cfg->args, args_len);
    CHECK_EQ_I64(test, posting_bench_routed(&week_bench, POSTING_FOREIGN_CALL_REQUEST_7, week_call_buf,
                                            (uint32_t)(sizeof req + args_len)), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_bench_count_kind(&week_bench, EDITORIAL_CALL_REPLY), 1);
    CHECK(test, week_read_reply(&is_error));
    return !is_error;
}

static bool week_ask(ctest_t *test, const char *args) {
    week_call_cfg cfg = {.person = WEEK_EDITOR, .caller = CALL_CALLER_PERSON,
                         .tool = WEEK_COMPOSE_TOOL, .args = args};
    return week_call(test, &cfg);
}

static void week_set_zone(ctest_t *test, int32_t offset_s) {
    editorial_rule_zone_set zone = {.std_offset_s = offset_s, .dst_offset_s = offset_s};
    CHECK_EQ_I64(test, posting_bench_step(&week_bench, EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone), EVSTEP_DONE);
}

static void week_set_chan_limits(ctest_t *test, const week_chan_cfg *cfg) {
    unsigned char buf[sizeof(editorial_channel_desc) + 4u];
    editorial_channel_desc desc = {
        .text_max_chars = cfg->text_max, .caption_max_chars = cfg->cap_max, .image_max_bytes = 5242880u,
        .sched_max_s = 86400u, .media_formats = EDITORIAL_MEDIA_JPEG, .image_max = 1u,
        .channel = cfg->channel, .mode = 1u, .outcome_class = 2u, .service = cfg->service,
        .enabled = 1u, .image_rule = EDITORIAL_IMAGE_PUBLIC_HTTPS, .lang_count = 1u,
        .langs = {'e', 'n'}, .name_bytes = 4u};
    memcpy(buf, &desc, sizeof desc);
    memcpy(buf + sizeof desc, "chan", 4u);
    CHECK_EQ_I64(test, posting_bench_step(&week_bench, EDITORIAL_CHANNEL_DESC, buf, sizeof buf), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_plain_rule(&week_bench, cfg->channel, 1u), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&week_bench, cfg->channel, EDITORIAL_ROUTE_ID_OTHER,
                                        "https://club.example.test/e/"), EVSTEP_DONE);
}

static void week_setup(ctest_t *test, uint16_t text_max, uint16_t cap_max) {
    editorial_posting_editor_set editor = {.person = WEEK_EDITOR, .role = 2u};
    editorial_posting_editor_set viewer = {.person = WEEK_VIEWER, .role = 1u};
    ev_started started = {.starts = 1u};
    week_chan_cfg chan_one = {.channel = 1u, .service = 1u, .text_max = text_max, .cap_max = cap_max};
    week_chan_cfg chan_two = {.channel = 2u, .service = 2u, .text_max = text_max, .cap_max = cap_max};
    week_starts = 1u;
    CHECK(test, e2e_open(&week_bench));
    CHECK_EQ_I64(test, posting_bench_step(&week_bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&week_bench, EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor),
                 EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(&week_bench, EDITORIAL_POSTING_EDITOR_SET, &viewer, sizeof viewer),
                 EVSTEP_DONE);
    week_set_zone(test, WEEK_SOFIA_S);
    week_set_chan_limits(test, &chan_one);
    week_set_chan_limits(test, &chan_two);
}

static void week_put_name(ctest_t *test, const uint8_t event_id[16], uint16_t kind, const char *text) {
    unsigned char buf[sizeof(calendar_put_name) + CALENDAR_TEXT_MAX];
    size_t len = strlen(text);
    calendar_put_name row = {.text_bytes = (uint8_t)len};
    memcpy(row.event_id, event_id, 16);
    memcpy(buf, &row, sizeof row);
    memcpy(buf + sizeof row, text, len);
    CHECK_EQ_I64(test, posting_bench_routed(&week_bench, kind, buf, (uint32_t)(sizeof row + len)), EVSTEP_DONE);
}

static void week_add_event(ctest_t *test, const week_event_cfg *cfg) {
    calendar_event_set event = {.start_utc = cfg->start_utc, .end_utc = cfg->start_utc + 4 * WEEK_HOUR_S,
                                .brand = cfg->brand, .status = cfg->status,
                                .extra_brands = cfg->extra_brands};
    posting_bench_id(event.event_id, 0xC1u, cfg->num);
    CHECK_EQ_I64(test, posting_bench_routed(&week_bench, POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event),
                 EVSTEP_DONE);
    if (cfg->title != NULL) week_put_name(test, event.event_id, POSTING_FOREIGN_CALENDAR_EVENT_NAMED, cfg->title);
    if (cfg->slug != NULL) week_put_name(test, event.event_id, POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED, cfg->slug);
}

static void week_seed_mixed(ctest_t *test) {
    int64_t fri_22 = WEEK_MON_11_UTC + 4 * WEEK_DAY_S + 20 * WEEK_HOUR_S;
    int64_t sat_0030 = fri_22 + 2 * WEEK_HOUR_S + 1800;
    int64_t sat_22 = WEEK_MON_11_UTC + 5 * WEEK_DAY_S + 20 * WEEK_HOUR_S;
    int64_t sun_21 = WEEK_MON_11_UTC + 6 * WEEK_DAY_S + 19 * WEEK_HOUR_S;
    const week_event_cfg rows[] = {
        {1u, fri_22, 1u, 1u, "Amber Beats", "amber-beats", 0u},
        {2u, sat_0030, 1u, 1u, "After Hours", "after-hours", 0u},
        {3u, sat_22, 1u, 1u, "Echo Room", "echo-room", 0u},
        {4u, sun_21, 1u, 1u, "Sunday Slow", "sunday-slow", 0u},
        {5u, fri_22 + 3600, 1u, 3u, "Lantern Night", NULL, 0u},
        {6u, sat_22 + 3600, 1u, 0u, "Quiet Hour", NULL, 0u},
        {7u, sun_21 + 3600, 2u, 1u, "Other Club", NULL, 0u}};
    for (size_t idx = 0u; idx < sizeof rows / sizeof rows[0]; idx++) week_add_event(test, &rows[idx]);
}

static void t_week_compose_full_answer_en(ctest_t *test) {
    static const char expected[] =
        "week: Monday, 11 January 2027 to Sunday, 17 January 2027\n"
        "channel: 1 lang=en\n"
        "events: 4\n"
        "length: 298 of 1024\n"
        "form: full\n"
        "not in the text: Lantern Night, Friday 15 January 23:00 (cancelled)\n"
        "not in the text: Quiet Hour, Saturday 16 January 23:00 (not published)\n"
        "not in the text: Other Club, Sunday 17 January 22:00 (another brand)\n"
        "next: nothing is stored. Change the text as you like, then call compose with key, channel, lang, brand, "
        "start_utc and text\n"
        "text:\n"
        "Friday, 15 January\n"
        "22:00 Amber Beats\n"
        "https://club.example.test/e/amber-beats/\n"
        "00:30 (Sat) After Hours\n"
        "https://club.example.test/e/after-hours/\n\n"
        "Saturday, 16 January\n"
        "22:00 Echo Room\n"
        "https://club.example.test/e/echo-room/\n\n"
        "Sunday, 17 January\n"
        "21:00 Sunday Slow\n"
        "https://club.example.test/e/sunday-slow/";
    week_setup(test, 1024u, 512u);
    week_seed_mixed(test);
    CHECK(test, week_ask(test, "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\",\"brand\":1}"));
    CHECK_EQ_STR(test, week_reply, expected);
}

static void t_week_compose_bg_and_no_links(ctest_t *test) {
    week_setup(test, 1024u, 512u);
    week_seed_mixed(test);
    CHECK(test, week_ask(test, "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"bg\",\"brand\":1,\"links\":false}"));
    CHECK(test, strstr(week_reply, "channel: 1 lang=bg\nevents: 4\n") != NULL);
    CHECK(test, strstr(week_reply, "form: full\n") != NULL);
    CHECK(test, strstr(week_reply, "https://") == NULL);
    CHECK(test, strstr(week_reply, "\xD0\x9F\xD0\xB5\xD1\x82\xD1\x8A\xD0\xBA, 15 \xD1\x8F\xD0\xBD\xD1\x83\xD0\xB0\xD1\x80\xD0\xB8\n"
                                   "22:00 Amber Beats\n00:30 (\xD0\xA1\xD1\x8A\xD0\xB1) After Hours") != NULL);
}

static void t_week_compose_picture_and_short_forms(ctest_t *test) {
    week_chan_cfg tiny = {.channel = 1u, .service = 1u, .text_max = 200u, .cap_max = 50u};
    week_setup(test, 200u, 120u);
    week_seed_mixed(test);
    CHECK(test, week_ask(test, "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\",\"brand\":1}"));
    CHECK(test, strstr(week_reply, "form: without links, the text would be too long with them\n") != NULL);
    CHECK(test, strstr(week_reply, "https://") == NULL);
    CHECK(test, week_ask(test,
                         "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"with_picture\":true}"));
    CHECK(test, strstr(week_reply, "length: 113 of 120\nform: short days, without links\n") != NULL);
    CHECK(test, strstr(week_reply, "Sat 16 Jan 00:30 After Hours\n") != NULL);
    week_set_chan_limits(test, &tiny);
    CHECK(test, !week_ask(test,
                          "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"with_picture\":true}"));
    CHECK(test, strstr(week_reply, "over the 50 that this channel takes with a picture.") != NULL);
    CHECK(test, strstr(week_reply, "\ntext:\n") == NULL);
}

static void t_week_compose_night_of_two_brands(ctest_t *test) {
    int64_t fri_22 = WEEK_MON_11_UTC + 4 * WEEK_DAY_S + 20 * WEEK_HOUR_S;
    week_event_cfg joint = {1u, fri_22, 2u, 1u, "Joint Night", NULL, 1u};
    week_event_cfg other = {2u, fri_22 + WEEK_DAY_S, 2u, 1u, "Other Club", NULL, 4u};
    week_setup(test, 1024u, 512u);
    week_add_event(test, &joint);
    week_add_event(test, &other);
    CHECK(test, week_ask(test, "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\",\"brand\":1}"));
    CHECK(test, strstr(week_reply, "22:00 Joint Night") != NULL);
    CHECK(test, strstr(week_reply, "not in the text: Other Club, Saturday 16 January 22:00 (another brand)\n") != NULL);
}

static void t_week_compose_new_year(ctest_t *test) {
    int64_t thu_22 = 1798675200 + 20 * WEEK_HOUR_S;
    week_event_cfg dawn = {1u, thu_22 + 2 * WEEK_HOUR_S + 1800, 1u, 1u, "First Dawn", NULL, 0u};
    week_setup(test, 1024u, 512u);
    simclock_wall_set(&week_bench.clock, 1798452000, 0u);
    week_add_event(test, &dawn);
    CHECK(test, week_ask(test, "{\"week\":\"2026-12-28\",\"channel\":1,\"lang\":\"en\"}"));
    CHECK(test, strstr(week_reply, "week: Monday, 28 December 2026 to Sunday, 3 January 2027\n") != NULL);
    CHECK(test, strstr(week_reply, "Thursday, 31 December\n00:30 (Fri) First Dawn") != NULL);
}

static void t_week_compose_empty_and_cancelled(ctest_t *test) {
    int64_t fri_22 = WEEK_MON_11_UTC + 4 * WEEK_DAY_S + 20 * WEEK_HOUR_S;
    week_event_cfg lantern = {1u, fri_22, 1u, 3u, "Lantern Night", NULL, 0u};
    week_setup(test, 1024u, 512u);
    CHECK(test, !week_ask(test, "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\"}"));
    CHECK(test, strstr(week_reply, "events: 0\nThere are no events in this week.\n") != NULL);
    CHECK(test, strstr(week_reply, "text:") == NULL);
    week_add_event(test, &lantern);
    CHECK(test, !week_ask(test, "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\"}"));
    CHECK(test, strstr(week_reply, "not in the text: Lantern Night, Friday 15 January 22:00 (cancelled)\n") != NULL);
    CHECK(test, strstr(week_reply, "There are no events left in this week (1 cancelled).\n") != NULL);
}

static void t_week_compose_over_ahead_and_bad_date(ctest_t *test) {
    week_setup(test, 1024u, 512u);
    CHECK(test, !week_ask(test, "{\"week\":\"2027-01-04\",\"channel\":1,\"lang\":\"en\"}"));
    CHECK_EQ_STR(test, week_reply,
                 "Refused: this week is already over; its last night was Sunday, 10 January 2027.\n");
    CHECK(test, !week_ask(test, "{\"week\":\"2027-02-30\",\"channel\":1,\"lang\":\"en\"}"));
    CHECK_EQ_STR(test, week_reply, "Refused: week must be a real date written YYYY-MM-DD.\n");
    CHECK(test, !week_ask(test, "{\"week\":\"2028-01-16\",\"channel\":1,\"lang\":\"en\"}"));
    CHECK(test, strstr(week_reply, "There are no events in this week.\n") != NULL);
    CHECK(test, !week_ask(test, "{\"week\":\"2028-01-17\",\"channel\":1,\"lang\":\"en\"}"));
    CHECK_EQ_STR(test, week_reply, "Refused: week begins more than 366 days ahead.\n");
}

static void t_week_compose_missing_title_over_and_cap(ctest_t *test) {
    int64_t fri_22 = WEEK_MON_11_UTC + 4 * WEEK_DAY_S + 20 * WEEK_HOUR_S;
    int64_t past_tue = WEEK_MON_11_UTC + 1 * WEEK_DAY_S + 20 * WEEK_HOUR_S;
    week_event_cfg rows[] = {
        {1u, fri_22, 1u, 1u, "Amber Beats", NULL, 0u},
        {2u, fri_22 + 120, 1u, 1u, NULL, NULL, 0u},
        {3u, past_tue, 1u, 1u, "Past Gig", NULL, 0u}};
    week_setup(test, 1024u, 512u);
    for (size_t idx = 0u; idx < 3u; idx++) week_add_event(test, &rows[idx]);
    for (uint32_t num = 4u; num <= 22u; num++) {
        week_event_cfg skip = {num, fri_22 + num * 60, 1u, 3u, "Skipped", NULL, 0u};
        week_add_event(test, &skip);
    }
    CHECK(test, week_ask(test, "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\"}"));
    CHECK(test, strstr(week_reply, "events: 1\n") != NULL);
    CHECK(test, strstr(week_reply, "not in the text: Past Gig, Tuesday 12 January 22:00 (already over)\n") != NULL);
    CHECK(test, strstr(week_reply, "not in the text: event c1000000000000000000000000000002, "
                                   "Friday 15 January 22:02 (it has no title)\n") != NULL);
    CHECK(test, strstr(week_reply, "and 5 more\n") != NULL);
}

static void t_week_compose_a_week_that_fills_the_book_is_whole(ctest_t *test) {
    int64_t fri_22 = WEEK_MON_11_UTC + 4 * WEEK_DAY_S + 20 * WEEK_HOUR_S;
    char events[32];
    week_setup(test, 4096u, 1024u);
    for (uint32_t num = 1u; num <= POSTING_EVENT_SEATS; num++) {
        week_event_cfg one = {num, fri_22 + num * 30, 1u, 1u, "N", NULL, 0u};
        week_add_event(test, &one);
    }
    (void)snprintf(events, sizeof events, "events: %u\n", (unsigned)POSTING_EVENT_SEATS);
    CHECK(test, week_ask(test, "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\"}"));
    CHECK(test, strstr(week_reply, events) != NULL);
    CHECK(test, strstr(week_reply, "not in the text") == NULL);
}

static void t_week_compose_forbidden_word_and_plain_skip(ctest_t *test) {
    static const char term[] = "bannedword";
    int64_t fri_22 = WEEK_MON_11_UTC + 4 * WEEK_DAY_S + 20 * WEEK_HOUR_S;
    week_event_cfg bad_word = {1u, fri_22, 1u, 1u, "Night bannedword", NULL, 0u};
    week_event_cfg bad_line = {2u, fri_22 + 3600, 1u, 3u, "Bad\nLine\tTitle", NULL, 0u};
    unsigned char buf[sizeof(editorial_rule_term) + sizeof term - 1u];
    editorial_rule_term change = {.term_bytes = sizeof term - 1u};
    memcpy(buf, &change, sizeof change);
    memcpy(buf + sizeof change, term, sizeof term - 1u);
    week_setup(test, 1024u, 512u);
    CHECK_EQ_I64(test, posting_bench_step(&week_bench, EDITORIAL_RULE_TERM_ADDED, buf, sizeof buf), EVSTEP_DONE);
    week_add_event(test, &bad_word);
    week_add_event(test, &bad_line);
    CHECK(test, week_ask(test, "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\"}"));
    CHECK(test, strstr(week_reply, "not in the text: Bad Line Title, Friday 15 January 23:00 (cancelled)\n") != NULL);
    CHECK(test, strstr(week_reply, "compose will refuse this text until it is changed\n") != NULL);
    CHECK(test, strstr(week_reply, "text:\nFriday, 15 January\n22:00 Night bannedword") != NULL);
}

static void week_json_escape_text(const char *src, char *dst, size_t cap) {
    size_t out = 0;
    for (size_t idx = 0; src[idx] != '\0' && out + 3u < cap; idx++) {
        if (src[idx] == '\n') {
            dst[out++] = '\\';
            dst[out++] = 'n';
        } else {
            dst[out++] = src[idx];
        }
    }
    dst[out] = '\0';
}

static void week_round_trip_channel(ctest_t *test, uint8_t channel) {
    char post_id[33];
    const char *body;
    const char *found;
    week_call_cfg show_cfg = {.person = WEEK_EDITOR, .caller = CALL_CALLER_PERSON,
                              .tool = WEEK_SHOW_TOOL, .args = week_args};
    CHECK(test, snprintf(week_args, sizeof week_args,
                         "{\"week\":\"2027-01-11\",\"channel\":%u,\"lang\":\"en\"}", channel) > 0);
    CHECK(test, week_ask(test, week_args));
    body = strstr(week_reply, "text:\n");
    CHECK(test, body != NULL);
    body += 6u;
    memcpy(week_saved, body, strlen(body) + 1u);
    week_json_escape_text(week_saved, week_escaped, sizeof week_escaped);
    CHECK(test, snprintf(week_json, sizeof week_json,
                         "{\"key\":\"wk-%u\",\"channel\":%u,\"lang\":\"en\",\"brand\":1,"
                         "\"start_utc\":%d,\"text\":\"%s\"}",
                         channel, channel, WEEK_MON_11_UTC, week_escaped) > 0);
    CHECK(test, week_ask(test, week_json));
    found = strstr(week_reply, "post: ");
    CHECK(test, found != NULL);
    memcpy(post_id, found + 6u, 32u);
    post_id[32] = '\0';
    CHECK(test, snprintf(week_args, sizeof week_args, "{\"post_id\":\"%s\"}", post_id) > 0);
    CHECK(test, week_call(test, &show_cfg));
    CHECK(test, strstr(week_reply, week_saved) != NULL);
}

static void t_week_compose_round_trip_all_channels(ctest_t *test) {
    week_setup(test, 1024u, 512u);
    week_seed_mixed(test);
    week_round_trip_channel(test, 1u);
    week_round_trip_channel(test, 2u);
}

static void t_week_compose_repeatable_and_no_state(ctest_t *test) {
    week_setup(test, 1024u, 512u);
    week_seed_mixed(test);
    CHECK(test, week_ask(test, "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\",\"brand\":1}"));
    memcpy(week_saved, week_reply, strlen(week_reply) + 1u);
    for (uint32_t step = 0u; step < 50u; step++) {
        CHECK(test, week_ask(test, "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\",\"brand\":1}"));
        CHECK_EQ_STR(test, week_reply, week_saved);
        CHECK_EQ_U64(test, posting_bench_count_kind(&week_bench, EDITORIAL_DRAFT_WANTED), 0);
        CHECK_EQ_U64(test, posting_bench_count_kind(&week_bench, EDITORIAL_POST_IMAGES_SET), 0);
        CHECK_EQ_U64(test, posting_bench_count_kind(&week_bench, EDITORIAL_POSTING_AUDITED), 1);
    }
    CHECK_EQ_U64(test, posting_bench_posts(&week_bench)->count, 0);
    CHECK(test, posting_bench_restart(&week_bench));
    week_starts = 3u;
    CHECK(test, week_ask(test, "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\",\"brand\":1}"));
    CHECK_EQ_STR(test, week_reply, week_saved);
}

static void t_week_compose_rights(ctest_t *test) {
    week_call_cfg viewer = {.person = WEEK_VIEWER, .caller = CALL_CALLER_PERSON, .tool = WEEK_COMPOSE_TOOL,
                            .args = "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\"}"};
    week_call_cfg stranger = {.person = WEEK_STRANGER, .caller = CALL_CALLER_PERSON, .tool = WEEK_COMPOSE_TOOL,
                              .args = "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\"}"};
    week_setup(test, 1024u, 512u);
    CHECK(test, !week_call(test, &viewer));
    memcpy(week_saved, week_reply, strlen(week_reply) + 1u);
    week_seed_mixed(test);
    CHECK(test, !week_call(test, &viewer));
    CHECK_EQ_STR(test, week_reply, week_saved);
    CHECK(test, !week_call(test, &stranger));
    CHECK_EQ_STR(test, week_reply, week_saved);
}

static void t_week_compose_bad_args(ctest_t *test) {
    static const char *const BAD_MIX[] = {
        "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\",\"key\":\"a\"}",
        "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\",\"text\":\"hi\"}",
        "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\",\"start_utc\":9}",
        "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\",\"post_id\":\"00000000000000000000000000000000\"}",
        "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\",\"image_url\":\"https://x.test/a.jpg\"}"};
    week_setup(test, 1024u, 512u);
    for (size_t idx = 0; idx < sizeof BAD_MIX / sizeof BAD_MIX[0]; idx++) {
        CHECK(test, !week_ask(test, BAD_MIX[idx]));
        CHECK_EQ_STR(test, week_reply,
                     "Refused: to propose a week give only week, channel, lang, brand, links and with_picture.\n");
    }
    CHECK(test, !week_ask(test, "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"fr\"}"));
    CHECK(test, strstr(week_reply, "The language is not supported; use English or Bulgarian.") != NULL);
    CHECK(test, !week_ask(test, "{\"week\":\"2027-01-11\",\"channel\":9,\"lang\":\"en\"}"));
    CHECK_EQ_STR(test, week_reply, "Refused: the channel is not set up or is disabled.\n");
}

static void t_week_compose_local_time_and_unapplied(ctest_t *test) {
    int64_t fri_2230_utc = WEEK_MON_11_UTC + 4 * WEEK_DAY_S + 22 * WEEK_HOUR_S + 1800;
    week_event_cfg late = {1u, fri_2230_utc, 1u, 1u, "Late Local", NULL, 0u};
    week_setup(test, 1024u, 512u);
    week_add_event(test, &late);
    for (uint32_t num = 2u; num <= POSTING_EVENT_SEATS + 1u; num++) {
        week_event_cfg extra = {num, fri_2230_utc + (int64_t)(num + 10u) * WEEK_DAY_S, 1u, 1u, NULL, NULL, 0u};
        week_add_event(test, &extra);
    }
    CHECK_EQ_U64(test, drafting_unapplied_count(posting_bench_drafting(&week_bench)), 1);
    CHECK(test, week_ask(test, "{\"week\":\"2027-01-11\",\"channel\":1,\"lang\":\"en\"}"));
    CHECK(test, strstr(week_reply, "00:30 (Sat) Late Local") != NULL);
    CHECK(test, strstr(week_reply, "note: the list may not be complete (1 calendar record could not be kept)\n") != NULL);
}

CTEST_SUITE("posting_week_compose",
            {"full_answer_en", t_week_compose_full_answer_en},
            {"bg_and_no_links", t_week_compose_bg_and_no_links},
            {"picture_and_short_forms", t_week_compose_picture_and_short_forms},
            {"night_of_two_brands", t_week_compose_night_of_two_brands},
            {"new_year", t_week_compose_new_year},
            {"empty_and_cancelled", t_week_compose_empty_and_cancelled},
            {"over_ahead_and_bad_date", t_week_compose_over_ahead_and_bad_date},
            {"missing_title_over_and_cap", t_week_compose_missing_title_over_and_cap},
            {"a_week_that_fills_the_book_is_whole", t_week_compose_a_week_that_fills_the_book_is_whole},
            {"forbidden_word_and_plain_skip", t_week_compose_forbidden_word_and_plain_skip},
            {"round_trip_all_channels", t_week_compose_round_trip_all_channels},
            {"repeatable_and_no_state", t_week_compose_repeatable_and_no_state},
            {"rights", t_week_compose_rights},
            {"bad_args", t_week_compose_bad_args},
            {"local_time_and_unapplied", t_week_compose_local_time_and_unapplied})
