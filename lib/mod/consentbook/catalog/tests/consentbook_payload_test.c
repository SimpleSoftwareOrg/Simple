#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/consentbook/catalog/consentbook_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { LARGEST_BYTES = 80, ANSWER_EDGES = 6, REFUSED_EDGES = 5, SWITCHED_EDGES = 5, FORGOTTEN_EDGES = 4 };

typedef struct edge_case {
    size_t place;
    size_t width;
    uint64_t low;
    uint64_t high;
} edge_case;

static _Alignas(8) unsigned char payload[LARGEST_BYTES + 8];

static const edge_case wanted_edges[ANSWER_EDGES] = {
    {offsetof(consentbook_wanted, person_class), 1, 1, 2}, {offsetof(consentbook_wanted, sorts), 1, 1, 3},
    {offsetof(consentbook_wanted, answer), 1, 1, 2},       {offsetof(consentbook_wanted, spare_byte), 1, 0, 0},
    {offsetof(consentbook_wanted, spare_code), 2, 0, 0},   {offsetof(consentbook_wanted, spare_number), 4, 0, 0},
};
static const edge_case answered_edges[ANSWER_EDGES] = {
    {offsetof(consentbook_answered, person_class), 1, 1, 2}, {offsetof(consentbook_answered, sorts), 1, 1, 3},
    {offsetof(consentbook_answered, answer), 1, 1, 2},       {offsetof(consentbook_answered, spare_byte), 1, 0, 0},
    {offsetof(consentbook_answered, spare_code), 2, 0, 0},   {offsetof(consentbook_answered, spare_number), 4, 0, 0},
};
static const edge_case refused_edges[REFUSED_EDGES] = {
    {offsetof(consentbook_refused, why), 1, 1, 4},          {offsetof(consentbook_refused, spare_byte), 1, 0, 0},
    {offsetof(consentbook_refused, spare_code), 2, 0, 0},   {offsetof(consentbook_refused, spare_number), 4, 0, 0},
    {offsetof(consentbook_refused, spare_whole), 8, 0, 0},
};
static const edge_case switched_edges[SWITCHED_EDGES] = {
    {offsetof(consentbook_switched, checked_day), 4, 0, 2932896}, {offsetof(consentbook_switched, person_class), 1, 1, 2},
    {offsetof(consentbook_switched, word), 1, 0, 2},              {offsetof(consentbook_switched, spare_code), 2, 0, 0},
    {offsetof(consentbook_switched, spare_whole), 8, 0, 0},
};

static const edge_case forgotten_edges[FORGOTTEN_EDGES] = {
    {offsetof(consentbook_forgotten, person_class), 1, 1, 2}, {offsetof(consentbook_forgotten, spare_byte), 1, 0, 0},
    {offsetof(consentbook_forgotten, spare_code), 2, 0, 0},   {offsetof(consentbook_forgotten, spare_whole), 8, 0, 0},
};

static bool valid(const ev_entry *entry, uint32_t length) {
    return evcat_layout(entry, payload, length) == EVCAT_VALID && evcat_values(entry, payload, length) == EVCAT_VALID;
}

static bool holds(const ev_entry *entry, const edge_case *edge, uint64_t value) {
    unsigned char kept[sizeof value];
    bool result;
    memcpy(kept, payload + edge->place, edge->width);
    memcpy(payload + edge->place, &value, edge->width);
    result = valid(entry, entry->fixed_bytes);
    memcpy(payload + edge->place, kept, edge->width);
    return result;
}

static void expect_edges(ctest_t *test, const ev_entry *entry, const edge_case *edges, uint32_t count) {
    CHECK_EQ_U64(test, entry->tail_max_bytes, 0);
    CHECK(test, valid(entry, entry->fixed_bytes));
    CHECK(test, !valid(entry, entry->fixed_bytes - 1) && !valid(entry, entry->fixed_bytes + 1));
    for (uint32_t index = 0; index < count; index++) {
        const edge_case *edge = &edges[index];
        CHECK(test, holds(entry, edge, edge->low) && holds(entry, edge, edge->high));
        CHECK(test, !holds(entry, edge, edge->high + 1));
        CHECK(test, edge->low == 0 || !holds(entry, edge, edge->low - 1));
    }
}

