#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum { PAGING_MOST = 200, PAGING_NOWHERE = 40, PAGING_START_UTC = 1800043200, PAGING_NOW_UTC = 1800000000 };

static posting_view_bench paging_bench;
static uint8_t paging_seen[PAGING_MOST + 1];

static editorial_posting_answered paging_answer(uint8_t action, uint32_t offset) {
    editorial_posting_answered answer;
    memset(&answer, 0, sizeof answer);
    answer.call.ticket = (call_ticket){.conn = 1u, .person = 1u, .caller = 1u};
    answer.call.address = (call_address){.system = 1u, .slot = 1u};
    answer.action = action;
    answer.outcome = 1u;
    answer.revision = offset;
    answer.count = 16u;
    return answer;
}

static void paging_seed_alert(uint32_t num) {
    posting_alert_record *record = &posting_view_bench_alerts()->records[num - 1u];
    record->active = 1u;
    record->kind = POSTING_ALERT_PUB_ATTENTION;
    record->channel = 1u;
    record->count = 1u;
    record->last_us = POSTING_VIEW_BENCH_BASE_US - (int64_t)num;
    posting_view_bench_id(record->subject, 0x30u, num);
    posting_view_bench_id(record->post_id, 0x10u, num);
}

static void paging_seed(ctest_t *test, uint32_t rows) {
    CHECK(test, posting_view_bench_open(&paging_bench));
    for (uint32_t num = 1u; num <= rows; num++) {
        posting_view_bench_post_spec spec = {.num = num, .channel = 1u, .state = EDITORIAL_POST_DRAFT, .text = "Post",
                                             .stamp_us = POSTING_VIEW_BENCH_BASE_US + num,
                                             .event_start_utc = PAGING_START_UTC + (int64_t)(rows - num) * 86400};
        posting_view_bench_seed_post(&spec);
        if (num % 2u == 0u) posting_view_bench_posts()->entries[num - 1u].origin = EDITORIAL_ORIGIN_PERSON;
        paging_seed_alert(num);
    }
}

static uint32_t paging_number(const char *digits) {
    uint32_t value = 0;
    for (size_t index = 0; index < 8u; index++) {
        uint32_t digit = digits[index] <= '9' ? (uint32_t)(digits[index] - '0') : (uint32_t)(digits[index] - 'a') + 10u;
        value = value * 16u + digit;
    }
    return value;
}

static uint32_t paging_mark_rows(ctest_t *test, const char *label) {
    uint32_t found = 0;
    const char *cursor = paging_bench.rendered;
    while ((cursor = strstr(cursor, label)) != NULL) {
        uint32_t num;
        cursor += strlen(label);
        num = paging_number(cursor + 24);
        CHECK(test, num >= 1u && num <= PAGING_MOST);
        if (num >= 1u && num <= PAGING_MOST) paging_seen[num] += 1u;
        found += 1u;
    }
    return found;
}

static uint32_t paging_after(const char *label) {
    const char *found = strstr(paging_bench.rendered, label);
    uint32_t value = 0;
    if (found == NULL) return 0;
    for (found += strlen(label); *found >= '0' && *found <= '9'; found++) value = value * 10u + (uint32_t)(*found - '0');
    return value;
}

static void paging_page(ctest_t *test, uint8_t action, uint32_t offset) {
    editorial_posting_answered answer = paging_answer(action, offset);
    CHECK_EQ_I64(test, posting_view_bench_render(&paging_bench, &answer, NULL, 0), EVTEST_OK);
    CHECK(test, paging_bench.rendered_len <= 4096u);
}

static void paging_walk(ctest_t *test, uint8_t action, const char *label, uint32_t rows) {
    uint32_t offset = 0;
    uint32_t shown = 0;
    memset(paging_seen, 0, sizeof paging_seen);
    for (uint32_t page = 0; page <= rows; page++) {
        uint32_t found;
        paging_page(test, action, offset);
        found = paging_mark_rows(test, label);
        shown += found;
        CHECK(test, rows == 0u || (found > 0u && found <= 16u));
        if (strstr(paging_bench.rendered, "\nmore=") == NULL) break;
        CHECK_EQ_U64(test, paging_after(" offset="), offset + found);
        CHECK_EQ_U64(test, paging_after("\nmore="), rows - offset - found);
        offset = paging_after(" offset=");
    }
    CHECK_EQ_U64(test, shown, rows);
    for (uint32_t num = 1u; num <= rows; num++) CHECK_EQ_U64(test, paging_seen[num], 1);
}

static void paging_both(ctest_t *test, uint32_t rows) {
    paging_seed(test, rows);
    paging_walk(test, POSTING_TOOL_WAITING, "\npost ", rows);
    paging_walk(test, POSTING_TOOL_ALERTS, " post_id=", rows);
}

static void t_no_rows(ctest_t *test) {
    paging_both(test, 0u);
}

static void t_one_row(ctest_t *test) {
    paging_both(test, 1u);
}

static void t_sixteen_rows(ctest_t *test) {
    paging_both(test, 16u);
}

static void t_seventeen_rows(ctest_t *test) {
    paging_both(test, 17u);
}

