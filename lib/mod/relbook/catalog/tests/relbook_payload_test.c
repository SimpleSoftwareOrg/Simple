#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/relbook/catalog/relbook_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { TEXTS = 3, LARGEST = sizeof(release_ordered) + RELEASE_TEXT_MOST + 1 };

typedef struct edge {
    size_t place;
    size_t width;
    uint64_t low;
    uint64_t high;
} edge;

typedef struct layout {
    const ev_entry *entry;
    uint32_t bytes;
    size_t edge_count;
    edge edges[9];
} layout;

static _Alignas(8) unsigned char payload[LARGEST];

static const layout layouts[] = {
    {&release_ordered_entry, 192, 7,
     {{138, 1, 1, 2}, {139, 1, 1, 3}, {140, 4, 1, UINT32_MAX}, {180, 1, 0, 3}, {181, 1, 0, 0}, {182, 2, 0, 0}, {184, 8, 0, 0}}},
    {&release_person_found_entry, 24, 2, {{16, 4, 1, UINT32_MAX}, {20, 4, 0, 0}}},
    {&release_copy_ready_entry, 24, 2, {{16, 4, 1, UINT32_MAX}, {20, 4, 0, 0}}},
    {&release_moved_entry, 32, 9,
     {{8, 4, 0, 10000}, {16, 2, 1, 16}, {18, 1, 1, 6}, {19, 1, 1, 2}, {20, 1, 0, 3}, {21, 1, 0, 0}, {22, 2, 0, 0}, {24, 4, 1, UINT32_MAX},
      {28, 4, 0, 0}}},
    {&release_yes_wanted_entry, 32, 8,
     {{8, 2, 1, 16}, {10, 1, 0, 3}, {11, 1, 0, 6}, {12, 1, 0, 6}, {13, 1, 0, 0}, {14, 2, 0, 0}, {16, 4, 1, UINT32_MAX}, {24, 8, 0, 0}}},
    {&release_agreed_entry, 40, 5, {{20, 2, 1, 16}, {22, 1, 1, 3}, {23, 1, 0, 0}, {24, 4, 1, UINT32_MAX}, {32, 8, 0, 0}}},
    {&release_stop_asked_entry, 32, 6, {{20, 1, 1, 2}, {21, 1, 1, 2}, {22, 1, 0, 3}, {23, 1, 0, 0}, {24, 4, 1, UINT32_MAX}, {28, 4, 0, 0}}},
    {&release_differed_entry, 48, 3, {{34, 2, 0, 0}, {40, 4, 1, UINT32_MAX}, {44, 4, 0, 0}}},
    {&release_stopped_entry, 56, 6, {{42, 1, 1, 8}, {43, 1, 0, 6}, {44, 2, 0, 0}, {46, 2, 0, 0}, {48, 4, 1, UINT32_MAX}, {52, 4, 0, 0}}},
    {&release_ended_entry, 48, 5, {{36, 1, 1, 8}, {38, 1, 0, 2}, {39, 1, 0, 0}, {40, 4, 1, UINT32_MAX}, {44, 4, 0, 0}}},
    {&release_frozen_entry, 16, 4, {{4, 1, 0, 1}, {5, 1, 1, 3}, {6, 2, 0, 0}, {12, 4, 0, 0}}},
    {&release_figures_wanted_entry, 32, 5, {{12, 2, 0, 16}, {14, 1, 0, 1}, {15, 1, 0, 1}, {16, 4, 1, UINT32_MAX}, {24, 8, 0, 0}}},
    {&release_figures_entry, 128, 8,
     {{48, 2, 0, 16}, {50, 1, 0, 1}, {51, 1, 0, 3}, {52, 1, 0, 1}, {53, 1, 0, 0}, {54, 2, 0, 0}, {112, 4, 1, UINT32_MAX}, {120, 8, 0, 0}}},
    {&release_found_live_entry, 120, 4, {{0, 4, 1, UINT32_MAX}, {6, 1, 1, 4}, {7, 1, 0, 0}, {112, 8, 0, 0}}},
};

static bool valid(const ev_entry *entry, uint32_t length) {
    return evcat_layout(entry, payload, length) == EVCAT_VALID && evcat_values(entry, payload, length) == EVCAT_VALID;
}

