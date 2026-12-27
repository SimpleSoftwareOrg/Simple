#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/project/catalog/project_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { LARGEST = PROJECT_SET_BYTES + PROJECT_TAIL_MOST };

typedef struct edge_case {
    size_t place;
    size_t width;
    uint64_t low;
    uint64_t high;
} edge_case;

static _Alignas(8) unsigned char payload[LARGEST];

static const edge_case set_edges[] = {
    {offsetof(project_set, project), 4, 1, UINT32_MAX},
    {offsetof(project_set, version), 4, 1, UINT32_MAX},
    {offsetof(project_set, state), 1, PROJECT_OPEN, PROJECT_CLOSED},
    {offsetof(project_set, starts), 1, PROJECT_STARTS_NOBODY, PROJECT_STARTS_ITEMS},
    {offsetof(project_set, release), 1, PROJECT_RELEASE_NONE, PROJECT_RELEASE_FACTORY},
    {offsetof(project_set, forge), 1, PROJECT_FORGE_GITHUB, PROJECT_FORGE_GITHUB},
    {offsetof(project_set, digest_form), 2, 1, UINT16_MAX},
};
static const edge_case held_edges[] = {
    {offsetof(project_held, project), 4, 1, UINT32_MAX},
    {offsetof(project_held, act), 1, PROJECT_HOLDS, PROJECT_LIFTS},
    {offsetof(project_held, holder), 1, PROJECT_BY_PERSON, PROJECT_BY_LIMIT},
    {offsetof(project_held, runs), 1, PROJECT_RUNS_NOT_SAID, PROJECT_RUNS_STOP},
    {offsetof(project_held, writer), 1, PROJECT_WRITER_NOT_SAID, PROJECT_WRITER_PROGRAM},
};
static const size_t set_spares[] = {offsetof(project_set, spare_long), offsetof(project_set, spare_number)};
static const size_t held_spares[] = {offsetof(project_held, spare_long), offsetof(project_held, spare_number),
                                     offsetof(project_held, spare_code),
                                     offsetof(project_held, spare_count)};

static uint32_t put_set(uint16_t name, uint16_t repository, uint16_t branch, uint16_t label) {
    project_set event = {.question = UINT64_MAX, .project = 1, .version = 1, .set_by = UINT32_MAX, .name_bytes = name,
                         .repository_bytes = repository, .branch_bytes = branch, .label_bytes = label, .digest_form = PROJECT_DIGEST_FORM,
                         .state = PROJECT_OPEN, .starts = PROJECT_STARTS_SCRIPT, .release = PROJECT_RELEASE_CLUB,
                         .forge = PROJECT_FORGE_GITHUB};
    uint32_t tail = (uint32_t)name + repository + branch + label;
    memset(payload, 'x', sizeof payload);
    memcpy(payload, &event, sizeof event);
    return PROJECT_SET_BYTES + tail;
}

static uint32_t put_held(uint16_t note) {
    project_held event = {.question = UINT64_MAX, .reference = UINT64_MAX, .project = 1, .person = UINT32_MAX,
                          .note_bytes = note, .act = PROJECT_HOLDS, .holder = PROJECT_BY_LOOP};
    memset(payload, 'x', sizeof payload);
    memcpy(payload, &event, sizeof event);
    return PROJECT_HELD_BYTES + (uint32_t)note;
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
    bool widest = edge->width == 4 && edge->high == UINT32_MAX;
    CHECK(test, holds(entry, length, edge, edge->low) && holds(entry, length, edge, edge->high));
    CHECK(test, widest || !holds(entry, length, edge, edge->high + 1));
    CHECK(test, edge->low == 0 || !holds(entry, length, edge, edge->low - 1));
}

static void expect_zero(ctest_t *test, const ev_entry *entry, uint32_t length, size_t place) {
    payload[place] = 1;
    CHECK(test, evcat_layout(entry, payload, length) == EVCAT_VALID && !valid(entry, length));
    payload[place] = 0;
}

static void t_set_holds_four_texts_up_to_their_limits(ctest_t *test) {
    static const uint16_t good[][4] = {{1, 3, 1, 1}, {48, 140, 100, 48}};
    static const uint16_t bad[][4] = {{0, 3, 1, 1}, {49, 3, 1, 1}, {1, 2, 1, 1}, {1, 141, 1, 1},
                                      {1, 3, 0, 1}, {1, 3, 101, 1}, {1, 3, 1, 0}, {1, 3, 1, 49}};
    const ev_entry *entry = &project_set_entry;
    for (size_t index = 0; index < sizeof good / sizeof good[0]; index++) {
        uint32_t length = put_set(good[index][0], good[index][1], good[index][2], good[index][3]);
        CHECK(test, valid(entry, length));
        CHECK(test, !valid(entry, length + 1u) && !valid(entry, length - 1u));
    }
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, !valid(entry, put_set(bad[index][0], bad[index][1], bad[index][2], bad[index][3])));
    }
}

static void t_set_keeps_its_ranges_and_its_spare_fields(ctest_t *test) {
    const size_t edges = sizeof set_edges / sizeof set_edges[0];
    const size_t spares = sizeof set_spares / sizeof set_spares[0];
    uint32_t length = put_set(1, 3, 1, 1);
    uint16_t more = 1;
    for (size_t index = 0; index < edges; index++) expect_edge(test, &project_set_entry, length, &set_edges[index]);
    for (size_t index = 0; index < spares; index++) expect_zero(test, &project_set_entry, length, set_spares[index]);
    memcpy(payload + offsetof(project_set, spare_text_bytes), &more, sizeof more);
    CHECK(test, evcat_layout(&project_set_entry, payload, length + 1u) == EVCAT_VALID && !valid(&project_set_entry, length + 1u));
}

static void t_held_keeps_its_note_its_ranges_and_its_spare_fields(ctest_t *test) {
    const size_t edges = sizeof held_edges / sizeof held_edges[0];
    const size_t spares = sizeof held_spares / sizeof held_spares[0];
    const ev_entry *entry = &project_held_entry;
    uint32_t length;
    CHECK(test, valid(entry, put_held(PROJECT_NOTE_MOST)) && !valid(entry, put_held(PROJECT_NOTE_MOST + 1)));
    length = put_held(0);
    CHECK(test, valid(entry, length) && !valid(entry, length + 1u) && !valid(entry, length - 1u));
    for (size_t index = 0; index < edges; index++) expect_edge(test, entry, length, &held_edges[index]);
    for (size_t index = 0; index < spares; index++) expect_zero(test, entry, length, held_spares[index]);
}

CTEST_SUITE("project_payload",
            {"set_holds_four_texts_up_to_their_limits", t_set_holds_four_texts_up_to_their_limits},
            {"set_keeps_its_ranges_and_its_spare_fields", t_set_keeps_its_ranges_and_its_spare_fields},
            {"held_keeps_its_note_its_ranges_and_its_spare_fields",
             t_held_keeps_its_note_its_ranges_and_its_spare_fields})
