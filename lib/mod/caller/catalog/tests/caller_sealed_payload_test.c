#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { ROOM = 1024, START = 2, DIGEST_FILL = 0x5A };

typedef struct range_case {
    const ev_entry *entry;
    uint32_t place;
    uint32_t width;
    uint64_t lowest;
    uint64_t highest;
} range_case;

static const range_case ranges[] = {
    {&caller_ask_sealed_entry, 0, 8, (uint64_t)UINT32_MAX + 1, INT64_MAX},
    {&caller_ask_sealed_entry, 8, 1, 0, UINT8_MAX},
    {&caller_ask_sealed_entry, 39, 1, 0, UINT8_MAX},
    {&caller_ask_sealed_entry, 40, 4, 0, UINT32_MAX},
    {&caller_ask_sealed_entry, 44, 2, 1, UINT16_MAX},
    {&caller_ask_sealed_entry, 50, 1, 0, UINT8_MAX},
    {&caller_ask_sealed_entry, 51, 1, 3, 3},
    {&caller_ask_sealed_entry, 52, 1, 1, 4},
    {&caller_ask_sealed_entry, 53, 1, 0, 0},
    {&caller_ask_sealed_entry, 54, 2, 0, 0},
    {&caller_known_sealed_entry, 0, 8, (uint64_t)UINT32_MAX + 1, INT64_MAX},
    {&caller_known_sealed_entry, 8, 1, 0, UINT8_MAX},
    {&caller_known_sealed_entry, 39, 1, 0, UINT8_MAX},
    {&caller_known_sealed_entry, 40, 4, 1, UINT32_MAX},
    {&caller_known_sealed_entry, 44, 4, 0, UINT32_MAX},
    {&caller_known_sealed_entry, 48, 2, 1, UINT16_MAX},
    {&caller_known_sealed_entry, 54, 1, 0, UINT8_MAX},
    {&caller_known_sealed_entry, 55, 1, 1, 3},
    {&caller_known_sealed_entry, 56, 1, 0, 2},
    {&caller_known_sealed_entry, 57, 1, 0, 0},
    {&caller_known_sealed_entry, 58, 2, 0, 0},
    {&caller_known_sealed_entry, 60, 4, 0, UINT32_MAX},
    {&caller_refused_sealed_entry, 0, 8, (uint64_t)UINT32_MAX + 1, INT64_MAX},
    {&caller_refused_sealed_entry, 8, 1, 0, UINT8_MAX},
    {&caller_refused_sealed_entry, 39, 1, 0, UINT8_MAX},
    {&caller_refused_sealed_entry, 40, 4, 0, UINT32_MAX},
    {&caller_refused_sealed_entry, 44, 2, 1, UINT16_MAX},
    {&caller_refused_sealed_entry, 46, 1, 1, 6},
    {&caller_refused_sealed_entry, 47, 1, 0, 0},
};

static unsigned char payload[ROOM];

