#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/advicebook/catalog/advicebook_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { NAMES = 2 * ADVICEBOOK_NAME_MOST, FIGURES_AT = offsetof(advicebook_made, figures) };

typedef struct edge_case {
    size_t place;
    size_t width;
    uint64_t low;
    uint64_t high;
} edge_case;

static _Alignas(8) unsigned char payload[ADVICEBOOK_MADE_BYTES + ADVICEBOOK_TEXT_MOST + 8];

static const edge_case figure_edges[] = {
    {offsetof(advicebook_figures, most_people_on_one_day), 4, 0, 65536},
    {offsetof(advicebook_figures, first_day), 4, 0, 2932896},
    {offsetof(advicebook_figures, last_day), 4, 0, 2932896},
    {offsetof(advicebook_figures, kind), 1, 1, 5},
    {offsetof(advicebook_figures, uses_known), 1, 1, 2},
    {offsetof(advicebook_figures, people_known), 1, 1, 3},
    {offsetof(advicebook_figures, spare_byte), 1, 0, 0},
    {offsetof(advicebook_figures, spare_number), 4, 0, 0},
    {offsetof(advicebook_figures, spare_whole), 8, 0, 0},
};
static const edge_case answered_edges[] = {
    {offsetof(advicebook_answered, number), 8, 1, INT64_MAX},
    {offsetof(advicebook_answered, answer), 1, 1, 3},
};
static const edge_case gone_edges[] = {
    {offsetof(advicebook_gone, number), 8, 1, INT64_MAX},
    {offsetof(advicebook_gone, why), 1, 1, 2},
};

static bool valid(const ev_entry *entry, uint32_t length) {
    return evcat_layout(entry, payload, length) == EVCAT_VALID && evcat_values(entry, payload, length) == EVCAT_VALID;
}

static advicebook_figures filled = {
    .opens = UINT32_MAX, .sessions = UINT32_MAX, .uses = UINT32_MAX, .days_used = UINT16_MAX, .kind = 1, .uses_known = 1,
    .people_known = 1, .project = UINT32_MAX, .version = UINT32_MAX, .cases = UINT32_MAX, .cases_of = UINT32_MAX};

