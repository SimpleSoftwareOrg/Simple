#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_approval_kit.h"

enum { APPROVAL_GOOGLE = 3 };

static void approval_restrict(ctest_t *test, const char *term) {
    static _Alignas(8) unsigned char room[EDITORIAL_RULE_TERM_BYTES + EDITORIAL_RULE_TERM_MAX];
    editorial_rule_term rule = {0};
    const size_t len = strlen(term);
    memcpy(&rule.term_bytes, &len, sizeof rule.term_bytes);
    memcpy(room, &rule, EDITORIAL_RULE_TERM_BYTES);
    memcpy(room + EDITORIAL_RULE_TERM_BYTES, term, len);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_TERM_ADDED, room,
                                          (uint32_t)(EDITORIAL_RULE_TERM_BYTES + len)), EVSTEP_DONE);
}

static void approval_draft_with_words(ctest_t *test, uint8_t channel, const char *name, const char *slug) {
    approval_kit_open(test, channel, 0);
    approval_kit_name(test, name);
    approval_kit_slug(test, slug);
    approval_restrict(test, "casino");
    approval_restrict(test, "free drinks");
    approval_kit_draft(test, channel);
}

static void t_a_google_post_is_refused_for_a_term_in_the_event_name(ctest_t *test) {
    approval_draft_with_words(test, APPROVAL_GOOGLE, "Winter Casino Show", "winter-show-01-15");
    CHECK(test, !approval_kit_approve(test));
    CHECK(test, approval_kit_says("the event's name has a restricted term (\"Casino\"): change it in the calendar"));
}

static void t_a_google_post_is_refused_for_a_term_in_the_page_address(ctest_t *test) {
    approval_draft_with_words(test, APPROVAL_GOOGLE, "Winter Show", "winter-free_drinks-01-15");
    CHECK(test, !approval_kit_approve(test));
    CHECK(test, approval_kit_says("the event's page address has a restricted term"));
}

static void t_a_google_post_with_clean_calendar_words_is_approved(ctest_t *test) {
    approval_draft_with_words(test, APPROVAL_GOOGLE, "Winter Show", "winter-show-01-15");
    CHECK(test, approval_kit_approve(test));
}

static void t_a_channel_that_sends_no_event_name_does_not_judge_it(ctest_t *test) {
    approval_draft_with_words(test, 1, "Winter Casino Show", "winter-casino-01-15");
    CHECK(test, approval_kit_approve(test));
}

static void t_show_says_before_the_approval_why_it_will_be_refused(ctest_t *test) {
    approval_draft_with_words(test, APPROVAL_GOOGLE, "Winter Casino Show", "winter-show-01-15");
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("cannot be approved: the event's name has a restricted term"));
}

static void approval_desk_forbids_prices(ctest_t *test) {
    const editorial_rule_cadence_set rule = {.channel = 1u, .forbid_prices = 1u};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_CADENCE_SET, &rule, sizeof rule), EVSTEP_DONE);
}

static void approval_ticket(ctest_t *test, int64_t price) {
    static _Alignas(8) unsigned char room[sizeof(calendar_event_tickets_set) + sizeof(posting_event_ticket)];
    calendar_event_tickets_set head = {.count = 1u};
    const posting_event_ticket row = {.price = price, .en_len = 5u, .name_en = "Entry"};
    posting_bench_id(head.event_id, 0x20u, APPROVAL_KIT_EVENT);
    memcpy(room, &head, sizeof head);
    memcpy(room + sizeof head, &row, sizeof row);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET, room, sizeof room),
                 EVSTEP_DONE);
}

static void approval_lineup(ctest_t *test, const char *names) {
    static _Alignas(8) unsigned char room[256];
    calendar_event_content_set head = {.djs_bytes = (uint16_t)strlen(names)};
    posting_bench_id(head.event_id, 0x20u, APPROVAL_KIT_EVENT);
    memcpy(room, &head, sizeof head);
    memcpy(room + sizeof head, names, head.djs_bytes);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, room,
                                            (uint32_t)sizeof head + head.djs_bytes), EVSTEP_DONE);
}

static void approval_desk_open(ctest_t *test) {
    const e2e_chan_spec chan = {.channel = 1u, .mode = EDITORIAL_MODE_DESK, .service = 1u, .outcome_class = 4u, .image_max = 4u};
    approval_kit_open(test, 1, 0);
    CHECK_EQ_I64(test, e2e_set_channel(approval_kit_bench(), &chan), EVSTEP_DONE);
    approval_restrict(test, "casino");
}

