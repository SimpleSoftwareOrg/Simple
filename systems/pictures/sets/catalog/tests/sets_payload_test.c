#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/pictures/sets/catalog/sets_catalog.h"

enum { SETS_PAYLOAD_ROOM = 20496 + 321, SETS_EVENT_HEAD = 32, SETS_EVENT_MOST = 65536 };

typedef struct sets_edge {
    size_t offset;
    size_t bytes;
    uint32_t low;
    uint32_t high;
} sets_edge;

static unsigned char payload[SETS_PAYLOAD_ROOM];

static evcat_validity sets_verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    return layout != EVCAT_VALID ? layout : evcat_values(entry, payload, length);
}

static bool sets_holds(const ev_entry *entry, uint32_t length, const sets_edge *edge, uint32_t value) {
    unsigned char kept[sizeof value];
    memcpy(kept, payload + edge->offset, edge->bytes);
    memcpy(payload + edge->offset, &value, edge->bytes);
    bool valid = sets_verdict(entry, length) == EVCAT_VALID;
    memcpy(payload + edge->offset, kept, edge->bytes);
    return valid;
}

static void sets_check_edge(ctest_t *test, const ev_entry *entry, uint32_t length, const sets_edge *edge) {
    CHECK(test, sets_holds(entry, length, edge, edge->low));
    CHECK(test, sets_holds(entry, length, edge, edge->high));
    if (edge->low > 0) CHECK(test, !sets_holds(entry, length, edge, edge->low - 1));
    if (edge->high < UINT32_MAX) CHECK(test, !sets_holds(entry, length, edge, edge->high + 1));
}

static void sets_check_fixed(ctest_t *test, const ev_entry *entry, uint32_t length) {
    CHECK_EQ_I64(test, sets_verdict(entry, length), EVCAT_VALID);
    CHECK(test, sets_verdict(entry, length - 1) != EVCAT_VALID);
    CHECK(test, sets_verdict(entry, length + 1) != EVCAT_VALID);
}

static void sets_place_attached(void) {
    sets_attached attached = {.person = 7, .bytes = 5, .small_bytes = 5, .subject_kind = 1, .size = 3, .source = 1};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &attached, sizeof attached);
}

static void sets_place_ok(uint8_t sets) {
    sets_ok_given given = {.number = 1, .person = 7, .set_count = sets};
    sets_ok_record record = {.subject_kind = 1, .size_count = 2, .sizes = {3, 4}};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &given, sizeof given);
    for (uint32_t index = 0; index < sets; index++) memcpy(payload + 16u + index * 320u, &record, sizeof record);
}

static void sets_place_note(uint16_t bytes) {
    sets_note_set note = {.person = 7, .text_bytes = bytes, .subject_kind = 1};
    memset(payload, 'n', sizeof payload);
    memcpy(payload, &note, sizeof note);
}

static void sets_place_waived(void) {
    sets_size_waived waived = {.person = 7, .subject_kind = 1, .size = 5, .waived = 1};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &waived, sizeof waived);
}

static void t_a_picture_has_exactly_its_length(ctest_t *test) {
    sets_place_attached();
    sets_check_fixed(test, &sets_attached_entry, 128);
    payload[127] = 1;
    CHECK_EQ_I64(test, sets_verdict(&sets_attached_entry, 128), EVCAT_NOT_ZERO);
}

static void t_a_picture_keeps_its_bounds(ctest_t *test) {
    static const sets_edge edges[] = {{112, 4, 0, UINT32_MAX}, {116, 4, 1, 1000000}, {120, 4, 1, 40000},
                                      {124, 1, 1, 3},          {125, 1, 1, 10},      {126, 1, 1, 2}};
    sets_place_attached();
    for (size_t index = 0; index < sizeof edges / sizeof edges[0]; index++) sets_check_edge(test, &sets_attached_entry, 128, &edges[index]);
}

static void t_an_ok_keeps_its_bounds(ctest_t *test) {
    static const sets_edge edges[] = {{0, 4, 1, UINT32_MAX}, {4, 4, 1, UINT32_MAX}};
    sets_place_ok(1);
    sets_check_fixed(test, &sets_ok_given_entry, 336);
    for (size_t index = 0; index < sizeof edges / sizeof edges[0]; index++) sets_check_edge(test, &sets_ok_given_entry, 336, &edges[index]);
    for (uint32_t index = 9; index < 16; index++) {
        sets_place_ok(1);
        payload[index] = 1;
        CHECK_EQ_I64(test, sets_verdict(&sets_ok_given_entry, 336), EVCAT_NOT_ZERO);
    }
}

static void t_a_set_of_an_ok_keeps_its_bounds(ctest_t *test) {
    static const sets_edge edges[] = {{16 + 304, 1, 1, 3}, {16 + 305, 1, 1, 8}, {16 + 306, 1, 0, 10}, {16 + 313, 1, 0, 10},
                                      {336 + 304, 1, 1, 3}, {336 + 313, 1, 0, 10}};
    sets_place_ok(2);
    for (size_t index = 0; index < sizeof edges / sizeof edges[0]; index++) sets_check_edge(test, &sets_ok_given_entry, 656, &edges[index]);
    for (uint32_t index = 314; index < 320; index++) {
        sets_place_ok(2);
        payload[336 + index] = 1;
        CHECK_EQ_I64(test, sets_verdict(&sets_ok_given_entry, 656), EVCAT_NOT_ZERO);
    }
}

