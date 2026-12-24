#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/switches/catalog/switches_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { DECLARED_BYTES = sizeof(switches_declared), LARGEST = DECLARED_BYTES + SWITCHES_MOST * sizeof(switches_row) };

typedef struct edge_case {
    size_t place;
    size_t width;
    uint64_t low;
    uint64_t high;
} edge_case;

static _Alignas(8) unsigned char payload[LARGEST + sizeof(switches_row)];

static const edge_case row_edges[] = {
    {DECLARED_BYTES + offsetof(switches_row, name_bytes), 2, 1, SWITCHES_NAME_MOST},
    {DECLARED_BYTES + offsetof(switches_row, about_bytes), 2, 1, SWITCHES_ABOUT_MOST},
    {DECLARED_BYTES + offsetof(switches_row, starts), 1, SWITCHES_STARTS_OFF, SWITCHES_STARTS_ON},
};
static const edge_case set_edges[] = {
    {offsetof(switches_set, state), 1, SWITCHES_OFF, SWITCHES_ALL},
    {offsetof(switches_set, property), 1, 0, SWITCHES_PROPERTY_LAST},
};

static uint32_t put_declared(uint16_t count) {
    switches_declared event = {.count = count};
    switches_row row = {.name = "tea", .about = "Tea.", .name_bytes = 3, .about_bytes = 4, .starts = SWITCHES_STARTS_OFF};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &event, sizeof event);
    for (size_t index = 0; index < count && index <= SWITCHES_MOST; index++) {
        memcpy(payload + sizeof event + index * sizeof row, &row, sizeof row);
    }
    return (uint32_t)(sizeof event + count * sizeof row);
}

static uint32_t put_set(uint16_t name_bytes) {
    switches_set event = {.question = UINT64_MAX, .customer = UINT64_MAX, .set_by = UINT32_MAX, .value = UINT32_MAX, .after_order = UINT32_MAX,
                          .state = SWITCHES_ALL, .name_bytes = name_bytes};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &event, sizeof event);
    memset(payload + sizeof event, 'x', name_bytes);
    return (uint32_t)sizeof event + name_bytes;
}

static bool valid(const ev_entry *entry, uint32_t length) {
    return evcat_layout(entry, payload, length) == EVCAT_VALID && evcat_values(entry, payload, length) == EVCAT_VALID;
}

static bool holds(const ev_entry *entry, uint32_t length, const edge_case *edge, uint64_t value) {
    unsigned char kept[sizeof value];
    bool result;
    memcpy(kept, payload + edge->place, edge->width);
    memcpy(payload + edge->place, &value, edge->width);
    result = valid(entry, length);
    memcpy(payload + edge->place, kept, edge->width);
    return result;
}

static void expect_edge(ctest_t *test, const ev_entry *entry, uint32_t length, const edge_case *edge) {
    CHECK(test, holds(entry, length, edge, edge->low) && holds(entry, length, edge, edge->high));
    CHECK(test, !holds(entry, length, edge, edge->high + 1));
    CHECK(test, edge->low == 0 || !holds(entry, length, edge, edge->low - 1));
}

static void expect_zero(ctest_t *test, const ev_entry *entry, uint32_t length, size_t place) {
    payload[place] = 1;
    CHECK(test, evcat_layout(entry, payload, length) == EVCAT_VALID && !valid(entry, length));
    payload[place] = 0;
}

static void t_declared_holds_none_to_128_switches(ctest_t *test) {
    uint32_t length;
    CHECK(test, valid(&switches_declared_entry, put_declared(0)));
    CHECK(test, valid(&switches_declared_entry, put_declared(SWITCHES_MOST)));
    CHECK(test, !valid(&switches_declared_entry, put_declared(SWITCHES_MOST + 1)));
    length = put_declared(1);
    CHECK(test, !valid(&switches_declared_entry, length - 1) && !valid(&switches_declared_entry, length + 1));
    for (size_t index = 0; index < 3; index++) expect_edge(test, &switches_declared_entry, length, &row_edges[index]);
    for (size_t spare = 2; spare < DECLARED_BYTES; spare++) expect_zero(test, &switches_declared_entry, length, spare);
    for (size_t spare = 213; spare < 216; spare++) expect_zero(test, &switches_declared_entry, length, DECLARED_BYTES + spare);
}

static void t_set_is_40_bytes_and_the_name(ctest_t *test) {
    uint32_t length = put_set(1);
    CHECK_EQ_U64(test, switches_set_entry.fixed_bytes, 40);
    CHECK(test, valid(&switches_set_entry, length));
    CHECK(test, valid(&switches_set_entry, put_set(SWITCHES_NAME_MOST)));
    CHECK(test, !valid(&switches_set_entry, put_set(0)));
    CHECK(test, !valid(&switches_set_entry, put_set(SWITCHES_NAME_MOST + 1)));
    (void)put_set(1);
    CHECK(test, !valid(&switches_set_entry, length - 1) && !valid(&switches_set_entry, length + 1));
    for (size_t index = 0; index < 2; index++) expect_edge(test, &switches_set_entry, length, &set_edges[index]);
    for (size_t spare = 32; spare < 40; spare++) expect_zero(test, &switches_set_entry, length, spare);
}

CTEST_SUITE("switches_payload",
            {"declared_holds_none_to_128_switches", t_declared_holds_none_to_128_switches},
            {"set_is_40_bytes_and_the_name", t_set_is_40_bytes_and_the_name})
