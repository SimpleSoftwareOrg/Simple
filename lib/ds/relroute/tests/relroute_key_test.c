#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/relroute/relroute.h"

enum { ORDER = 7, REFUND = 8, SILENT = 9, LENGTH = 24, FIELDS = RELROUTE_PROPERTIES + 1, WRONG = 9, FILL = 0xA5 };

static const unsigned char g_bytes[LENGTH] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x88, 0x3A, 0x03, 0xFF, 0x00,
                                              0x10, 0x20, 0x30, 0x90, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0xC8};

static const relroute_row g_rows[] = {
    {ORDER, {0, 8}, {{8, 2}, {10, 1}, {12, 4}, {15, 8}}},
    {REFUND, {13, 2}, {{0, 0}, {23, 1}, {0, 0}, {0, 0}}},
    {REFUND, {0, 1}, {{0, 1}, {0, 1}, {0, 1}, {0, 1}}},
};

static const relroute_table g_table = {g_rows, sizeof g_rows / sizeof g_rows[0]};

static relroute_known filled(void) {
    relroute_known known;
    memset(&known, FILL, sizeof known);
    return known;
}

static bool nothing_known(const relroute_known *known) {
    bool nothing = known->customer == 0;
    for (uint32_t index = 0; index < RELROUTE_PROPERTIES; index++) nothing = nothing && known->properties[index] == 0;
    return nothing;
}

static relroute_row row_with(uint32_t place, relroute_field field) {
    relroute_row row = {.kind = ORDER, .customer = {0, 1}};
    if (place == 0) {
        row.customer = field;
    } else {
        row.properties[place - 1] = field;
    }
    return row;
}

static relroute_reading reading_of(ctest_t *test, const relroute_row *row, uint32_t length) {
    relroute_table table = {row, 1};
    relroute_event event = {g_bytes, length, ORDER};
    relroute_known known = filled();
    relroute_reading reading = relroute_key(&table, &event, &known);
    CHECK(test, (reading == RELROUTE_READ) == !nothing_known(&known));
    return reading;
}

static void t_customer_and_properties_are_read_from_their_places(ctest_t *test) {
    relroute_event event = {g_bytes, LENGTH, ORDER};
    relroute_known known = filled();
    CHECK(test, relroute_key(&g_table, &event, &known) == RELROUTE_READ);
    CHECK_EQ_U64(test, known.customer, 0x8807060504030201u);
    CHECK_EQ_U64(test, known.properties[0], 826);
    CHECK_EQ_U64(test, known.properties[1], 255);
    CHECK_EQ_U64(test, known.properties[2], 0x90302010u);
    CHECK_EQ_U64(test, known.properties[3], 0x1716151413121190u);
}

static void t_the_first_row_of_the_kind_counts(ctest_t *test) {
    relroute_event event = {g_bytes, LENGTH, REFUND};
    relroute_known known = filled();
    CHECK(test, relroute_key(&g_table, &event, &known) == RELROUTE_READ);
    CHECK_EQ_U64(test, known.customer, 0x3020);
    CHECK_EQ_U64(test, known.properties[0], 0);
    CHECK_EQ_U64(test, known.properties[1], 200);
    CHECK_EQ_U64(test, known.properties[2], 0);
    CHECK_EQ_U64(test, known.properties[3], 0);
}

static void t_a_row_outside_the_event_is_refused(ctest_t *test) {
    for (uint32_t place = 0; place < FIELDS; place++) {
        for (uint16_t width = 1; width <= 8; width = (uint16_t)(width * 2u)) {
            relroute_row last = row_with(place, (relroute_field){(uint16_t)(LENGTH - width), width});
            relroute_row over = row_with(place, (relroute_field){(uint16_t)(LENGTH - width + 1u), width});
            relroute_row far_off = row_with(place, (relroute_field){UINT16_MAX, width});
            CHECK(test, reading_of(test, &last, LENGTH) == RELROUTE_READ);
            CHECK(test, reading_of(test, &last, LENGTH - 1) == RELROUTE_REFUSED);
            CHECK(test, reading_of(test, &last, 0) == RELROUTE_REFUSED);
            CHECK(test, reading_of(test, &over, LENGTH) == RELROUTE_REFUSED);
            CHECK(test, reading_of(test, &far_off, LENGTH) == RELROUTE_REFUSED);
        }
    }
}

static void t_a_width_that_no_number_has_is_refused(ctest_t *test) {
    static const uint16_t wrong[WRONG] = {3, 5, 6, 7, 9, 12, 16, 32768, UINT16_MAX};
    static const unsigned char zeros[UINT16_MAX] = {0};
    for (uint32_t place = 0; place < FIELDS; place++) {
        for (uint32_t index = 0; index < WRONG; index++) {
            relroute_row row = row_with(place, (relroute_field){0, wrong[index]});
            relroute_table table = {&row, 1};
            relroute_event event = {zeros, sizeof zeros, ORDER};
            relroute_known known = filled();
            CHECK(test, relroute_key(&table, &event, &known) == RELROUTE_REFUSED);
            CHECK(test, nothing_known(&known));
        }
    }
}

static void t_a_field_of_width_0_is_not_there(ctest_t *test) {
    relroute_row row = row_with(1, (relroute_field){UINT16_MAX, 0});
    relroute_row empty = {.kind = ORDER};
    relroute_table table = {&empty, 1};
    relroute_event event = {NULL, 0, ORDER};
    relroute_known known = filled();
    CHECK(test, reading_of(test, &row, 1) == RELROUTE_READ);
    CHECK(test, relroute_key(&table, &event, &known) == RELROUTE_READ);
    CHECK(test, nothing_known(&known));
}

static void t_a_kind_without_a_row_is_named_and_gets_the_old_version(ctest_t *test) {
    relroute_share share = {.always = 1, .parts = RELROUTE_WHOLE};
    relroute_table none = {NULL, 0};
    relroute_event event = {g_bytes, LENGTH, SILENT};
    relroute_known known = filled();
    CHECK(test, relroute_key(&g_table, &event, &known) == RELROUTE_NO_ROW);
    CHECK(test, nothing_known(&known));
    CHECK(test, relroute_version_of(&share, &known) == RELROUTE_OLD);
    CHECK(test, relroute_key(&none, &event, &known) == RELROUTE_NO_ROW);
}

CTEST_SUITE("relroute_key",
            {"customer_and_properties_are_read_from_their_places", t_customer_and_properties_are_read_from_their_places},
            {"the_first_row_of_the_kind_counts", t_the_first_row_of_the_kind_counts},
            {"a_row_outside_the_event_is_refused", t_a_row_outside_the_event_is_refused},
            {"a_width_that_no_number_has_is_refused", t_a_width_that_no_number_has_is_refused},
            {"a_field_of_width_0_is_not_there", t_a_field_of_width_0_is_not_there},
            {"a_kind_without_a_row_is_named_and_gets_the_old_version", t_a_kind_without_a_row_is_named_and_gets_the_old_version})
