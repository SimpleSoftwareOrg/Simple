#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/page/catalog/page_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { PAGE_PAYLOAD_ROOM = 49500, PAGE_EVENT_HEAD = 32, PAGE_EVENT_MOST = 65536 };

static unsigned char payload[PAGE_PAYLOAD_ROOM];

static evcat_validity page_verdict(const ev_entry *entry, const void *fixed, size_t bytes, uint32_t length) {
    memset(payload, 'x', sizeof payload);
    memcpy(payload, fixed, bytes);
    evcat_validity layout = evcat_layout(entry, payload, length);
    return layout != EVCAT_VALID ? layout : evcat_values(entry, payload, length);
}

static evcat_validity asked_verdict(const page_asked *asked) {
    return page_verdict(&page_asked_entry, asked, sizeof *asked, 24u + asked->email_bytes + asked->text_bytes);
}

static evcat_validity answered_verdict(const page_answered *answered) {
    return page_verdict(&page_answered_entry, answered, sizeof *answered, 24u + answered->text_bytes);
}

static void t_an_action_has_exactly_its_length(ctest_t *test) {
    page_asked asked = {.starts = 4, .conn = 77, .email_bytes = 5, .text_bytes = 9, .route = 1};
    CHECK_EQ_I64(test, page_verdict(&page_asked_entry, &asked, sizeof asked, 38), EVCAT_VALID);
    CHECK(test, page_verdict(&page_asked_entry, &asked, sizeof asked, 37) != EVCAT_VALID);
    CHECK(test, page_verdict(&page_asked_entry, &asked, sizeof asked, 39) != EVCAT_VALID);
    CHECK(test, page_verdict(&page_asked_entry, &asked, sizeof asked, 23) != EVCAT_VALID);
}

static void t_an_action_names_a_request_of_any_start(ctest_t *test) {
    page_asked asked = {.starts = UINT64_MAX, .conn = 1, .email_bytes = 5, .text_bytes = 9, .route = 1};
    CHECK_EQ_I64(test, asked_verdict(&asked), EVCAT_VALID);
    asked.starts = 0;
    asked.conn = 9223372036854775807u;
    CHECK_EQ_I64(test, asked_verdict(&asked), EVCAT_VALID);
    asked.conn = 9223372036854775808u;
    CHECK_EQ_I64(test, asked_verdict(&asked), EVCAT_OUT_OF_RANGE);
    asked.conn = 0;
    CHECK_EQ_I64(test, asked_verdict(&asked), EVCAT_OUT_OF_RANGE);
}

static void t_an_action_carries_an_email_and_a_text(ctest_t *test) {
    page_asked asked = {.starts = 4, .conn = 77, .email_bytes = 1, .text_bytes = 2, .route = 1};
    CHECK_EQ_I64(test, asked_verdict(&asked), EVCAT_VALID);
    asked.email_bytes = 0;
    CHECK_EQ_I64(test, asked_verdict(&asked), EVCAT_OUT_OF_RANGE);
    asked.email_bytes = 256;
    CHECK_EQ_I64(test, asked_verdict(&asked), EVCAT_OUT_OF_RANGE);
    asked.email_bytes = 255;
    CHECK_EQ_I64(test, asked_verdict(&asked), EVCAT_VALID);
    asked.text_bytes = 1;
    CHECK_EQ_I64(test, asked_verdict(&asked), EVCAT_OUT_OF_RANGE);
}

static void t_an_action_text_is_at_most_49152_bytes(ctest_t *test) {
    page_asked asked = {.starts = 4, .conn = 77, .email_bytes = 1, .text_bytes = 49152, .route = 1};
    CHECK_EQ_I64(test, asked_verdict(&asked), EVCAT_VALID);
    asked.text_bytes = 49153;
    CHECK_EQ_I64(test, asked_verdict(&asked), EVCAT_OUT_OF_RANGE);
}