static void t_an_ok_holds_1_to_64_sets(ctest_t *test) {
    sets_place_ok(0);
    CHECK(test, sets_verdict(&sets_ok_given_entry, 16) != EVCAT_VALID);
    sets_place_ok(64);
    CHECK_EQ_I64(test, sets_verdict(&sets_ok_given_entry, 20496), EVCAT_VALID);
    CHECK(test, sets_verdict(&sets_ok_given_entry, 20496 - 320) != EVCAT_VALID);
    payload[8] = 65;
    CHECK(test, sets_verdict(&sets_ok_given_entry, 20496 + 320) != EVCAT_VALID);
}

static void t_the_largest_ok_fits_one_event(ctest_t *test) {
    CHECK_EQ_U64(test, evcat_payload_max(&sets_ok_given_entry), 20496);
    CHECK_EQ_U64(test, evcat_payload_max(&sets_ok_given_entry) + SETS_EVENT_HEAD, 20528);
    CHECK_EQ_U64(test, evcat_payload_max(&page_asked_entry) + SETS_EVENT_HEAD, 49463);
    CHECK(test, evcat_payload_max(&page_asked_entry) + SETS_EVENT_HEAD <= SETS_EVENT_MOST);
}

static void t_an_ok_taken_back_names_a_number_and_a_person(ctest_t *test) {
    static const sets_edge edges[] = {{0, 4, 1, UINT32_MAX}, {4, 4, 1, UINT32_MAX}};
    sets_ok_taken_back back = {.number = 1, .person = 7};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &back, sizeof back);
    sets_check_fixed(test, &sets_ok_taken_back_entry, 8);
    for (size_t index = 0; index < sizeof edges / sizeof edges[0]; index++) sets_check_edge(test, &sets_ok_taken_back_entry, 8, &edges[index]);
}

static void t_a_note_keeps_its_bounds(ctest_t *test) {
    static const sets_edge edges[] = {{16, 4, 1, UINT32_MAX}, {22, 1, 1, 3}};
    sets_place_note(5);
    sets_check_fixed(test, &sets_note_set_entry, 29);
    for (size_t index = 0; index < sizeof edges / sizeof edges[0]; index++) sets_check_edge(test, &sets_note_set_entry, 29, &edges[index]);
    payload[23] = 1;
    CHECK_EQ_I64(test, sets_verdict(&sets_note_set_entry, 29), EVCAT_NOT_ZERO);
}

static void t_a_note_is_empty_or_at_most_1120_bytes(ctest_t *test) {
    sets_place_note(0);
    CHECK_EQ_I64(test, sets_verdict(&sets_note_set_entry, 24), EVCAT_VALID);
    sets_place_note(1120);
    CHECK_EQ_I64(test, sets_verdict(&sets_note_set_entry, 1144), EVCAT_VALID);
    sets_place_note(1121);
    CHECK(test, sets_verdict(&sets_note_set_entry, 1145) != EVCAT_VALID);
}

static void t_a_waived_size_keeps_its_bounds(ctest_t *test) {
    static const sets_edge edges[] = {{16, 4, 1, UINT32_MAX}, {20, 1, 1, 3}, {21, 1, 1, 10}, {22, 1, 0, 1}};
    sets_place_waived();
    sets_check_fixed(test, &sets_size_waived_entry, 24);
    for (size_t index = 0; index < sizeof edges / sizeof edges[0]; index++) sets_check_edge(test, &sets_size_waived_entry, 24, &edges[index]);
    payload[23] = 1;
    CHECK_EQ_I64(test, sets_verdict(&sets_size_waived_entry, 24), EVCAT_NOT_ZERO);
}

CTEST_SUITE("sets_payload",
            {"a_picture_has_exactly_its_length", t_a_picture_has_exactly_its_length},
            {"a_picture_keeps_its_bounds", t_a_picture_keeps_its_bounds},
            {"an_ok_keeps_its_bounds", t_an_ok_keeps_its_bounds},
            {"a_set_of_an_ok_keeps_its_bounds", t_a_set_of_an_ok_keeps_its_bounds},
            {"an_ok_holds_1_to_64_sets", t_an_ok_holds_1_to_64_sets},
            {"the_largest_ok_fits_one_event", t_the_largest_ok_fits_one_event},
            {"an_ok_taken_back_names_a_number_and_a_person", t_an_ok_taken_back_names_a_number_and_a_person},
            {"a_note_keeps_its_bounds", t_a_note_keeps_its_bounds},
            {"a_note_is_empty_or_at_most_1120_bytes", t_a_note_is_empty_or_at_most_1120_bytes},
            {"a_waived_size_keeps_its_bounds", t_a_waived_size_keeps_its_bounds})
