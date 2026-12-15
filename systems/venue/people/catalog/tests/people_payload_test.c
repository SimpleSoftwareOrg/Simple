#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/people/catalog/people_catalog.h"

static unsigned char payload[512];

static evcat_validity judge(const ev_entry *entry, const void *fixed, uint32_t fixed_bytes, uint32_t length) {
    evcat_validity layout;
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static evcat_validity judge_added(uint32_t person, uint16_t name, uint16_t email, uint32_t tail) {
    people_added added = {.person = person, .name_bytes = name, .email_bytes = email};
    return judge(&people_added_entry, &added, sizeof added, sizeof added + tail);
}

static evcat_validity judge_named(uint32_t person, uint16_t name) {
    people_named named = {.person = person, .name_bytes = name};
    return judge(&people_named_entry, &named, sizeof named, sizeof named + name);
}

static evcat_validity judge_email_set(uint32_t person, uint16_t email) {
    people_email_set set = {.person = person, .email_bytes = email};
    return judge(&people_email_set_entry, &set, sizeof set, sizeof set + email);
}

static evcat_validity judge_rejected(uint8_t request, uint8_t reason) {
    people_rejected rejected = {.person = 0, .holder = 0, .request = request, .reason = reason};
    return judge(&people_rejected_entry, &rejected, sizeof rejected, sizeof rejected);
}

static evcat_validity judge_seed(uint32_t next, uint8_t done) {
    people_seed_next seed = {.next = next, .done = done};
    return judge(&people_seed_next_entry, &seed, sizeof seed, sizeof seed);
}

static evcat_validity judge_owners(uint8_t count, const uint8_t lengths[4], uint32_t tail) {
    people_owners_seeded seeded = {.count = count, .email_1_bytes = lengths[0], .email_2_bytes = lengths[1],
                                   .email_3_bytes = lengths[2], .email_4_bytes = lengths[3]};
    return judge(&people_owners_seeded_entry, &seeded, sizeof seeded, sizeof seeded + tail);
}

static void t_owners_seeded_count_is_zero_to_four(ctest_t *test) {
    const uint8_t none[4] = {0, 0, 0, 0};
    const uint8_t four[4] = {3, 64, 64, 64};
    CHECK_EQ_I64(test, judge_owners(0, none, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_owners(4, four, 195), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_owners(5, four, 195), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_owners(UINT8_MAX, none, 0), EVCAT_OUT_OF_RANGE);
}

static void t_owners_seeded_lengths_sum_to_the_tail_and_stay_at_sixty_four(ctest_t *test) {
    const uint8_t longest[4] = {64, 64, 64, 64};
    const uint8_t over[4] = {65, 0, 0, 0};
    const uint8_t last_over[4] = {0, 0, 0, 65};
    CHECK_EQ_I64(test, judge_owners(4, longest, 256), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_owners(4, longest, 255), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge_owners(4, longest, 257), EVCAT_LONG);
    CHECK_EQ_I64(test, judge_owners(1, over, 65), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_owners(1, last_over, 65), EVCAT_OUT_OF_RANGE);
}

static void t_owners_seeded_reserved_bytes_must_be_zero(ctest_t *test) {
    people_owners_seeded seeded = {.count = 0};
    seeded.reserved[2] = 1;
    CHECK_EQ_I64(test, judge(&people_owners_seeded_entry, &seeded, sizeof seeded, sizeof seeded), EVCAT_NOT_ZERO);
}

static void t_added_person_and_text_ranges_at_their_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_added(0, 0, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_added(1, 0, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_added(UINT32_MAX, 64, 64, 128), EVCAT_VALID);
    CHECK(test, judge_added(1, 65, 0, 65) != EVCAT_VALID);
    CHECK(test, judge_added(1, 0, 65, 65) != EVCAT_VALID);
    CHECK_EQ_I64(test, judge_added(1, 3, 4, 6), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge_added(1, 3, 4, 8), EVCAT_TAIL_MISMATCH);
}

static void t_named_name_is_one_to_sixty_four_bytes(ctest_t *test) {
    CHECK_EQ_I64(test, judge_named(1, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_named(1, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_named(1, 64), EVCAT_VALID);
    CHECK(test, judge_named(1, 65) != EVCAT_VALID);
    CHECK_EQ_I64(test, judge_named(0, 1), EVCAT_OUT_OF_RANGE);
}

static void t_email_set_email_may_be_empty_up_to_sixty_four(ctest_t *test) {
    CHECK_EQ_I64(test, judge_email_set(1, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_email_set(1, 64), EVCAT_VALID);
    CHECK(test, judge_email_set(1, 65) != EVCAT_VALID);
    CHECK_EQ_I64(test, judge_email_set(0, 0), EVCAT_OUT_OF_RANGE);
}

static void t_rejected_request_and_reason_ranges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_rejected(0, 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_rejected(1, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_rejected(4, 7), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_rejected(3, 8), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_rejected(5, 7), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_rejected(4, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_rejected(4, 9), EVCAT_OUT_OF_RANGE);
}

static void t_rejected_person_and_holder_take_any_value(ctest_t *test) {
    people_rejected rejected = {.person = UINT32_MAX, .holder = UINT32_MAX, .request = 1, .reason = 1};
    CHECK_EQ_I64(test, judge(&people_rejected_entry, &rejected, sizeof rejected, sizeof rejected), EVCAT_VALID);
    rejected.person = 0;
    CHECK_EQ_I64(test, judge(&people_rejected_entry, &rejected, sizeof rejected, sizeof rejected), EVCAT_VALID);
}

static void t_seed_next_position_and_done_ranges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_seed(0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_seed(128, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_seed(129, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_seed(UINT32_MAX, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_seed(0, 2), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_seed(0, UINT8_MAX), EVCAT_OUT_OF_RANGE);
}

static void t_imported_call_takes_any_value(ctest_t *test) {
    people_imported_call call = {.person = UINT32_MAX, .toolset = UINT16_MAX, .tool = UINT16_MAX};
    CHECK_EQ_I64(test, judge(&people_imported_call_entry, &call, sizeof call, sizeof call), EVCAT_VALID);
    memset(&call, 0, sizeof call);
    CHECK_EQ_I64(test, judge(&people_imported_call_entry, &call, sizeof call, sizeof call), EVCAT_VALID);
}

static void t_removed_reserved_bytes_must_be_zero(ctest_t *test) {
    people_removed removed = {.person = 1};
    CHECK_EQ_I64(test, judge(&people_removed_entry, &removed, sizeof removed, sizeof removed), EVCAT_VALID);
    removed.reserved = 1;
    CHECK_EQ_I64(test, judge(&people_removed_entry, &removed, sizeof removed, sizeof removed), EVCAT_NOT_ZERO);
}

static void t_a_short_or_long_fixed_part_is_refused(ctest_t *test) {
    people_removed removed = {.person = 1};
    CHECK_EQ_I64(test, judge(&people_removed_entry, &removed, sizeof removed, sizeof removed - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&people_removed_entry, &removed, sizeof removed, sizeof removed + 1), EVCAT_LONG);
    CHECK_EQ_I64(test, judge(&people_seed_next_entry, &removed, sizeof removed, 0), EVCAT_SHORT);
}

CTEST_SUITE("people_payload",
            {"added_person_and_text_ranges_at_their_edges", t_added_person_and_text_ranges_at_their_edges},
            {"named_name_is_one_to_sixty_four_bytes", t_named_name_is_one_to_sixty_four_bytes},
            {"email_set_email_may_be_empty_up_to_sixty_four", t_email_set_email_may_be_empty_up_to_sixty_four},
            {"rejected_request_and_reason_ranges", t_rejected_request_and_reason_ranges},
            {"rejected_person_and_holder_take_any_value", t_rejected_person_and_holder_take_any_value},
            {"seed_next_position_and_done_ranges", t_seed_next_position_and_done_ranges},
            {"imported_call_takes_any_value", t_imported_call_takes_any_value},
            {"removed_reserved_bytes_must_be_zero", t_removed_reserved_bytes_must_be_zero},
            {"a_short_or_long_fixed_part_is_refused", t_a_short_or_long_fixed_part_is_refused},
            {"owners_seeded_count_is_zero_to_four", t_owners_seeded_count_is_zero_to_four},
            {"owners_seeded_lengths_sum_to_the_tail_and_stay_at_sixty_four",
             t_owners_seeded_lengths_sum_to_the_tail_and_stay_at_sixty_four},
            {"owners_seeded_reserved_bytes_must_be_zero", t_owners_seeded_reserved_bytes_must_be_zero})
