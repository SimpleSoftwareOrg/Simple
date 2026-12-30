#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_seen/src/d1_seen_glue.h"

enum { PAGE_GO = 40, FIRST_US = 5000000 };

static d1_seen_rows loose;
static d1_seen_rows before;
static const int64_t full_us = (int64_t)D1_SEEN_FULL_EVERY_S * 1000000;
static const ev_head at_once = {.time_us = FIRST_US};

static void ident_of(uint32_t number, uint8_t ident[D1_ID_BYTES]) {
    memset(ident, 0, D1_ID_BYTES);
    ident[D1_ID_BYTES - 2] = (uint8_t)(number >> 8);
    ident[D1_ID_BYTES - 1] = (uint8_t)number;
}

static ev_bytes text_of(const char *text) {
    return (ev_bytes){.bytes = (const unsigned char *)text, .len = (uint32_t)strlen(text)};
}

static calendar_put_content texts_put(uint32_t number, const char *text) {
    calendar_put_content put;
    memset(&put, 0, sizeof put);
    ident_of(number, put.event_id);
    put.description_en_bytes = (uint16_t)strlen(text);
    return put;
}

static void put_all(uint32_t number, const char *text) {
    calendar_put_content texts = texts_put(number, text);
    calendar_put_tickets tickets;
    calendar_put_images images;
    memset(&tickets, 0, sizeof tickets);
    memset(&images, 0, sizeof images);
    ident_of(number, tickets.event_id);
    ident_of(number, images.event_id);
    d1_seen_rows_on_put_content(&loose, &at_once, &texts, text_of(text));
    d1_seen_rows_on_put_tickets(&loose, &at_once, &tickets, text_of(""));
    d1_seen_rows_on_put_images(&loose, &at_once, &images, text_of(""));
}

static bool texts_same(uint32_t number, const char *text) {
    calendar_put_content put = texts_put(number, text);
    d1_seen_content_put part = {.ident = put.event_id, .part = D1_SEEN_TEXTS};
    part.digest = d1_seen_mix(d1_seen_mix(d1_seen_start, &put, sizeof put), text, strlen(text));
    return d1_seen_content_same(&loose, &part);
}

static bool tickets_same(uint32_t number) {
    calendar_put_tickets put;
    d1_seen_content_put part = {.ident = put.event_id, .part = D1_SEEN_TICKETS};
    memset(&put, 0, sizeof put);
    ident_of(number, put.event_id);
    part.digest = d1_seen_mix(d1_seen_start, &put, sizeof put);
    return d1_seen_content_same(&loose, &part);
}

static void t_each_part_of_an_event_is_seen_for_itself(ctest_t *test) {
    memset(&loose, 0, sizeof loose);
    CHECK(test, !texts_same(7, "Night") && !tickets_same(7));
    put_all(7, "Night");
    CHECK(test, texts_same(7, "Night") && tickets_same(7));
    CHECK(test, !texts_same(7, "Late night") && !texts_same(8, "Night"));
}

static void t_a_changed_text_leaves_the_tickets_seen(ctest_t *test) {
    calendar_put_content changed = texts_put(7, "Late night");
    memset(&loose, 0, sizeof loose);
    put_all(7, "Night");
    d1_seen_rows_on_put_content(&loose, &at_once, &changed, text_of("Late night"));
    CHECK(test, texts_same(7, "Late night") && !texts_same(7, "Night") && tickets_same(7));
    CHECK_EQ_U64(test, loose.content_count, 1);
    loose.full[D1_SEEN_CONTENT] = 1;
    CHECK(test, !texts_same(7, "Late night") && !tickets_same(7));
}

static void t_the_same_put_again_changes_nothing(ctest_t *test) {
    memset(&loose, 0, sizeof loose);
    put_all(7, "Night");
    before = loose;
    put_all(7, "Night");
    CHECK(test, memcmp(&before, &loose, sizeof loose) == 0);
}