static uint32_t put(const void *fixed, uint32_t fixed_bytes, uint16_t address_bytes, uint16_t name_bytes) {
    memset(payload, 'x', sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    return fixed_bytes + address_bytes + name_bytes;
}

static uint32_t put_ask(uint16_t address_bytes, uint16_t name_bytes) {
    caller_ask_sealed ask = {.conn = (uint64_t)START << CALLER_START_PLACE | 1u, .digest_key = 1, .address_bytes = address_bytes,
                             .name_bytes = name_bytes, .key_sort = CALLER_KEY_OF_WAITING, .caller = CALLER_IS_PERSON};
    memset(ask.address_digest, DIGEST_FILL, sizeof ask.address_digest);
    return put(&ask, sizeof ask, address_bytes, name_bytes);
}

static uint32_t put_known(uint16_t address_bytes, uint16_t name_bytes) {
    caller_known_sealed known = {.conn = (uint64_t)START << CALLER_START_PLACE, .person = 4, .digest_key = 1, .address_bytes = address_bytes,
                                 .name_bytes = name_bytes, .key_sort = CALLER_KEY_OF_PERSON};
    memset(known.address_digest, DIGEST_FILL, sizeof known.address_digest);
    return put(&known, sizeof known, address_bytes, name_bytes);
}

static uint32_t put_refused(void) {
    caller_refused_sealed refused = {.conn = (uint64_t)START << CALLER_START_PLACE | 1u, .digest_key = 1, .reason = CALLER_NOT_ADDED};
    memset(refused.address_digest, DIGEST_FILL, sizeof refused.address_digest);
    return put(&refused, sizeof refused, 0, 0);
}

static uint32_t put_least(const ev_entry *entry) {
    if (entry == &caller_ask_sealed_entry) return put_ask(0, 0);
    return entry == &caller_known_sealed_entry ? put_known(0, 0) : put_refused();
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    return layout == EVCAT_VALID ? evcat_values(entry, payload, length) : layout;
}

static evcat_validity with_number(const range_case *range, uint64_t number) {
    uint32_t length = put_least(range->entry);
    memcpy(payload + range->place, &number, range->width);
    return verdict(range->entry, length);
}

static void t_the_smallest_and_the_largest_record_are_good(ctest_t *test) {
    CHECK_EQ_U64(test, put_ask(0, 0), 56);
    CHECK_EQ_I64(test, verdict(&caller_ask_sealed_entry, 56), EVCAT_VALID);
    CHECK_EQ_U64(test, put_ask(294, 168), 518);
    CHECK_EQ_I64(test, verdict(&caller_ask_sealed_entry, 518), EVCAT_VALID);
    CHECK_EQ_U64(test, put_known(0, 0), 64);
    CHECK_EQ_I64(test, verdict(&caller_known_sealed_entry, 64), EVCAT_VALID);
    CHECK_EQ_U64(test, put_known(294, 168), 526);
    CHECK_EQ_I64(test, verdict(&caller_known_sealed_entry, 526), EVCAT_VALID);
    CHECK_EQ_U64(test, put_refused(), 48);
    CHECK_EQ_I64(test, verdict(&caller_refused_sealed_entry, 48), EVCAT_VALID);
}

static void t_one_byte_too_short_or_too_long_is_refused(ctest_t *test) {
    (void)put_ask(0, 0);
    CHECK_EQ_I64(test, verdict(&caller_ask_sealed_entry, 55), EVCAT_SHORT);
    (void)put_ask(294, 168);
    CHECK_EQ_I64(test, verdict(&caller_ask_sealed_entry, 519), EVCAT_LONG);
    (void)put_known(0, 0);
    CHECK_EQ_I64(test, verdict(&caller_known_sealed_entry, 63), EVCAT_SHORT);
    (void)put_known(294, 168);
    CHECK_EQ_I64(test, verdict(&caller_known_sealed_entry, 527), EVCAT_LONG);
    (void)put_refused();
    CHECK_EQ_I64(test, verdict(&caller_refused_sealed_entry, 47), EVCAT_SHORT);
    CHECK_EQ_I64(test, verdict(&caller_refused_sealed_entry, 49), EVCAT_LONG);
}

static void t_a_text_that_does_not_fit_its_lengths_is_refused(ctest_t *test) {
    uint32_t ask = put_ask(52, 40);
    CHECK_EQ_I64(test, verdict(&caller_ask_sealed_entry, ask), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict(&caller_ask_sealed_entry, ask - 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, verdict(&caller_ask_sealed_entry, ask + 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, verdict(&caller_ask_sealed_entry, ask - 40), EVCAT_TAIL_MISMATCH);
    uint32_t known = put_known(0, 40);
    CHECK_EQ_I64(test, verdict(&caller_known_sealed_entry, known), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict(&caller_known_sealed_entry, known - 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, verdict(&caller_known_sealed_entry, known + 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, verdict(&caller_known_sealed_entry, CALLER_KNOWN_SEALED_BYTES), EVCAT_TAIL_MISMATCH);
}

static void t_a_length_above_its_most_is_refused(ctest_t *test) {
    CHECK_EQ_I64(test, verdict(&caller_ask_sealed_entry, put_ask(295, 0)), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, verdict(&caller_ask_sealed_entry, put_ask(0, 169)), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, verdict(&caller_known_sealed_entry, put_known(295, 0)), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, verdict(&caller_known_sealed_entry, put_known(0, 169)), EVCAT_OUT_OF_RANGE);
}

static void t_each_range_holds_at_its_edges(ctest_t *test) {
    for (size_t index = 0; index < sizeof ranges / sizeof ranges[0]; index++) {
        const range_case *range = &ranges[index];
        uint64_t widest = UINT64_MAX >> (64u - 8u * range->width);
        CHECK_EQ_I64(test, with_number(range, range->lowest), EVCAT_VALID);
        CHECK_EQ_I64(test, with_number(range, range->highest), EVCAT_VALID);
        if (range->lowest != 0) {
            CHECK_EQ_I64(test, with_number(range, range->lowest - 1), EVCAT_OUT_OF_RANGE);
            CHECK_EQ_I64(test, with_number(range, 0), EVCAT_OUT_OF_RANGE);
        }
        if (range->highest != widest) {
            CHECK_EQ_I64(test, with_number(range, range->highest + 1), EVCAT_OUT_OF_RANGE);
            CHECK_EQ_I64(test, with_number(range, widest), EVCAT_OUT_OF_RANGE);
        }
    }
}

static void t_a_spare_byte_that_is_not_zero_is_refused(ctest_t *test) {
    static const range_case spares[] = {{&caller_ask_sealed_entry, 53, 3, 0, 0}, {&caller_known_sealed_entry, 57, 3, 0, 0},
                                        {&caller_refused_sealed_entry, 47, 1, 0, 0}};
    for (size_t index = 0; index < sizeof spares / sizeof spares[0]; index++) {
        for (uint32_t offset = 0; offset < spares[index].width; offset++) {
            uint32_t length = put_least(spares[index].entry);
            CHECK_EQ_I64(test, verdict(spares[index].entry, length), EVCAT_VALID);
            payload[spares[index].place + offset] = 1;
            CHECK_EQ_I64(test, verdict(spares[index].entry, length), EVCAT_OUT_OF_RANGE);
        }
    }
}

CTEST_SUITE("caller_sealed_payload",
            {"the_smallest_and_the_largest_record_are_good", t_the_smallest_and_the_largest_record_are_good},
            {"one_byte_too_short_or_too_long_is_refused", t_one_byte_too_short_or_too_long_is_refused},
            {"a_text_that_does_not_fit_its_lengths_is_refused", t_a_text_that_does_not_fit_its_lengths_is_refused},
            {"a_length_above_its_most_is_refused", t_a_length_above_its_most_is_refused},
            {"each_range_holds_at_its_edges", t_each_range_holds_at_its_edges},
            {"a_spare_byte_that_is_not_zero_is_refused", t_a_spare_byte_that_is_not_zero_is_refused})