static void t_an_action_has_one_route_and_zero_reserved_bytes(ctest_t *test) {
    page_asked asked = {.starts = 4, .conn = 77, .email_bytes = 5, .text_bytes = 9, .route = 0};
    CHECK_EQ_I64(test, asked_verdict(&asked), EVCAT_OUT_OF_RANGE);
    asked.route = 2;
    CHECK_EQ_I64(test, asked_verdict(&asked), EVCAT_OUT_OF_RANGE);
    asked.route = 1;
    for (uint32_t index = 0; index < 3; index++) {
        memset(asked.reserved, 0, sizeof asked.reserved);
        asked.reserved[index] = 1;
        CHECK_EQ_I64(test, asked_verdict(&asked), EVCAT_NOT_ZERO);
    }
}

static void t_the_largest_action_fits_one_event(ctest_t *test) {
    page_asked asked = {.starts = 4, .conn = 77, .email_bytes = 255, .text_bytes = 49152, .route = 1};
    CHECK_EQ_I64(test, page_verdict(&page_asked_entry, &asked, sizeof asked, 49431), EVCAT_VALID);
    CHECK_EQ_U64(test, evcat_payload_max(&page_asked_entry), 49431);
    CHECK(test, evcat_payload_max(&page_asked_entry) + PAGE_EVENT_HEAD <= PAGE_EVENT_MOST);
}

static void t_an_answer_has_exactly_its_length(ctest_t *test) {
    page_answered answered = {.starts = 4, .conn = 77, .number = 3, .status = 200, .text_bytes = 6};
    CHECK_EQ_I64(test, page_verdict(&page_answered_entry, &answered, sizeof answered, 30), EVCAT_VALID);
    CHECK(test, page_verdict(&page_answered_entry, &answered, sizeof answered, 29) != EVCAT_VALID);
    CHECK(test, page_verdict(&page_answered_entry, &answered, sizeof answered, 31) != EVCAT_VALID);
}

static void t_an_answer_keeps_its_status_and_request_in_range(ctest_t *test) {
    page_answered answered = {.starts = 4, .conn = 1, .number = UINT32_MAX, .status = 599};
    CHECK_EQ_I64(test, answered_verdict(&answered), EVCAT_VALID);
    answered.status = 600;
    CHECK_EQ_I64(test, answered_verdict(&answered), EVCAT_OUT_OF_RANGE);
    answered.status = 199;
    CHECK_EQ_I64(test, answered_verdict(&answered), EVCAT_OUT_OF_RANGE);
    answered.status = 200;
    CHECK_EQ_I64(test, answered_verdict(&answered), EVCAT_VALID);
    answered.conn = 0;
    CHECK_EQ_I64(test, answered_verdict(&answered), EVCAT_OUT_OF_RANGE);
    answered.conn = 9223372036854775808u;
    CHECK_EQ_I64(test, answered_verdict(&answered), EVCAT_OUT_OF_RANGE);
}

static void t_an_answer_sentence_is_at_most_512_bytes(ctest_t *test) {
    page_answered answered = {.starts = 4, .conn = 77, .status = 409, .text_bytes = 512};
    CHECK_EQ_I64(test, answered_verdict(&answered), EVCAT_VALID);
    CHECK_EQ_U64(test, evcat_payload_max(&page_answered_entry), 536);
    answered.text_bytes = 513;
    CHECK(test, answered_verdict(&answered) != EVCAT_VALID);
    answered.text_bytes = 0;
    CHECK_EQ_I64(test, answered_verdict(&answered), EVCAT_VALID);
}

CTEST_SUITE("page_payload",
            {"an_action_has_exactly_its_length", t_an_action_has_exactly_its_length},
            {"an_action_names_a_request_of_any_start", t_an_action_names_a_request_of_any_start},
            {"an_action_carries_an_email_and_a_text", t_an_action_carries_an_email_and_a_text},
            {"an_action_text_is_at_most_49152_bytes", t_an_action_text_is_at_most_49152_bytes},
            {"an_action_has_one_route_and_zero_reserved_bytes", t_an_action_has_one_route_and_zero_reserved_bytes},
            {"the_largest_action_fits_one_event", t_the_largest_action_fits_one_event},
            {"an_answer_has_exactly_its_length", t_an_answer_has_exactly_its_length},
            {"an_answer_keeps_its_status_and_request_in_range", t_an_answer_keeps_its_status_and_request_in_range},
            {"an_answer_sentence_is_at_most_512_bytes", t_an_answer_sentence_is_at_most_512_bytes})
