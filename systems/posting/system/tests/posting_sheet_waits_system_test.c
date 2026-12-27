#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/posting/system/tests/posting_sheet_kit.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { WAITS_SATURDAY_NOON = 1800093600 };

enum { WAITS_BOT = 1, WAITS_GOOGLE = 3, WAITS_START = APPROVAL_KIT_START + 5 * 86400, WAITS_HOUR = 9,
       WAITS_STEP_S = 18000, WAITS_ROUNDS = 18, WAITS_OTHER = 42,
       WAITS_PAGE = 4, WAITS_LOOK_S = 601, WAITS_ONE_SLOT_S = 6 * 3600, WAITS_ARGS = 512, WAITS_LENGTH_S = 7200, WAITS_NOON = 12,
       WAITS_QUIET_DAYS = 12, WAITS_WEEK_S = 3 * 86400 + 6 * 3600, WAITS_FAR_S = 5 * 86400, WAITS_EARLY = 43 };

static const char WAITS_LIVE[] = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char WAITS_STALE[] = "content hash does not match the current text";
static const char *const WAITS_NAMES[] = {"poster"};

static char waits_sheet[SHEET_KIT_TEXT];
static char waits_old[SHEET_KIT_HEX + 1];

static e2e_post_spec waits_spec(uint32_t num, const char *text) {
    return (e2e_post_spec){.num = num, .channel = WAITS_BOT, .mode = 1, .has_image = 1, .image_count = 1, .variants = WAITS_NAMES,
                           .text = text, .event_after_s = WAITS_START - POSTING_BENCH_START_UTC};
}

static void waits_read(ctest_t *test) {
    sheet_kit_read(test, waits_sheet);
    memcpy(waits_old, sheet_kit_hash(), SHEET_KIT_HEX);
}

static bool waits_reads(const char *words) {
    return strstr(waits_sheet, words) != NULL;
}

static void waits_refused(ctest_t *test) {
    for (uint32_t in_period = 0; in_period < 2u; in_period++) {
        CHECK(test, !sheet_kit_give_back(test, waits_old, in_period != 0));
        CHECK(test, approval_kit_says(WAITS_STALE));
    }
}

static void waits_open(ctest_t *test) {
    approval_kit_open(test, WAITS_BOT, SHEET_KIT_CAN);
    sheet_kit_starts_at(test, WAITS_START);
    sheet_kit_done(test, e2e_set_route(approval_kit_bench(), SHEET_KIT_ROUTE, WAITS_BOT, "en"));
    sheet_kit_rhythm(test, WAITS_BOT, WAITS_HOUR);
}

static void waits_live(ctest_t *test) {
    e2e_post_spec spec = waits_spec(APPROVAL_KIT_EVENT, "Come and dance");
    spec.due_utc = POSTING_BENCH_START_UTC + 600;
    waits_open(test);
    sheet_kit_done(test, e2e_schedule_to_due(approval_kit_bench(), &spec));
    approval_kit_run_to_call(test);
    approval_kit_answer(test, WAITS_LIVE);
    approval_kit_run_to_call(test);
    sheet_kit_text(test, WAITS_BOT);
}

static uint32_t waits_days(ctest_t *test, uint32_t calls) {
    for (uint32_t round = 0; round < WAITS_ROUNDS; round++) {
        sheet_kit_done(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, WAITS_STEP_S));
        sheet_kit_done(test, e2e_tick_channels(approval_kit_bench(), 1));
    }
    return approval_kit_calls() - calls;
}

static void waits_form(ctest_t *test, uint8_t parts) {
    const editorial_route_form_set form = {.route_id = E2E_PLAIN_RULES + WAITS_GOOGLE, .channel = WAITS_GOOGLE, .enabled = 1, .parts = parts};
    sheet_kit_done(test, posting_bench_step(approval_kit_bench(), EDITORIAL_ROUTE_FORM_SET, &form, sizeof form));
}

