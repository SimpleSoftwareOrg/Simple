#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/buslink/catalog/buslink_catalog.h"
#include "lib/rt/evcat/evcat.h"

typedef struct field_expect {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
} field_expect;

static _Alignas(8) unsigned char payload[EV_MAX_PAYLOAD_BYTES];

static const field_expect arrived_fields[] = {
    {"list", EV_U32, EV_PLAIN, 0},      {"system", EV_U16, EV_PLAIN, 4},     {"kind", EV_U16, EV_PLAIN, 6},
    {"seq", EV_U64, EV_PLAIN, 8},       {"before", EV_U64, EV_PLAIN, 16},    {"writer", EV_U32, EV_PLAIN, 24},
    {"bytes", EV_U32, EV_TAIL_PART, 28}, {"time_us", EV_I64, EV_PLAIN, 32}, {"cluster", EV_U32, EV_PLAIN, 40},
    {"spare", EV_U32, EV_PLAIN, 44},
};
static const field_expect hole_fields[] = {
    {"list", EV_U32, EV_PLAIN, 0}, {"system", EV_U16, EV_PLAIN, 4},  {"spare", EV_U16, EV_PLAIN, 6},
    {"last", EV_U64, EV_PLAIN, 8}, {"before", EV_U64, EV_PLAIN, 16}, {"seq", EV_U64, EV_PLAIN, 24},
};
static const field_expect refused_fields[] = {
    {"list", EV_U32, EV_PLAIN, 0},    {"system", EV_U16, EV_PLAIN, 4}, {"kind", EV_U16, EV_PLAIN, 6},
    {"seq", EV_U64, EV_PLAIN, 8},     {"writer", EV_U32, EV_PLAIN, 16}, {"bytes", EV_U32, EV_PLAIN, 20},
    {"reason", EV_U8, EV_PLAIN, 24},  {"spare_bytes", EV_U8, EV_PLAIN, 25}, {"spare", EV_U32, EV_PLAIN, 28},
};
static const field_expect peer_fields[] = {
    {"list", EV_U32, EV_PLAIN, 0}, {"state", EV_U8, EV_PLAIN, 4}, {"spare_byte", EV_U8, EV_PLAIN, 5}, {"spare", EV_U16, EV_PLAIN, 6},
    {"since_us", EV_I64, EV_PLAIN, 8},
};

static void check_fields(ctest_t *test, const ev_entry *entry, const field_expect *wanted, size_t count) {
    CHECK_EQ_U64(test, entry->field_count, count);
    CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
    for (size_t index = 0; index < count && index < entry->field_count; index++) {
        CHECK_EQ_STR(test, entry->fields[index].name, wanted[index].name);
        CHECK_EQ_I64(test, entry->fields[index].scalar, wanted[index].scalar);
        CHECK_EQ_I64(test, entry->fields[index].role, wanted[index].role);
        CHECK_EQ_U64(test, entry->fields[index].offset, wanted[index].offset);
    }
}

static void t_the_rows_equal_the_structs(ctest_t *test) {
    check_fields(test, &buslink_arrived_entry, arrived_fields, sizeof arrived_fields / sizeof arrived_fields[0]);
    check_fields(test, &buslink_hole_entry, hole_fields, sizeof hole_fields / sizeof hole_fields[0]);
    check_fields(test, &buslink_refused_entry, refused_fields, sizeof refused_fields / sizeof refused_fields[0]);
    check_fields(test, &buslink_peer_entry, peer_fields, sizeof peer_fields / sizeof peer_fields[0]);
    CHECK_EQ_U64(test, buslink_arrived_entry.fixed_bytes, 48);
    CHECK_EQ_U64(test, buslink_arrived_entry.tail_max_bytes, 65448);
    CHECK_EQ_U64(test, buslink_hole_entry.fixed_bytes, 32);
    CHECK_EQ_U64(test, buslink_refused_entry.fixed_bytes, 32);
    CHECK_EQ_U64(test, buslink_peer_entry.fixed_bytes, 16);
    CHECK_EQ_I64(test, buslink_refused_entry.use, EV_CONSUMED);
}

static bool good(const ev_entry *entry, uint32_t bytes) {
    return evcat_layout(entry, payload, bytes) == EVCAT_VALID && evcat_values(entry, payload, bytes) == EVCAT_VALID;
}