static void t_wanted_is_48_bytes_and_may_name_nobody(ctest_t *test) {
    const edge_case person = {offsetof(consentbook_wanted, person), 4, 0, UINT32_MAX};
    consentbook_wanted event = {.person = 7, .person_class = 1, .sorts = 1, .answer = 1, .language = {'b', 'g'}};
    memset(event.text, UINT8_MAX, sizeof event.text);
    memcpy(payload, &event, sizeof event);
    CHECK_EQ_U64(test, consentbook_wanted_entry.fixed_bytes, 48);
    expect_edges(test, &consentbook_wanted_entry, wanted_edges, ANSWER_EDGES);
    CHECK(test, holds(&consentbook_wanted_entry, &person, 0) && holds(&consentbook_wanted_entry, &person, UINT32_MAX));
}

static void t_answered_is_48_bytes_and_names_somebody(ctest_t *test) {
    const edge_case person = {offsetof(consentbook_answered, person), 4, 1, UINT32_MAX};
    consentbook_answered event = {.person = 7, .person_class = 1, .sorts = 1, .answer = 1, .language = {'b', 'g'}};
    memset(event.text, UINT8_MAX, sizeof event.text);
    memcpy(payload, &event, sizeof event);
    CHECK_EQ_U64(test, consentbook_answered_entry.fixed_bytes, 48);
    expect_edges(test, &consentbook_answered_entry, answered_edges, ANSWER_EDGES);
    CHECK(test, holds(&consentbook_answered_entry, &person, 1) && holds(&consentbook_answered_entry, &person, UINT32_MAX));
    CHECK(test, !holds(&consentbook_answered_entry, &person, 0));
}

static void t_refused_is_16_bytes_and_says_why(ctest_t *test) {
    const consentbook_refused event = {.why = 1};
    memcpy(payload, &event, sizeof event);
    CHECK_EQ_U64(test, consentbook_refused_entry.fixed_bytes, 16);
    expect_edges(test, &consentbook_refused_entry, refused_edges, REFUSED_EDGES);
}

static void t_switched_is_80_bytes_with_day_reference_and_text(ctest_t *test) {
    consentbook_switched event = {.person_class = 1};
    memset(event.reference, UINT8_MAX, sizeof event.reference);
    memset(event.text, UINT8_MAX, sizeof event.text);
    memcpy(payload, &event, sizeof event);
    CHECK_EQ_U64(test, consentbook_switched_entry.fixed_bytes, 80);
    expect_edges(test, &consentbook_switched_entry, switched_edges, SWITCHED_EDGES);
}

static void t_forgotten_is_16_bytes_and_names_somebody(ctest_t *test) {
    const edge_case person = {offsetof(consentbook_forgotten, person), 4, 1, UINT32_MAX};
    const consentbook_forgotten event = {.person = 7, .person_class = 1};
    memcpy(payload, &event, sizeof event);
    CHECK_EQ_U64(test, consentbook_forgotten_entry.fixed_bytes, 16);
    expect_edges(test, &consentbook_forgotten_entry, forgotten_edges, FORGOTTEN_EDGES);
    CHECK(test, holds(&consentbook_forgotten_entry, &person, 1) && holds(&consentbook_forgotten_entry, &person, UINT32_MAX));
    CHECK(test, !holds(&consentbook_forgotten_entry, &person, 0));
}

CTEST_SUITE("consentbook_payload",
            {"wanted_is_48_bytes_and_may_name_nobody", t_wanted_is_48_bytes_and_may_name_nobody},
            {"answered_is_48_bytes_and_names_somebody", t_answered_is_48_bytes_and_names_somebody},
            {"refused_is_16_bytes_and_says_why", t_refused_is_16_bytes_and_says_why},
            {"switched_is_80_bytes_with_day_reference_and_text", t_switched_is_80_bytes_with_day_reference_and_text},
            {"forgotten_is_16_bytes_and_names_somebody", t_forgotten_is_16_bytes_and_names_somebody})