static void t_a_sheet_that_said_no_text_never_sends_a_post_without_text(ctest_t *test) {
    e2e_post_spec empty = waits_spec(APPROVAL_KIT_EVENT, "");
    empty.channel = WAITS_GOOGLE;
    empty.event_after_s = 0;
    approval_kit_open(test, WAITS_GOOGLE, 0);
    waits_form(test, EDITORIAL_FORM_PART_TITLE);
    sheet_kit_done(test, e2e_send_draft(approval_kit_bench(), &empty));
    waits_read(test);
    CHECK(test, waits_reads("cannot go out: the text of this post is empty") && !waits_reads("after approve: "));
    waits_form(test, 0);
    waits_refused(test);
    waits_read(test);
    CHECK(test, waits_reads("it goes out as the event's title, date and button") && waits_reads("after approve: "));
    CHECK(test, sheet_kit_give_back(test, waits_old, false));
}

static void t_a_hidden_event_is_corrected_only_on_a_sheet_that_says_hidden(ctest_t *test) {
    uint32_t calls;
    waits_live(test);
    waits_read(test);
    CHECK(test, !waits_reads("hidden: "));
    sheet_kit_hidden(test, WAITS_BOT);
    waits_refused(test);
    waits_read(test);
    CHECK(test, waits_reads("hidden: the event is hidden in the calendar, but this post is still online."));
    sheet_kit_starts_at(test, WAITS_START);
    waits_refused(test);
    sheet_kit_hidden(test, WAITS_BOT);
    calls = approval_kit_calls();
    CHECK(test, sheet_kit_give_back(test, waits_old, false));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls() - calls, 1);
}

static void t_a_correction_does_not_wait_for_the_week(ctest_t *test) {
    const e2e_post_spec other = {.num = WAITS_OTHER, .channel = WAITS_BOT, .mode = 1, .text = "Another evening",
                                 .event_after_s = WAITS_START - POSTING_BENCH_START_UTC};
    uint32_t calls;
    waits_live(test);
    sheet_kit_batch(test, WAITS_BOT, 1);
    sheet_kit_done(test, e2e_send_draft(approval_kit_bench(), &other));
    waits_read(test);
    CHECK(test, waits_reads("after approve: the change goes out by itself at once\n"));
    CHECK(test, !waits_reads("proposed: "));
    calls = approval_kit_calls();
    CHECK(test, sheet_kit_give_back(test, waits_old, false));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls() - calls, 1);
    CHECK_EQ_U64(test, waits_days(test, calls), 1);
}

static void t_a_correction_that_goes_at_once_names_no_other_time(ctest_t *test) {
    for (uint32_t in_period = 0; in_period < 2u; in_period++) {
        waits_live(test);
        sheet_kit_batch(test, WAITS_BOT, 1);
        waits_read(test);
        CHECK(test, waits_reads("after approve: the change goes out by itself at once\n"));
        const uint32_t calls = approval_kit_calls();
        CHECK(test, sheet_kit_give_back(test, waits_old, in_period != 0));
        CHECK(test, !approval_kit_says("planned for ") && !approval_kit_says("not planned"));
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls() - calls, 1);
    }
}

static void waits_quiet(ctest_t *test, uint16_t kind) {
    editorial_rule_quiet_date quiet = {0};
    CHECK(test, rules_day_from_ymd(2027, 1, 15, &quiet.local_day));
    for (uint32_t day = 0; day < WAITS_QUIET_DAYS; day++, quiet.local_day++) {
        sheet_kit_done(test, posting_bench_step(approval_kit_bench(), kind, &quiet, sizeof quiet));
    }
}

static void t_no_free_time_with_the_batch_is_not_a_free_time_without_it(ctest_t *test) {
    const e2e_post_spec spec = waits_spec(APPROVAL_KIT_EVENT, "Come and dance");
    waits_open(test);
    sheet_kit_batch(test, WAITS_BOT, 1);
    waits_quiet(test, EDITORIAL_RULE_QUIET_DATE_SET);
    sheet_kit_done(test, e2e_send_draft(approval_kit_bench(), &spec));
    waits_read(test);
    CHECK(test, waits_reads("proposed: ") && waits_reads("schedule") && !waits_reads("proposed: on "));
    waits_quiet(test, EDITORIAL_RULE_QUIET_DATE_REMOVED);
    sheet_kit_batch(test, WAITS_BOT, 0);
    for (uint32_t in_period = 0; in_period < 2u; in_period++) {
        CHECK(test, !sheet_kit_give_back(test, waits_old, in_period != 0));
        CHECK(test, approval_kit_says("the rule for this channel has changed since you looked"));
    }
    waits_read(test);
    CHECK(test, waits_reads("proposed: ") && waits_reads("schedule"));
    CHECK(test, sheet_kit_give_back(test, waits_old, false));
}

