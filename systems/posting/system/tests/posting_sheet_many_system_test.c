#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/posting/system/tests/posting_sheet_kit.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { MANY_BOT = 1, MANY_FIRST = 60, MANY_MOST = 5, MANY_NOON = 12, MANY_DAY_S = 86400, MANY_LENGTH_S = 7200, MANY_ARGS = 4096, MANY_LINE = 128,
       MANY_START = POSTING_BENCH_START_UTC + 3 * MANY_DAY_S + 6 * 3600, MANY_DAY_16_NOON = 1800093600, MANY_LEAD_DAYS = 3, MANY_DAYS = 4, MANY_UNKNOWN = 16 };

static char many_args[MANY_ARGS];
static char many_shown[MANY_ARGS];
static char many_answer[SHEET_KIT_TEXT];

static uint32_t many_day(int64_t utc) {
    return (uint32_t)(16 + (utc - MANY_DAY_16_NOON) / MANY_DAY_S);
}

static void many_draft(ctest_t *test, uint32_t num) {
    static const char *const slugs[MANY_MOST] = {"first-evening", "second-evening", "third-evening", "fourth-evening", "fifth-evening"};
    calendar_event_set event = {.start_utc = MANY_START, .end_utc = MANY_START + MANY_LENGTH_S, .brand = 1, .status = 1};
    const e2e_post_spec spec = {.num = num, .channel = MANY_BOT, .mode = 1, .text = "Another evening", .event_after_s = MANY_START - POSTING_BENCH_START_UTC};
    posting_bench_id(event.event_id, 0x20u, num);
    sheet_kit_done(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event));
    approval_kit_slug_of(test, num, slugs[num - MANY_FIRST]);
    sheet_kit_done(test, e2e_send_draft(approval_kit_bench(), &spec));
}

static void many_open(ctest_t *test, uint32_t count, uint8_t batch) {
    const editorial_rule_cadence_set rhythm = {.lead_s = MANY_LEAD_DAYS * MANY_DAY_S, .max_per_day = 1, .channel = MANY_BOT, .pref_hour = MANY_NOON};
    approval_kit_open(test, MANY_BOT, SHEET_KIT_CAN);
    sheet_kit_done(test, e2e_set_route(approval_kit_bench(), SHEET_KIT_ROUTE, MANY_BOT, "en"));
    sheet_kit_rhythm(test, MANY_BOT, MANY_NOON);
    sheet_kit_done(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_CADENCE_SET, &rhythm, sizeof rhythm));
    if (batch != 0) sheet_kit_batch(test, MANY_BOT, 1);
    for (uint32_t index = 0; index < count; index++) many_draft(test, MANY_FIRST + index);
}

static size_t many_item(ctest_t *test, uint32_t num, size_t used) {
    static const char label[] = "content_hash: ";
    char args[MANY_LINE];
    const char *found;
    (void)snprintf(args, sizeof args, "{\"post_id\":\"100000000000000000000000000000%02x\"}", num);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_SHOW, args));
    found = strstr(approval_kit_reply(), label);
    CHECK(test, found != NULL);
    if (found == NULL) return used;
    return used + (size_t)snprintf(many_args + used, sizeof many_args - used,
                                   "%s{\"post_id\":\"100000000000000000000000000000%02x\",\"content_hash\":\"%.64s\"}",
                                   num == MANY_FIRST ? "" : ",", num, found + strlen(label));
}

static size_t many_list(ctest_t *test, uint32_t count) {
    size_t used = (size_t)snprintf(many_args, sizeof many_args, "{\"from_utc\":1800000000,\"to_utc\":1801000000,\"items\":[");
    for (uint32_t index = 0; index < count; index++) used = many_item(test, MANY_FIRST + index, used);
    return used;
}

static void many_send(ctest_t *test, size_t used) {
    (void)snprintf(many_args + used, sizeof many_args - used, "]}");
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_APPROVE_PERIOD, many_args));
    (void)snprintf(many_answer, sizeof many_answer, "%s", approval_kit_reply());
}

static void many_approve(ctest_t *test, uint32_t count) {
    many_send(test, many_list(test, count));
}

static const posts_entry *many_post(ctest_t *test, uint32_t num, uint8_t state) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const posts_entry *entry;
    posting_bench_id(post_id, 0x10u, num);
    entry = posts_find(posting_bench_posts(approval_kit_bench()), post_id);
    CHECK(test, entry != NULL && entry->state == state);
    return entry;
}