static void t_a_desk_ticket_price_is_refused_where_prices_are_forbidden(ctest_t *test) {
    approval_desk_open(test);
    approval_ticket(test, 2000);
    approval_desk_forbids_prices(test);
    approval_kit_draft(test, 1);
    CHECK(test, !approval_kit_approve(test));
    CHECK(test, approval_kit_says("the event has a ticket price, and this channel forbids prices"));
}

static void t_a_desk_free_entry_passes_where_prices_are_forbidden(ctest_t *test) {
    approval_desk_open(test);
    approval_ticket(test, 0);
    approval_desk_forbids_prices(test);
    approval_kit_draft(test, 1);
    CHECK(test, approval_kit_approve(test));
}

static void t_a_desk_ticket_price_passes_where_prices_are_allowed(ctest_t *test) {
    approval_desk_open(test);
    approval_ticket(test, 2000);
    approval_kit_draft(test, 1);
    CHECK(test, approval_kit_approve(test));
}

static void t_a_desk_plan_is_refused_for_a_term_in_the_lineup(ctest_t *test) {
    approval_desk_open(test);
    approval_lineup(test, "DJ Casino");
    approval_kit_draft(test, 1);
    CHECK(test, !approval_kit_approve(test));
    CHECK(test, approval_kit_says("the event's lineup has a restricted term"));
}

static void t_the_next_refusal_names_its_own_field(ctest_t *test) {
    approval_draft_with_words(test, APPROVAL_GOOGLE, "Winter Casino Show", "winter-show-01-15");
    CHECK(test, !approval_kit_approve(test));
    approval_kit_name(test, "Winter Show");
    approval_restrict(test, "dance");
    CHECK(test, !approval_kit_approve(test));
    CHECK(test, approval_kit_says("the post text has a restricted term (\"dance\"): edit the text"));
    CHECK(test, !approval_kit_says("the event's name"));
}

static void period_of_the_draft(ctest_t *test) {
    static const char label[] = "content_hash: ";
    static char args[512];
    const posts_entry *post = approval_kit_post();
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    const char *found = strstr(approval_kit_reply(), label);
    CHECK(test, found != NULL);
    if (found == NULL) return;
    (void)snprintf(args, sizeof args, "{\"from_utc\":1,\"to_utc\":4102444800,\"items\":[{\"post_id\":"
                   "\"100000000000000000000000000000%02x\",\"content_hash\":\"%.64s\"}]}", post->post_id[15],
                   found + strlen(label));
    (void)approval_kit_tool(test, POSTING_TOOL_APPROVE_PERIOD, args);
    e2e_drain_editorial(approval_kit_bench(), 6);
}

static void period_draft_with_term(ctest_t *test, const char *term) {
    static _Alignas(8) unsigned char room[EDITORIAL_RULE_TERM_BYTES + EDITORIAL_RULE_TERM_MAX];
    const editorial_rule_week_batch week = {.channel = 1u, .enabled = 1u};
    editorial_rule_term rule = {0};
    const size_t len = strlen(term);
    approval_kit_open(test, 1, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_WEEK_BATCH_SET, &week, sizeof week), EVSTEP_DONE);
    memcpy(&rule.term_bytes, &len, sizeof rule.term_bytes);
    memcpy(room, &rule, EDITORIAL_RULE_TERM_BYTES);
    memcpy(room + EDITORIAL_RULE_TERM_BYTES, term, len);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_TERM_ADDED, room,
                                          (uint32_t)(EDITORIAL_RULE_TERM_BYTES + len)), EVSTEP_DONE);
    approval_kit_draft(test, 1);
    period_of_the_draft(test);
}

static void t_a_week_approval_refuses_a_draft_with_a_term(ctest_t *test) {
    period_draft_with_term(test, "dance");
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), 0u);
}

static void t_a_week_approval_takes_the_draft_without_it(ctest_t *test) {
    period_draft_with_term(test, "casino");
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), 1u);
}

static void t_an_approval_of_a_period_names_the_field_and_the_words(ctest_t *test) {
    approval_draft_with_words(test, APPROVAL_GOOGLE, "Winter Casino Show", "winter-show-01-15");
    period_of_the_draft(test);
    CHECK(test, approval_kit_says("approved=0 refused=1"));
    CHECK(test, approval_kit_says("refused: the event's name has a restricted term (\"Casino\"): change it in the calendar"));
}