static void t_a_channel_by_hand_is_planned_and_not_sent(ctest_t *test) {
    const e2e_post_spec spec = waits_spec(APPROVAL_KIT_EVENT, "Come and dance");
    waits_open(test);
    sheet_kit_batch(test, WAITS_BOT, 1);
    sheet_kit_mode(test, WAITS_BOT);
    sheet_kit_done(test, e2e_send_draft(approval_kit_bench(), &spec));
    waits_read(test);
    CHECK(test, waits_reads("after approve: it is planned by itself on "));
    CHECK(test, waits_reads("; this channel is not posted through its API, so somebody has to put it up there\n"));
    CHECK(test, sheet_kit_give_back(test, waits_old, false));
    CHECK_EQ_U64(test, waits_days(test, approval_kit_calls()), 0);
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_SCHEDULED_STATE);
}

static void t_another_picture_address_ends_the_sheet_also_when_both_go_out(ctest_t *test) {
    approval_kit_open(test, WAITS_BOT, SHEET_KIT_CAN);
    sheet_kit_done(test, e2e_set_route(approval_kit_bench(), SHEET_KIT_ROUTE, WAITS_BOT, "en"));
    sheet_kit_prefix(test, WAITS_BOT);
    sheet_kit_image(test, "https://media.example.test/poster.webp");
    approval_kit_draft(test, WAITS_BOT);
    waits_read(test);
    CHECK(test, waits_reads("after approve: "));
    sheet_kit_done(test, e2e_set_image_prefix(approval_kit_bench(), WAITS_BOT, "small/*.jpeg"));
    waits_refused(test);
    waits_read(test);
    CHECK(test, waits_reads("after approve: ") && sheet_kit_give_back(test, waits_old, false));
}

static void waits_look_online(ctest_t *test) {
    sheet_kit_done(test, e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1));
    sheet_kit_done(test, e2e_tick_channels(approval_kit_bench(), WAITS_LOOK_S));
    approval_kit_answer(test, "{\"data\":[]}");
}

static void t_a_message_that_is_gone_ends_the_sheet(ctest_t *test) {
    approval_kit_open(test, WAITS_PAGE, SHEET_KIT_CAN);
    sheet_kit_done(test, e2e_set_route(approval_kit_bench(), SHEET_KIT_ROUTE, WAITS_PAGE, "en"));
    approval_kit_schedule(test, WAITS_PAGE, POSTING_BENCH_START_UTC + 50);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, "{\"id\":\"101\",\"post_id\":\"100000000001_42\"}");
    for (uint32_t round = 0; round < 3u; round++) approval_kit_run_to_call(test);
    sheet_kit_text(test, WAITS_PAGE);
    waits_read(test);
    CHECK(test, waits_reads("after approve: the change goes out by itself at once\n"));
    waits_look_online(test);
    waits_look_online(test);
    CHECK(test, !sheet_kit_give_back(test, waits_old, false) && approval_kit_says("a later look did not find this post"));
    CHECK(test, !sheet_kit_give_back(test, waits_old, true) && approval_kit_says("refused=1"));
    waits_read(test);
    CHECK(test, waits_reads("after approve: nothing, `approve` refuses this post now: a later look did not find the message on the channel."));
}

static void waits_pair(ctest_t *test, uint32_t num, char hash[SHEET_KIT_HEX + 1]) {
    static char args[WAITS_ARGS];
    const char *found;
    (void)snprintf(args, sizeof args, "{\"post_id\":\"100000000000000000000000000000%02x\"}", num);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_SHOW, args));
    CHECK(test, approval_kit_says("after approve: it goes out by itself on "));
    found = strstr(approval_kit_reply(), "content_hash: ");
    CHECK(test, found != NULL);
    if (found != NULL) memcpy(hash, found + strlen("content_hash: "), SHEET_KIT_HEX);
}