static void t_two_hundred_waiting_rows(ctest_t *test) {
    paging_seed(test, PAGING_MOST);
    paging_walk(test, POSTING_TOOL_WAITING, "\npost ", PAGING_MOST);
}

static void t_two_hundred_alert_rows(ctest_t *test) {
    paging_seed(test, PAGING_MOST);
    paging_walk(test, POSTING_TOOL_ALERTS, " post_id=", PAGING_MOST);
}

static void t_waiting_starts_with_the_earliest_event(ctest_t *test) {
    const char *first;
    paging_seed(test, 200u);
    paging_page(test, POSTING_TOOL_WAITING, 0u);
    first = strstr(paging_bench.rendered, "\npost ");
    CHECK(test, first != NULL && paging_number(first + 6 + 24) == 200u);
    CHECK(test, strstr(paging_bench.rendered, "title=(written by a person)") != NULL);
    CHECK(test, strstr(paging_bench.rendered, "date=2027-01-15 20:00Z") != NULL);
}

static void t_alerts_start_with_the_earliest_event(ctest_t *test) {
    const char *first;
    paging_seed(test, 200u);
    paging_page(test, POSTING_TOOL_ALERTS, 0u);
    first = strstr(paging_bench.rendered, " post_id=");
    CHECK(test, first != NULL && paging_number(first + 9 + 24) == 200u);
}

static void paging_seed_dated(ctest_t *test, uint32_t begun, uint32_t upcoming) {
    CHECK(test, posting_view_bench_open(&paging_bench));
    for (uint32_t num = 1u; num <= begun + upcoming; num++) {
        int64_t half_hours = num <= begun ? -(int64_t)num : (int64_t)(num - begun) * 48;
        int64_t stamp_us = POSTING_VIEW_BENCH_BASE_US - (int64_t)(100u - num);
        posting_view_bench_pub_spec pub = {.num = num, .channel = 1u, .state = EDITORIAL_PUB_UNKNOWN_STATE, .stamp_us = stamp_us};
        posting_view_bench_post_spec spec = {.num = num, .channel = 1u, .state = EDITORIAL_POST_SCHEDULED_STATE, .text = "Post",
                                             .stamp_us = stamp_us,
                                             .event_start_utc = PAGING_NOW_UTC + half_hours * 1800};
        posting_view_bench_seed_post(&spec);
        posting_view_bench_seed_pub(&pub);
        paging_seed_alert(num);
    }
}

static void paging_expect_order(ctest_t *test, uint8_t action, const uint32_t *nums, size_t count) {
    const char *label = action == POSTING_TOOL_WAITING ? "\npub " : " post_id=";
    const char *cursor;
    paging_page(test, action, 0u);
    cursor = paging_bench.rendered;
    for (size_t index = 0; index < count; index++) {
        cursor = strstr(cursor, label);
        CHECK(test, cursor != NULL);
        if (cursor == NULL) return;
        cursor += strlen(label);
        CHECK_EQ_U64(test, paging_number(cursor + 24), nums[index]);
    }
}

static void t_upcoming_events_come_before_ended_ones(ctest_t *test) {
    static const uint32_t FIRST[7] = {41u, 42u, 43u, 44u, 45u, 1u, 2u};
    paging_seed_dated(test, 40u, 5u);
    paging_expect_order(test, POSTING_TOOL_WAITING, FIRST, 7u);
    paging_expect_order(test, POSTING_TOOL_ALERTS, FIRST, 7u);
    paging_walk(test, POSTING_TOOL_WAITING, "\npub ", 45u);
    paging_walk(test, POSTING_TOOL_ALERTS, " post_id=", 45u);
}

static void t_rows_without_a_date_stand_between(ctest_t *test) {
    static const uint32_t ORDER[3] = {3u, 2u, 1u};
    paging_seed_dated(test, 1u, 2u);
    posting_view_bench_posts()->entries[1].event_start_utc = 0;
    paging_expect_order(test, POSTING_TOOL_WAITING, ORDER, 3u);
}

static void t_an_event_that_has_not_ended_stays_in_front(ctest_t *test) {
    static const uint32_t ORDER[2] = {1u, 2u};
    posting_content_event *event;
    paging_seed_dated(test, 1u, 1u);
    event = &posting_view_bench_content()->events[0];
    memcpy(event->event_id, posting_view_bench_posts()->entries[0].event_id, sizeof event->event_id);
    event->used = 1u;
    event->has_core = 1u;
    event->start_utc = PAGING_NOW_UTC - 86400;
    event->end_utc = PAGING_NOW_UTC + 60;
    paging_expect_order(test, POSTING_TOOL_WAITING, ORDER, 2u);
}

static void t_an_offset_past_the_end_says_so(ctest_t *test) {
    paging_seed(test, 17u);
    paging_page(test, POSTING_TOOL_WAITING, 17u);
    CHECK(test, strstr(paging_bench.rendered, "waiting: 17\nno rows at offset=17; the list has 17\n") != NULL);
    CHECK(test, strstr(paging_bench.rendered, "more=") == NULL);
    paging_page(test, POSTING_TOOL_ALERTS, 40u);
    CHECK(test, strstr(paging_bench.rendered, "no rows at offset=40; the list has 17\n") != NULL);
}