static void check_spares(ctest_t *test, const ev_entry *entry, uint32_t from, uint32_t until) {
    for (uint32_t position = from; position < until; position++) {
        payload[position] = 1;
        CHECK_EQ_I64(test, evcat_layout(entry, payload, entry->fixed_bytes), EVCAT_VALID);
        CHECK_EQ_I64(test, evcat_values(entry, payload, entry->fixed_bytes), EVCAT_OUT_OF_RANGE);
        payload[position] = 0;
    }
    CHECK(test, good(entry, entry->fixed_bytes));
    CHECK_EQ_I64(test, evcat_layout(entry, payload, entry->fixed_bytes - 1), EVCAT_SHORT);
}

static void t_a_set_spare_byte_and_a_wrong_length_are_refused(ctest_t *test) {
    memset(payload, 0, sizeof payload);
    check_spares(test, &buslink_arrived_entry, 44, 48);
    check_spares(test, &buslink_hole_entry, 6, 8);
    payload[24] = BUSLINK_REFUSED_NO_ROW;
    check_spares(test, &buslink_refused_entry, 25, 32);
    payload[24] = 0;
    payload[4] = BUSLINK_PEER_REACHABLE;
    check_spares(test, &buslink_peer_entry, 5, 8);
    CHECK_EQ_I64(test, evcat_layout(&buslink_hole_entry, payload, BUSLINK_HOLE_BYTES + 1), EVCAT_LONG);
    CHECK_EQ_I64(test, evcat_layout(&buslink_refused_entry, payload, BUSLINK_REFUSED_BYTES + 1), EVCAT_LONG);
    CHECK_EQ_I64(test, evcat_layout(&buslink_peer_entry, payload, BUSLINK_PEER_BYTES + 1), EVCAT_LONG);
}

static void t_any_number_of_a_cluster_is_good(ctest_t *test) {
    memset(payload, 0, sizeof payload);
    CHECK(test, good(&buslink_arrived_entry, BUSLINK_ARRIVED_BYTES));
    payload[40] = 1;
    CHECK(test, good(&buslink_arrived_entry, BUSLINK_ARRIVED_BYTES));
    memset(payload + 40, UINT8_MAX, sizeof(uint32_t));
    CHECK(test, good(&buslink_arrived_entry, BUSLINK_ARRIVED_BYTES));
}

static void t_the_tail_is_as_long_as_bytes_says(ctest_t *test) {
    buslink_arrived arrived = {.bytes = BUSLINK_EVENT_MOST};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &arrived, sizeof arrived);
    CHECK(test, good(&buslink_arrived_entry, BUSLINK_ARRIVED_BYTES + BUSLINK_EVENT_MOST));
    CHECK_EQ_I64(test, evcat_layout(&buslink_arrived_entry, payload, BUSLINK_ARRIVED_BYTES + BUSLINK_EVENT_MOST + 1), EVCAT_LONG);
    CHECK_EQ_I64(test, evcat_layout(&buslink_arrived_entry, payload, BUSLINK_ARRIVED_BYTES + BUSLINK_EVENT_MOST - 1), EVCAT_TAIL_MISMATCH);
    arrived.bytes = 7;
    memcpy(payload, &arrived, sizeof arrived);
    CHECK(test, good(&buslink_arrived_entry, BUSLINK_ARRIVED_BYTES + 7));
    CHECK_EQ_I64(test, evcat_layout(&buslink_arrived_entry, payload, BUSLINK_ARRIVED_BYTES + 8), EVCAT_TAIL_MISMATCH);
}

static void t_a_code_is_never_0_and_may_grow(ctest_t *test) {
    memset(payload, 0, sizeof payload);
    CHECK_EQ_I64(test, evcat_values(&buslink_refused_entry, payload, BUSLINK_REFUSED_BYTES), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, evcat_values(&buslink_peer_entry, payload, BUSLINK_PEER_BYTES), EVCAT_OUT_OF_RANGE);
    payload[24] = UINT8_MAX;
    CHECK(test, good(&buslink_refused_entry, BUSLINK_REFUSED_BYTES));
    payload[24] = 0;
    payload[4] = UINT8_MAX;
    CHECK(test, good(&buslink_peer_entry, BUSLINK_PEER_BYTES));
}

CTEST_SUITE("buslink_payload",
            {"the_rows_equal_the_structs", t_the_rows_equal_the_structs},
            {"a_set_spare_byte_and_a_wrong_length_are_refused", t_a_set_spare_byte_and_a_wrong_length_are_refused},
            {"any_number_of_a_cluster_is_good", t_any_number_of_a_cluster_is_good},
            {"the_tail_is_as_long_as_bytes_says", t_the_tail_is_as_long_as_bytes_says},
            {"a_code_is_never_0_and_may_grow", t_a_code_is_never_0_and_may_grow})