typedef struct approval_content_case {
    const char *short_en;
    const char *dress_en;
    const char *ticket_name;
    const char *refusal;
} approval_content_case;

static size_t approval_put(unsigned char *room, size_t used, const char *words, uint16_t *length) {
    *length = (uint16_t)strlen(words);
    memcpy(room + used, words, *length);
    return used + *length;
}

static void approval_content_words(ctest_t *test, const approval_content_case *item) {
    static _Alignas(8) unsigned char room[256];
    calendar_event_content_set head = {0};
    size_t used = sizeof head;
    posting_bench_id(head.event_id, 0x20u, APPROVAL_KIT_EVENT);
    used = approval_put(room, used, item->short_en, &head.short_description_en_bytes);
    used = approval_put(room, used, item->dress_en, &head.dress_code_bytes);
    memcpy(room, &head, sizeof head);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, room,
                                            (uint32_t)used), EVSTEP_DONE);
}

static void approval_named_ticket(ctest_t *test, const char *name) {
    static _Alignas(8) unsigned char room[sizeof(calendar_event_tickets_set) + sizeof(posting_event_ticket)];
    calendar_event_tickets_set head = {.count = 1u};
    posting_event_ticket row = {.en_len = (uint8_t)strlen(name)};
    memcpy(row.name_en, name, row.en_len);
    posting_bench_id(head.event_id, 0x20u, APPROVAL_KIT_EVENT);
    memcpy(room, &head, sizeof head);
    memcpy(room + sizeof head, &row, sizeof row);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET, room, sizeof room),
                 EVSTEP_DONE);
}

static void t_every_calendar_text_of_a_desk_plan_is_judged(ctest_t *test) {
    static const approval_content_case cases[] = {
        {"A casino night", "Black", "Entry", "the event's short text has a restricted term"},
        {"A quiet night", "Casino chic", "Entry", "the event's dress code has a restricted term"},
        {"A quiet night", "Black", "Casino pass", "a ticket name has a restricted term"}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        approval_desk_open(test);
        approval_content_words(test, &cases[index]);
        approval_named_ticket(test, cases[index].ticket_name);
        approval_kit_draft(test, 1);
        CHECK(test, !approval_kit_approve(test));
        CHECK(test, approval_kit_says(cases[index].refusal));
    }
}

CTEST_SUITE("posting_outgoing_system",
            {"a_google_post_is_refused_for_a_term_in_the_event_name", t_a_google_post_is_refused_for_a_term_in_the_event_name},
            {"a_google_post_is_refused_for_a_term_in_the_page_address", t_a_google_post_is_refused_for_a_term_in_the_page_address},
            {"a_google_post_with_clean_calendar_words_is_approved", t_a_google_post_with_clean_calendar_words_is_approved},
            {"a_channel_that_sends_no_event_name_does_not_judge_it", t_a_channel_that_sends_no_event_name_does_not_judge_it},
            {"show_says_before_the_approval_why_it_will_be_refused", t_show_says_before_the_approval_why_it_will_be_refused},
            {"a_desk_ticket_price_is_refused_where_prices_are_forbidden", t_a_desk_ticket_price_is_refused_where_prices_are_forbidden},
            {"a_desk_free_entry_passes_where_prices_are_forbidden", t_a_desk_free_entry_passes_where_prices_are_forbidden},
            {"a_desk_ticket_price_passes_where_prices_are_allowed", t_a_desk_ticket_price_passes_where_prices_are_allowed},
            {"a_desk_plan_is_refused_for_a_term_in_the_lineup", t_a_desk_plan_is_refused_for_a_term_in_the_lineup},
            {"the_next_refusal_names_its_own_field", t_the_next_refusal_names_its_own_field},
            {"an_approval_of_a_period_names_the_field_and_the_words", t_an_approval_of_a_period_names_the_field_and_the_words},
            {"every_calendar_text_of_a_desk_plan_is_judged", t_every_calendar_text_of_a_desk_plan_is_judged},
            {"a_week_approval_names_the_field_in_its_line", t_a_week_approval_names_the_field_in_its_line},
            {"a_week_approval_refuses_a_draft_with_a_term", t_a_week_approval_refuses_a_draft_with_a_term},
            {"a_week_approval_takes_the_draft_without_it", t_a_week_approval_takes_the_draft_without_it})
