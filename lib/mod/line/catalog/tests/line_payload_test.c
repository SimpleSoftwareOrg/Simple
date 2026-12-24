#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/line/catalog/line_catalog.h"
#include "lib/rt/evcat/evcat.h"

static _Alignas(8) unsigned char payload[LINE_TEXT_BYTES + LINE_TEXT_MOST + 8];

static evcat_validity verdict(const ev_entry *entry, const void *fixed, uint32_t tail_bytes) {
    uint32_t length = entry->fixed_bytes + tail_bytes;
    evcat_validity layout;
    memset(payload, 'x', sizeof payload);
    memcpy(payload, fixed, entry->fixed_bytes);
    layout = evcat_layout(entry, payload, length);
    return layout == EVCAT_VALID ? evcat_values(entry, payload, length) : layout;
}

static evcat_validity text_verdict(uint64_t number, uint32_t connection, uint32_t length) {
    const line_text fixed = {.number = number, .connection = connection, .length = length};
    evcat_validity came = verdict(&line_in_entry, &fixed, length);
    evcat_validity went = verdict(&line_out_entry, &fixed, length);
    return came == went ? came : EVCAT_LONG;
}

static void t_a_text_has_0_to_16384_bytes(ctest_t *test) {
    CHECK_EQ_I64(test, text_verdict(1, 1, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, text_verdict(1, 1, LINE_TEXT_MOST), EVCAT_VALID);
    CHECK(test, text_verdict(1, 1, LINE_TEXT_MOST + 1) != EVCAT_VALID);
}

static void t_numbers_begin_at_1_and_places_end_at_4(ctest_t *test) {
    CHECK_EQ_I64(test, text_verdict(INT64_MAX, LINE_CONNECTIONS, 3), EVCAT_VALID);
    CHECK_EQ_I64(test, text_verdict(0, 1, 3), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, text_verdict(1, 0, 3), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, text_verdict(1, LINE_CONNECTIONS + 1, 3), EVCAT_OUT_OF_RANGE);
}

static void t_a_length_that_is_not_the_text_is_refused(ctest_t *test) {
    const line_text fixed = {.number = 1, .connection = 1, .length = 5};
    CHECK_EQ_I64(test, verdict(&line_in_entry, &fixed, 4), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, verdict(&line_in_entry, &fixed, 6), EVCAT_TAIL_MISMATCH);
}

static void t_the_small_entries_have_their_ranges(ctest_t *test) {
    line_opened opened = {.connection = LINE_CONNECTIONS};
    line_closed closed = {.connection = 1, .reason = LINE_CLOSED_REPLACED};
    line_taken taken = {.number = 1, .connection = 1};
    line_refused refused = {.number = 1, .connection = 1, .reason = LINE_REFUSED_NUMBER};
    CHECK_EQ_I64(test, verdict(&line_opened_entry, &opened, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict(&line_closed_entry, &closed, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict(&line_taken_entry, &taken, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict(&line_refused_entry, &refused, 0), EVCAT_VALID);
    opened.connection = 0;
    closed.reason++;
    taken.number = 0;
    refused.reason++;
    CHECK_EQ_I64(test, verdict(&line_opened_entry, &opened, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, verdict(&line_closed_entry, &closed, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, verdict(&line_taken_entry, &taken, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, verdict(&line_refused_entry, &refused, 0), EVCAT_OUT_OF_RANGE);
}

static void t_reserved_bytes_are_zero(ctest_t *test) {
    const line_opened opened = {.connection = 1, .reserved = 1};
    const line_closed closed = {.connection = 1, .reason = 1, .reserved = {0, 0, 1}};
    const line_taken taken = {.number = 1, .connection = 1, .reserved = 1};
    const line_refused refused = {.number = 1, .connection = 1, .reason = 1, .reserved = {0, 0, 1}};
    CHECK_EQ_I64(test, verdict(&line_opened_entry, &opened, 0), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, verdict(&line_closed_entry, &closed, 0), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, verdict(&line_taken_entry, &taken, 0), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, verdict(&line_refused_entry, &refused, 0), EVCAT_NOT_ZERO);
}

CTEST_SUITE("line_payload",
            {"a_text_has_0_to_16384_bytes", t_a_text_has_0_to_16384_bytes},
            {"numbers_begin_at_1_and_places_end_at_4", t_numbers_begin_at_1_and_places_end_at_4},
            {"a_length_that_is_not_the_text_is_refused", t_a_length_that_is_not_the_text_is_refused},
            {"the_small_entries_have_their_ranges", t_the_small_entries_have_their_ranges},
            {"reserved_bytes_are_zero", t_reserved_bytes_are_zero})