static void waits_event(ctest_t *test, uint32_t num, uint32_t after_s) {
    const int64_t start_utc = POSTING_BENCH_START_UTC + (int64_t)after_s;
    calendar_event_set event = {.start_utc = start_utc, .end_utc = start_utc + WAITS_LENGTH_S, .brand = 1, .status = 1};
    posting_bench_id(event.event_id, 0x20u, num);
    sheet_kit_done(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event));
    approval_kit_slug_of(test, num, num == WAITS_OTHER ? "other-evening" : "early-evening");
}

static void waits_one_a_day(ctest_t *test) {
    const editorial_rule_cadence_set rhythm = {.lead_s = 3u * 86400u, .max_per_day = 1, .channel = WAITS_BOT, .pref_hour = WAITS_NOON};
    waits_open(test);
    sheet_kit_done(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_CADENCE_SET, &rhythm, sizeof rhythm));
    sheet_kit_batch(test, WAITS_BOT, 1);
}

static void waits_two_drafts(ctest_t *test, uint32_t after_s) {
    e2e_post_spec spec = waits_spec(APPROVAL_KIT_EVENT, "Come and dance");
    sheet_kit_starts_at(test, POSTING_BENCH_START_UTC + (int64_t)after_s);
    waits_event(test, WAITS_OTHER, after_s);
    spec.event_after_s = after_s;
    sheet_kit_done(test, e2e_send_draft(approval_kit_bench(), &spec));
    spec = (e2e_post_spec){.num = WAITS_OTHER, .channel = WAITS_BOT, .mode = 1, .text = "Another evening", .event_after_s = after_s};
    sheet_kit_done(test, e2e_send_draft(approval_kit_bench(), &spec));
}

static void waits_week_has_left(ctest_t *test, uint32_t after_s) {
    const e2e_post_spec early = {.num = WAITS_EARLY, .channel = WAITS_BOT, .mode = 1, .text = "An early evening", .event_after_s = after_s};
    char hash[SHEET_KIT_HEX + 1] = {0};
    static char args[WAITS_ARGS];
    waits_one_a_day(test);
    waits_event(test, WAITS_EARLY, after_s);
    sheet_kit_done(test, e2e_send_draft(approval_kit_bench(), &early));
    waits_pair(test, WAITS_EARLY, hash);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"1000000000000000000000000000002b\",\"content_hash\":\"%s\"}", hash);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_APPROVE, args));
    approval_kit_run_to_call(test);
    waits_two_drafts(test, after_s);
}

static void waits_both(ctest_t *test) {
    char first[SHEET_KIT_HEX + 1] = {0};
    char second[SHEET_KIT_HEX + 1] = {0};
    static char args[WAITS_ARGS];
    waits_pair(test, APPROVAL_KIT_EVENT, first);
    waits_pair(test, WAITS_OTHER, second);
    (void)snprintf(args, sizeof args,
                   "{\"from_utc\":1800000000,\"to_utc\":1801000000,\"items\":["
                   "{\"post_id\":\"10000000000000000000000000000029\",\"content_hash\":\"%s\"},"
                   "{\"post_id\":\"1000000000000000000000000000002a\",\"content_hash\":\"%s\"}]}", first, second);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_APPROVE_PERIOD, args));
}

static void t_two_posts_for_the_last_free_time_and_one_is_refused(ctest_t *test) {
    waits_one_a_day(test);
    waits_two_drafts(test, WAITS_ONE_SLOT_S);
    waits_both(test);
    CHECK(test, approval_kit_says("approved=1 refused=1"));
    CHECK(test, approval_kit_says("10000000000000000000000000000029 approved"));
    CHECK(test, approval_kit_says("1000000000000000000000000000002a refused: Refused: no free time for this post after the day you saw."));
    CHECK_EQ_U64(test, waits_days(test, 0), 1);
}

static int64_t waits_due(ctest_t *test, uint32_t num) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const posts_entry *entry;
    posting_bench_id(post_id, 0x10u, num);
    entry = posts_find(posting_bench_posts(approval_kit_bench()), post_id);
    CHECK(test, entry != NULL && entry->state == EDITORIAL_POST_SCHEDULED_STATE);
    return entry == NULL ? 0 : entry->due_utc;
}