static void t_a_removed_event_is_forgotten_and_the_next_listing_is_full(ctest_t *test) {
    calendar_drop_event gone;
    memset(&loose, 0, sizeof loose);
    for (uint32_t number = 1; number <= 3; number++) put_all(number, "Night");
    loose.full_at_us[D1_SEEN_CONTENT] = FIRST_US;
    ident_of(1, gone.event_id);
    d1_seen_rows_on_event_removed(&loose, &at_once, &gone);
    CHECK(test, !texts_same(1, "Night") && texts_same(2, "Night") && texts_same(3, "Night"));
    CHECK_EQ_U64(test, loose.content_count, 2);
    CHECK_EQ_I64(test, loose.full_at_us[D1_SEEN_CONTENT], 0);
    d1_seen_rows_on_event_removed(&loose, &at_once, &gone);
    CHECK_EQ_U64(test, loose.content_count, 2);
}

static void t_an_event_past_the_table_is_always_put(ctest_t *test) {
    memset(&loose, 0, sizeof loose);
    for (uint32_t number = 1; number <= D1_SEEN_CONTENTS + 1u; number++) put_all(number, "Night");
    CHECK_EQ_U64(test, loose.content_count, D1_SEEN_CONTENTS);
    CHECK(test, texts_same(D1_SEEN_CONTENTS, "Night"));
    CHECK(test, !texts_same(D1_SEEN_CONTENTS + 1u, "Night"));
    loose.content_count = UINT32_MAX;
    CHECK(test, !texts_same(D1_SEEN_CONTENTS + 1u, "Night"));
}

static void page(uint16_t number, uint16_t rows, uint8_t outcome, int64_t time_us) {
    ev_head head = {.time_us = time_us, .seq = PAGE_GO};
    d1_arg_page arg = {.page = number};
    d1_done_page done = {.rows = rows, .readers = loose.readers};
    outcall_go sent = {.operation = D1_OP_EVENT_CONTENT};
    outcall_result result = {.go_seq = PAGE_GO, .outcome = outcome};
    memcpy(sent.arg, &arg, sizeof arg);
    memcpy(result.done_arg, &done, sizeof done);
    d1_seen_rows_on_go(&loose, &head, &sent);
    d1_seen_rows_on_result(&loose, &head, &result);
}

static void t_a_full_listing_of_content_ends_with_its_last_page(ctest_t *test) {
    memset(&loose, 0, sizeof loose);
    page(0, D1_SEEN_CONTENT_PAGE, OUTCALL_OUTCOME_OK, FIRST_US);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_CONTENT], 1);
    CHECK_EQ_I64(test, loose.full_at_us[D1_SEEN_CONTENT], 0);
    page(1, 0, OUTCALL_OUTCOME_OK, FIRST_US + 1);
    CHECK_EQ_I64(test, loose.full_at_us[D1_SEEN_CONTENT], FIRST_US + 1);
    page(0, 3, OUTCALL_OUTCOME_OK, FIRST_US + full_us);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_CONTENT], 0);
    page(0, 0, OUTCALL_OUTCOME_TIMEOUT, FIRST_US + 1 + full_us);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_CONTENT], 1);
    CHECK_EQ_I64(test, loose.full_at_us[D1_SEEN_CONTENT], 0);
}

static void t_an_overflow_of_events_is_left_to_the_events(ctest_t *test) {
    memset(&loose, 0, sizeof loose);
    loose.overflow = 1;
    loose.full_at_us[D1_SEEN_CONTENT] = FIRST_US;
    page(0, 3, OUTCALL_OUTCOME_OK, FIRST_US + 1);
    CHECK_EQ_U64(test, loose.full[D1_SEEN_CONTENT], 0);
    CHECK_EQ_U64(test, loose.overflow, 1);
}

CTEST_SUITE("d1_seen_contents",
            {"each_part_of_an_event_is_seen_for_itself", t_each_part_of_an_event_is_seen_for_itself},
            {"a_changed_text_leaves_the_tickets_seen", t_a_changed_text_leaves_the_tickets_seen},
            {"the_same_put_again_changes_nothing", t_the_same_put_again_changes_nothing},
            {"a_removed_event_is_forgotten_and_the_next_listing_is_full",
             t_a_removed_event_is_forgotten_and_the_next_listing_is_full},
            {"an_event_past_the_table_is_always_put", t_an_event_past_the_table_is_always_put},
            {"a_full_listing_of_content_ends_with_its_last_page",
             t_a_full_listing_of_content_ends_with_its_last_page},
            {"an_overflow_of_events_is_left_to_the_events", t_an_overflow_of_events_is_left_to_the_events})