static void many_keep_the_limit(ctest_t *test, uint32_t count) {
    uint32_t taken = 0;
    for (uint32_t index = 0; index < count; index++) {
        const posts_entry *entry = many_post(test, MANY_FIRST + index, EDITORIAL_POST_SCHEDULED_STATE);
        const uint32_t day = entry == NULL ? 0 : many_day(entry->due_utc);
        CHECK(test, day < 32u && (taken & (1u << day)) == 0);
        taken |= 1u << (day % 32u);
    }
}

static void many_as_answered(ctest_t *test, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        const posts_entry *entry = many_post(test, MANY_FIRST + index, EDITORIAL_POST_SCHEDULED_STATE);
        char named[MANY_LINE];
        char day[MANY_LINE];
        const char *line;
        const char *end;
        const char *told;
        (void)snprintf(named, sizeof named, "100000000000000000000000000000%02x approved", MANY_FIRST + index);
        (void)snprintf(day, sizeof day, ", %u January 2027 at 12:00", many_day(entry == NULL ? 0 : entry->due_utc));
        line = strstr(many_answer, named);
        end = line == NULL ? NULL : strchr(line, '\n');
        told = line == NULL ? NULL : strstr(line, day);
        CHECK(test, told != NULL && end != NULL && told < end);
    }
}

static void many_before_the_release(ctest_t *test, uint32_t count) {
    many_open(test, count, 1);
    many_approve(test, count);
    many_keep_the_limit(test, count);
    many_as_answered(test, count);
}

static void many_schedule(ctest_t *test, uint32_t num) {
    static const char named[] = "call schedule with at \"";
    char args[MANY_LINE];
    const char *found;
    (void)snprintf(args, sizeof args, "{\"post_id\":\"100000000000000000000000000000%02x\"}", num);
    if (approval_kit_tool(test, POSTING_TOOL_SCHEDULE, args)) return;
    CHECK(test, approval_kit_says("gives no free time before the start on Monday, 18 January 2027 at 16:00."));
    found = strstr(approval_kit_reply(), named);
    CHECK(test, num != MANY_FIRST && found != NULL);
    if (found == NULL) return;
    (void)snprintf(args, sizeof args, "{\"post_id\":\"100000000000000000000000000000%02x\",\"at\":\"%.16s\"}", num, found + strlen(named));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_SCHEDULE, args));
}

static void many_without_the_batch(ctest_t *test, uint32_t count) {
    many_open(test, count, 0);
    many_approve(test, count);
    CHECK(test, strstr(many_answer, "planned for") == NULL);
    for (uint32_t index = 0; index < count; index++) (void)many_post(test, MANY_FIRST + index, EDITORIAL_POST_APPROVED_STATE);
    for (uint32_t index = 0; index < count; index++) {
        many_schedule(test, MANY_FIRST + index);
    }
    many_keep_the_limit(test, count);
}

static void t_two_posts_of_a_week_that_has_not_left_keep_the_limit(ctest_t *test) {
    many_before_the_release(test, 2);
}

static void t_three_posts_of_a_week_that_has_not_left_keep_the_limit(ctest_t *test) {
    many_before_the_release(test, 3);
}

static void many_one_too_many(ctest_t *test) {
    const posts_entry *entry;
    many_open(test, MANY_DAYS + 1, 1);
    many_approve(test, MANY_DAYS + 1);
    many_keep_the_limit(test, MANY_DAYS);
    many_as_answered(test, MANY_DAYS);
    entry = many_post(test, MANY_FIRST + MANY_DAYS, EDITORIAL_POST_APPROVED_STATE);
    CHECK(test, entry != NULL && entry->due_utc == 0);
    CHECK(test, strstr(many_answer, "refused: ") == NULL);
}

static void t_a_post_without_a_free_day_stops_no_other(ctest_t *test) {
    many_one_too_many(test);
}

static void many_agree(ctest_t *test, uint32_t num) {
    static const char label[] = "content_hash: ";
    char args[MANY_LINE];
    const char *found;
    (void)snprintf(args, sizeof args, "{\"post_id\":\"100000000000000000000000000000%02x\"}", num);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_SHOW, args));
    found = strstr(approval_kit_reply(), label);
    CHECK(test, found != NULL);
    if (found == NULL) return;
    (void)snprintf(many_args, sizeof many_args, "{\"post_id\":\"100000000000000000000000000000%02x\",\"content_hash\":\"%.64s\"}", num, found + strlen(label));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_APPROVE, many_args));
}