static void t_two_posts_for_one_free_time_and_the_second_takes_the_next(ctest_t *test) {
    static const char moved_line[] =
        "1000000000000000000000000000002a approved, at another time than on its sheet; planned for Sunday, 17 January 2027 at 12:00, and its sheet "
        "said Saturday, 16 January 2027\n";
    const char *moved;
    const char *kept;
    waits_week_has_left(test, WAITS_WEEK_S);
    waits_both(test);
    moved = strstr(approval_kit_reply(), moved_line);
    kept = strstr(approval_kit_reply(), "10000000000000000000000000000029 approved; planned for Saturday, 16 January 2027 at 12:00\n");
    CHECK(test, moved != NULL && kept != NULL && moved < kept);
    approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, waits_due(test, APPROVAL_KIT_EVENT), WAITS_SATURDAY_NOON);
    CHECK_EQ_I64(test, waits_due(test, WAITS_OTHER), WAITS_SATURDAY_NOON + 86400);
}

static void t_two_posts_for_one_free_time_and_no_post_goes_sooner_than_shown(ctest_t *test) {
    waits_week_has_left(test, WAITS_FAR_S);
    waits_both(test);
    CHECK(test, approval_kit_says("approved=1 refused=1"));
    CHECK(test, approval_kit_says("10000000000000000000000000000029 approved; planned for Saturday, 16 January 2027 at 12:00\n"));
    CHECK(test, approval_kit_says("1000000000000000000000000000002a refused: Refused: this post would now go out on an earlier day than its sheet said."));
    CHECK_EQ_I64(test, waits_due(test, APPROVAL_KIT_EVENT), WAITS_SATURDAY_NOON);
}

static void t_one_after_the_other_the_second_is_refused_with_its_new_day(ctest_t *test) {
    char second[SHEET_KIT_HEX + 1] = {0};
    static char args[WAITS_ARGS];
    waits_week_has_left(test, WAITS_WEEK_S);
    waits_pair(test, WAITS_OTHER, second);
    waits_read(test);
    CHECK(test, sheet_kit_give_back(test, waits_old, false));
    (void)snprintf(args, sizeof args, "{\"post_id\":\"1000000000000000000000000000002a\",\"content_hash\":\"%s\"}", second);
    CHECK(test, !approval_kit_tool(test, POSTING_TOOL_APPROVE, args));
    CHECK(test, approval_kit_says("Refused: this post would now go out on Sunday, 17 January 2027 at 12:00, "
                                  "and the sheet you looked at said Saturday, 16 January 2027."));
    waits_pair(test, WAITS_OTHER, second);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"1000000000000000000000000000002a\",\"content_hash\":\"%s\"}", second);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_APPROVE, args));
}

CTEST_SUITE("posting_sheet_waits_system",
            {"a_message_that_is_gone_ends_the_sheet", t_a_message_that_is_gone_ends_the_sheet},
            {"two_posts_for_the_last_free_time_and_one_is_refused", t_two_posts_for_the_last_free_time_and_one_is_refused},
            {"two_posts_for_one_free_time_and_the_second_takes_the_next", t_two_posts_for_one_free_time_and_the_second_takes_the_next},
            {"two_posts_for_one_free_time_and_no_post_goes_sooner_than_shown", t_two_posts_for_one_free_time_and_no_post_goes_sooner_than_shown},
            {"one_after_the_other_the_second_is_refused_with_its_new_day", t_one_after_the_other_the_second_is_refused_with_its_new_day},
            {"a_sheet_that_said_no_text_never_sends_a_post_without_text", t_a_sheet_that_said_no_text_never_sends_a_post_without_text},
            {"a_hidden_event_is_corrected_only_on_a_sheet_that_says_hidden", t_a_hidden_event_is_corrected_only_on_a_sheet_that_says_hidden},
            {"a_correction_does_not_wait_for_the_week", t_a_correction_does_not_wait_for_the_week},
            {"a_correction_that_goes_at_once_names_no_other_time", t_a_correction_that_goes_at_once_names_no_other_time},
            {"another_picture_address_ends_the_sheet_also_when_both_go_out",
             t_another_picture_address_ends_the_sheet_also_when_both_go_out},
            {"no_free_time_with_the_batch_is_not_a_free_time_without_it", t_no_free_time_with_the_batch_is_not_a_free_time_without_it},
            {"a_channel_by_hand_is_planned_and_not_sent", t_a_channel_by_hand_is_planned_and_not_sent})