static uint32_t put_least(const layout *row) {
    static const uint16_t name_bytes = 1;
    bool found = row->entry == &release_found_live_entry;
    memset(payload, 0, sizeof payload);
    for (size_t index = 0; index < row->edge_count; index++) {
        memcpy(payload + row->edges[index].place, &row->edges[index].low, row->edges[index].width);
    }
    if (row->entry != &release_ordered_entry && !found) return row->bytes;
    memcpy(payload + (found ? offsetof(release_found_live, name_bytes) : offsetof(release_ordered, name_bytes)), &name_bytes, sizeof name_bytes);
    payload[row->bytes] = 'x';
    return row->bytes + 1u;
}

static bool holds(const layout *row, uint32_t length, const edge *place, uint64_t value) {
    uint64_t kept = 0;
    bool result;
    memcpy(&kept, payload + place->place, place->width);
    memcpy(payload + place->place, &value, place->width);
    result = valid(row->entry, length);
    memcpy(payload + place->place, &kept, place->width);
    return result;
}

static void check_edges(ctest_t *test, const layout *row, uint32_t length) {
    for (size_t index = 0; index < row->edge_count; index++) {
        const edge *place = &row->edges[index];
        CHECK(test, holds(row, length, place, place->low));
        CHECK(test, holds(row, length, place, place->high));
        CHECK(test, !holds(row, length, place, place->high + 1u));
        CHECK(test, place->low == 0u || !holds(row, length, place, place->low - 1u));
    }
}

static void t_every_event_has_its_size_and_its_ranges(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof layouts / sizeof layouts[0], release_library.entry_count);
    for (size_t index = 0; index < sizeof layouts / sizeof layouts[0]; index++) {
        const layout *row = &layouts[index];
        uint32_t length = put_least(row);
        CHECK(test, release_library.entries[index] == row->entry);
        CHECK(test, row->entry->border == EV_EXTERNAL);
        CHECK_EQ_U64(test, row->entry->fixed_bytes, row->bytes);
        CHECK(test, valid(row->entry, length));
        CHECK(test, !valid(row->entry, length - 1u));
        CHECK(test, !valid(row->entry, length + 1u));
        check_edges(test, row, length);
    }
}

static uint32_t put_order(const uint16_t lengths[TEXTS]) {
    uint32_t length = put_least(&layouts[0]) - 1u;
    memcpy(payload + offsetof(release_ordered, name_bytes), lengths, TEXTS * sizeof lengths[0]);
    for (size_t index = 0; index < TEXTS; index++) length += lengths[index];
    memset(payload + sizeof(release_ordered), 'x', length - sizeof(release_ordered));
    return length;
}

static void t_an_order_holds_three_texts_of_twelve_kib_together(ctest_t *test) {
    CHECK(test, valid(&release_ordered_entry, put_order((uint16_t[]){47, 4049, 8192})));
    CHECK(test, valid(&release_ordered_entry, put_order((uint16_t[]){47, 4096, 8145})));
    CHECK(test, !valid(&release_ordered_entry, put_order((uint16_t[]){47, 4050, 8192})));
    CHECK(test, !valid(&release_ordered_entry, put_order((uint16_t[]){48, 10, 10})));
    CHECK(test, !valid(&release_ordered_entry, put_order((uint16_t[]){0, 10, 10})));
    CHECK(test, !valid(&release_ordered_entry, put_order((uint16_t[]){1, 4097, 10})));
    CHECK(test, !valid(&release_ordered_entry, put_order((uint16_t[]){1, 10, 8193})));
}

static bool holds_a_name_of(uint16_t bytes) {
    uint32_t length = put_least(&layouts[sizeof layouts / sizeof layouts[0] - 1u]) - 1u;
    memcpy(payload + offsetof(release_found_live, name_bytes), &bytes, sizeof bytes);
    memset(payload + length, 'x', bytes);
    return valid(&release_found_live_entry, length + bytes);
}

static void t_what_is_found_live_has_a_name_of_47_bytes_at_most(ctest_t *test) {
    CHECK(test, holds_a_name_of(1));
    CHECK(test, holds_a_name_of(RELEASE_NAME_MOST));
    CHECK(test, !holds_a_name_of(RELEASE_NAME_MOST + 1));
    CHECK(test, !holds_a_name_of(0));
}