static void paging_seed_nowhere(ctest_t *test, uint32_t num) {
    posting_content_state *content = posting_view_bench_content();
    const posting_view_bench_post_spec spec = {.num = num, .channel = 1u, .state = EDITORIAL_POST_APPROVED_STATE, .text = "Post",
                                               .stamp_us = POSTING_VIEW_BENCH_BASE_US + num,
                                               .event_start_utc = PAGING_START_UTC + (int64_t)num * 86400};
    editorial_post_drafted fact = {.event_start_utc = spec.event_start_utc, .revision = 1, .text_bytes = 4, .channel = 1, .brand = 1,
                                   .lang = {'e', 'n'}};
    posting_view_bench_id(fact.post_id, 0x10u, num);
    posting_approval_mark_no_event(fact.event_id);
    posting_view_bench_seed_post(&spec);
    CHECK(test, posting_content_kit_post(content, &fact, "Post"));
    CHECK(test, posting_content_kit_approve(content, fact.post_id));
}

static void t_posts_without_a_destination_stand_beside_other_alerts(ctest_t *test) {
    CHECK(test, posting_view_bench_open(&paging_bench));
    posting_view_bench_content()->channels[0].has_desc = 1;
    posting_view_bench_content()->channels[0].desc = (editorial_channel_desc){.channel = 1, .mode = EDITORIAL_MODE_API, .service = 1, .enabled = 1};
    for (uint32_t num = 1u; num <= PAGING_NOWHERE; num++) paging_seed_nowhere(test, num);
    paging_walk(test, POSTING_TOOL_WAITING, "\npost ", PAGING_NOWHERE);
    paging_walk(test, POSTING_TOOL_ALERTS, " subject=", PAGING_NOWHERE);
    for (uint32_t num = PAGING_NOWHERE + 1u; num <= PAGING_NOWHERE + 20u; num++) paging_seed_alert(num);
    paging_walk(test, POSTING_TOOL_ALERTS, " subject=", PAGING_NOWHERE + 20u);
}

static bool paging_nowhere_says(ctest_t *test, uint8_t pub_state, const char *words) {
    const posting_view_bench_pub_spec pub = {.num = 1u, .channel = 1u, .state = pub_state, .stamp_us = POSTING_VIEW_BENCH_BASE_US};
    publications_record *record = &posting_view_bench_pubs()->records[0];
    CHECK(test, posting_view_bench_open(&paging_bench));
    posting_view_bench_content()->channels[0].has_desc = 1;
    posting_view_bench_content()->channels[0].desc = (editorial_channel_desc){.channel = 1, .mode = EDITORIAL_MODE_API, .service = 1, .enabled = 1};
    paging_seed_nowhere(test, 1u);
    posting_view_bench_seed_pub(&pub);
    CHECK(test, posting_view_facts_pub_id(&posting_view_bench_posts()->entries[0], record->pub_id));
    paging_page(test, POSTING_TOOL_ALERTS, 0u);
    return strstr(paging_bench.rendered, words) != NULL;
}

static void t_a_post_that_was_handed_over_is_not_told_to_wait(ctest_t *test) {
    static const char lost[] = "this post is on its way already and fails all the same: then withdraw it, call edit, approve it and schedule it again";
    CHECK(test, paging_nowhere_says(test, EDITORIAL_PUB_IN_FLIGHT_STATE, lost));
    CHECK(test, paging_nowhere_says(test, EDITORIAL_PUB_DUE_STATE, lost));
    CHECK(test, strstr(paging_bench.rendered, "goes out at its time") == NULL);
    CHECK(test, !paging_nowhere_says(test, EDITORIAL_PUB_FAILED_STATE, "no_destination"));
}

CTEST_SUITE("posting_view_paging",
            {"a_post_that_was_handed_over_is_not_told_to_wait", t_a_post_that_was_handed_over_is_not_told_to_wait},
            {"posts_without_a_destination_stand_beside_other_alerts", t_posts_without_a_destination_stand_beside_other_alerts},
            {"no_rows", t_no_rows},
            {"one_row", t_one_row},
            {"sixteen_rows", t_sixteen_rows},
            {"seventeen_rows", t_seventeen_rows},
            {"two_hundred_waiting_rows", t_two_hundred_waiting_rows},
            {"two_hundred_alert_rows", t_two_hundred_alert_rows},
            {"waiting_starts_with_the_earliest_event", t_waiting_starts_with_the_earliest_event},
            {"alerts_start_with_the_earliest_event", t_alerts_start_with_the_earliest_event},
            {"upcoming_events_come_before_ended_ones", t_upcoming_events_come_before_ended_ones},
            {"rows_without_a_date_stand_between", t_rows_without_a_date_stand_between},
            {"an_event_that_has_not_ended_stays_in_front", t_an_event_that_has_not_ended_stays_in_front},
            {"an_offset_past_the_end_says_so", t_an_offset_past_the_end_says_so})