static uint32_t put_figures(size_t place, uint16_t screen_bytes, uint16_t element_bytes, uint16_t sentence_bytes) {
    uint32_t bytes = (uint32_t)screen_bytes + element_bytes + sentence_bytes;
    filled.screen_bytes = screen_bytes;
    filled.element_bytes = element_bytes;
    filled.sentence_bytes = sentence_bytes;
    memset(payload + place, 'x', sizeof payload - place);
    memcpy(payload + place, &filled, sizeof filled);
    return (uint32_t)(place + sizeof filled) + bytes;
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

static void expect_spare(ctest_t *test, const ev_entry *entry, uint32_t length, size_t first) {
    CHECK(test, valid(entry, length));
    for (size_t place = first; place < entry->fixed_bytes; place++) {
        payload[place] = 1;
        CHECK(test, evcat_layout(entry, payload, length) == EVCAT_VALID && !valid(entry, length));
        payload[place] = 0;
    }
}

static void expect_texts(ctest_t *test, const ev_entry *entry, size_t place) {
    CHECK(test, valid(entry, put_figures(place, 64, 64, ADVICEBOOK_TEXT_MOST - NAMES)));
    CHECK(test, !valid(entry, put_figures(place, 64, 64, ADVICEBOOK_TEXT_MOST - NAMES + 1)));
    CHECK(test, !valid(entry, put_figures(place, 65, 1, 1)));
    CHECK(test, !valid(entry, put_figures(place, 1, 65, 1)));
    CHECK(test, !valid(entry, put_figures(place, 0, 1, 1)));
    CHECK(test, !valid(entry, put_figures(place, 1, 1, 0)));
    CHECK(test, valid(entry, put_figures(place, 1, 0, 1)));
}

static void expect_figures(ctest_t *test, const ev_entry *entry, size_t place) {
    const edge_case project = {place + offsetof(advicebook_figures, project), 4, 1, UINT32_MAX};
    uint32_t length = put_figures(place, 1, 0, 1);
    CHECK(test, valid(entry, length));
    CHECK(test, !valid(entry, length - 1) && !valid(entry, length + 1));
    for (size_t index = 0; index < sizeof figure_edges / sizeof figure_edges[0]; index++) {
        edge_case edge = figure_edges[index];
        edge.place += place;
        expect_edge(test, entry, length, &edge);
    }
    CHECK(test, holds(entry, length, &project, 1) && holds(entry, length, &project, UINT32_MAX));
    CHECK(test, !holds(entry, length, &project, 0));
}

static void t_found_is_64_bytes_and_at_most_512_of_words(ctest_t *test) {
    CHECK_EQ_U64(test, advicebook_found_entry.fixed_bytes, 64);
    CHECK_EQ_U64(test, advicebook_found_entry.tail_max_bytes, 512);
    expect_texts(test, &advicebook_found_entry, 0);
    expect_figures(test, &advicebook_found_entry, 0);
}

static void t_made_is_80_bytes_and_at_most_512_of_words(ctest_t *test) {
    const uint64_t names[] = {1, UINT64_MAX};
    const edge_case number = {0, 8, 1, INT64_MAX};
    memcpy(payload, names, sizeof names);
    CHECK_EQ_U64(test, advicebook_made_entry.fixed_bytes, 80);
    CHECK_EQ_U64(test, advicebook_made_entry.tail_max_bytes, 512);
    expect_texts(test, &advicebook_made_entry, FIGURES_AT);
    expect_figures(test, &advicebook_made_entry, FIGURES_AT);
    expect_edge(test, &advicebook_made_entry, put_figures(FIGURES_AT, 1, 0, 1), &number);
}

static void t_answered_is_32_bytes_with_a_person(ctest_t *test) {
    const advicebook_answered event = {.number = 1, .person = UINT32_MAX, .answer = 1};
    const edge_case person = {offsetof(advicebook_answered, person), 4, 1, UINT32_MAX};
    memcpy(payload, &event, sizeof event);
    CHECK_EQ_U64(test, advicebook_answered_entry.fixed_bytes, 32);
    CHECK_EQ_U64(test, advicebook_answered_entry.tail_max_bytes, 0);
    expect_spare(test, &advicebook_answered_entry, sizeof event, offsetof(advicebook_answered, spare_byte));
    for (size_t index = 0; index < 2; index++) expect_edge(test, &advicebook_answered_entry, sizeof event, &answered_edges[index]);
    CHECK(test, holds(&advicebook_answered_entry, sizeof event, &person, 1));
    CHECK(test, !holds(&advicebook_answered_entry, sizeof event, &person, 0));
}

static void t_gone_is_32_bytes_and_says_why(ctest_t *test) {
    const advicebook_gone event = {.number = 1, .why = 1};
    memcpy(payload, &event, sizeof event);
    CHECK_EQ_U64(test, advicebook_gone_entry.fixed_bytes, 32);
    CHECK_EQ_U64(test, advicebook_gone_entry.tail_max_bytes, 0);
    expect_spare(test, &advicebook_gone_entry, sizeof event, offsetof(advicebook_gone, spare_byte));
    for (size_t index = 0; index < 2; index++) expect_edge(test, &advicebook_gone_entry, sizeof event, &gone_edges[index]);
}

CTEST_SUITE("advicebook_payload",
            {"found_is_64_bytes_and_at_most_512_of_words", t_found_is_64_bytes_and_at_most_512_of_words},
            {"made_is_80_bytes_and_at_most_512_of_words", t_made_is_80_bytes_and_at_most_512_of_words},
            {"answered_is_32_bytes_with_a_person", t_answered_is_32_bytes_with_a_person},
            {"gone_is_32_bytes_and_says_why", t_gone_is_32_bytes_and_says_why})