static void t_the_new_fields_stand_at_their_places(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(release_ordered, project), 140);
    CHECK_EQ_U64(test, offsetof(release_ordered, commit), 144);
    CHECK_EQ_U64(test, offsetof(release_ordered, approved_by), 176);
    CHECK_EQ_U64(test, offsetof(release_ordered, approval_what), 180);
    CHECK_EQ_U64(test, offsetof(release_frozen, project), 8);
    CHECK_EQ_U64(test, offsetof(release_found_live, name_bytes), 4);
    CHECK_EQ_U64(test, offsetof(release_found_live, journal_line), 8);
    CHECK_EQ_U64(test, offsetof(release_found_live, digest), 16);
    CHECK_EQ_U64(test, offsetof(release_found_live, before), 48);
    CHECK_EQ_U64(test, offsetof(release_found_live, commit), 80);
    CHECK_EQ_U64(test, RELEASE_AS_WHOLE, 3);
    CHECK_EQ_U64(test, RELEASE_PRESS, 3);
    CHECK_EQ_U64(test, RELEASE_WAY_NOT_SERVED, 10);
    CHECK_EQ_U64(test, RELEASE_YES_OF_NO_KIND, 11);
    CHECK_EQ_U64(test, RELEASE_NUMBER_JUMPS, 12);
    CHECK_EQ_U64(test, RELEASE_PROJECTS_FULL, 13);
    CHECK_EQ_U64(test, RELEASE_BELOW_WAS_STOPPED, 14);
    CHECK_EQ_U64(test, RELEASE_NO_SUCH_VERSION, 15);
    CHECK_EQ_U64(test, RELEASE_WITHOUT_PERSON, 16);
    CHECK_EQ_U64(test, RELEASE_WAS_LIVE, 17);
    CHECK_EQ_U64(test, RELEASE_KNOWN, 7);
    CHECK_EQ_U64(test, RELEASE_BASE_CHANGED, 6);
    CHECK_EQ_U64(test, RELEASE_FOUND_FROM_RELEASE, 1);
    CHECK_EQ_U64(test, RELEASE_FOUND_GONE_BACK, 2);
    CHECK_EQ_U64(test, RELEASE_FOUND_BY_HAND, 3);
}

static void t_the_field_names_stand_at_their_places(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(release_ordered, piece), 16);
    CHECK_EQ_U64(test, offsetof(release_ordered, new_digest), 64);
    CHECK_EQ_U64(test, offsetof(release_ordered, mark), 96);
    CHECK_EQ_U64(test, offsetof(release_ordered, person), 128);
    CHECK_EQ_U64(test, offsetof(release_ordered, declaration_bytes), 136);
    CHECK_EQ_U64(test, offsetof(release_agreed, number), 8);
    CHECK_EQ_U64(test, offsetof(release_agreed, person), 16);
    CHECK_EQ_U64(test, offsetof(release_ended, compared), 8);
    CHECK_EQ_U64(test, offsetof(release_ended, wrong), 24);
    CHECK_EQ_U64(test, offsetof(release_ended, reason), 37);
    CHECK_EQ_U64(test, offsetof(release_stopped, wrong_given), 32);
    CHECK_EQ_U64(test, offsetof(release_stopped, kind), 40);
    CHECK_EQ_U64(test, offsetof(release_figures, figure), 56);
    CHECK_EQ_U64(test, offsetof(release_figures, before_cases), 88);
    CHECK_EQ_U64(test, offsetof(release_figures, needed), 108);
}

CTEST_SUITE("relbook_payload", {"every_event_has_its_size_and_its_ranges", t_every_event_has_its_size_and_its_ranges},
            {"an_order_holds_three_texts_of_twelve_kib_together", t_an_order_holds_three_texts_of_twelve_kib_together},
            {"what_is_found_live_has_a_name_of_47_bytes_at_most", t_what_is_found_live_has_a_name_of_47_bytes_at_most},
            {"the_new_fields_stand_at_their_places", t_the_new_fields_stand_at_their_places},
            {"the_field_names_stand_at_their_places", t_the_field_names_stand_at_their_places})