static void many_take_the_first_day(ctest_t *test) {
    char args[MANY_LINE];
    many_draft(test, MANY_FIRST + MANY_DAYS);
    many_agree(test, MANY_FIRST + MANY_DAYS);
    (void)snprintf(args, sizeof args, "{\"post_id\":\"100000000000000000000000000000%02x\",\"at\":\"2027-01-15 12:00\"}", MANY_FIRST + MANY_DAYS);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_SCHEDULE, args));
}

static size_t many_unknown(size_t used) {
    for (uint32_t index = 0; index < MANY_UNKNOWN; index++) {
        used += (size_t)snprintf(many_args + used, sizeof many_args - used, ",{\"post_id\":\"100000000000000000000000000000%02x\",\"content_hash\":\"%064x\"}",
                                 0xc0u + index, 1u);
    }
    return used;
}

static void many_run_out_of_days(ctest_t *test, bool is_long) {
    size_t used;
    many_open(test, MANY_DAYS, 1);
    used = many_list(test, MANY_DAYS);
    if (is_long) used = many_unknown(used);
    (void)snprintf(many_shown, sizeof many_shown, "%.*s", (int)used, many_args);
    many_take_the_first_day(test);
    (void)snprintf(many_args, sizeof many_args, "%s", many_shown);
    many_send(test, used);
}

static void many_one_is_refused(ctest_t *test) {
    many_run_out_of_days(test, false);
    CHECK(test, strstr(many_answer, "1000000000000000000000000000003f refused: Refused: no free time for this post after the day you saw.") != NULL);
    CHECK(test, strstr(many_answer, "wait until every draft of that week is approved or rejected, the refused ones too") != NULL);
    for (uint32_t index = 0; index < MANY_DAYS - 1; index++) (void)many_post(test, MANY_FIRST + index, EDITORIAL_POST_APPROVED_STATE);
}

static void t_a_new_yes_for_the_refused_post_plans_the_others(ctest_t *test) {
    const posts_entry *entry;
    many_one_is_refused(test);
    many_agree(test, MANY_FIRST + MANY_DAYS - 1);
    many_keep_the_limit(test, MANY_DAYS - 1);
    entry = many_post(test, MANY_FIRST + MANY_DAYS - 1, EDITORIAL_POST_APPROVED_STATE);
    CHECK(test, entry != NULL && entry->due_utc == 0);
}

static void t_a_rejected_post_lets_the_others_go(ctest_t *test) {
    many_one_is_refused(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_REJECT, "{\"post_id\":\"1000000000000000000000000000003f\"}"));
    many_keep_the_limit(test, MANY_DAYS - 1);
}

static void t_a_long_answer_says_what_the_others_wait_for(ctest_t *test) {
    many_run_out_of_days(test, true);
    CHECK(test, strstr(many_answer, "list_blob: ") != NULL);
    CHECK(test, strstr(many_answer, "wait until every draft of that week is approved or rejected, the refused ones too") != NULL);
    (void)many_post(test, MANY_FIRST + MANY_DAYS - 1, EDITORIAL_POST_DRAFT);
}

static void t_two_posts_without_the_batch_are_planned_one_by_one(ctest_t *test) {
    many_without_the_batch(test, 2);
}

static void t_three_posts_without_the_batch_are_planned_one_by_one(ctest_t *test) {
    many_without_the_batch(test, 3);
}

CTEST_SUITE("posting_sheet_many_system",
            {"two_posts_of_a_week_that_has_not_left_keep_the_limit", t_two_posts_of_a_week_that_has_not_left_keep_the_limit},
            {"three_posts_of_a_week_that_has_not_left_keep_the_limit", t_three_posts_of_a_week_that_has_not_left_keep_the_limit},
            {"a_post_without_a_free_day_stops_no_other", t_a_post_without_a_free_day_stops_no_other},
            {"a_new_yes_for_the_refused_post_plans_the_others", t_a_new_yes_for_the_refused_post_plans_the_others},
            {"a_rejected_post_lets_the_others_go", t_a_rejected_post_lets_the_others_go},
            {"a_long_answer_says_what_the_others_wait_for", t_a_long_answer_says_what_the_others_wait_for},
            {"two_posts_without_the_batch_are_planned_one_by_one", t_two_posts_without_the_batch_are_planned_one_by_one},
            {"three_posts_without_the_batch_are_planned_one_by_one", t_three_posts_without_the_batch_are_planned_one_by_one})
