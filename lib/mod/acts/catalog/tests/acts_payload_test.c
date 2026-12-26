#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/acts/catalog/acts_catalog.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { LARGEST = 2240 };

typedef struct good_case {
    const ev_entry *entry;
    const void *fixed;
    uint32_t fixed_bytes;
    uint32_t tail_bytes;
} good_case;

typedef struct bad_case {
    const ev_entry *entry;
    size_t place;
    size_t width;
    uint64_t value;
} bad_case;

typedef struct spare_case {
    const ev_entry *entry;
    size_t first;
    size_t count;
} spare_case;

static unsigned char payload[LARGEST + 1];

static const acts_asked least_asked = {.until_us = 1, .kind = 1, .text_bytes = 1, .asker_class = 1, .asking_part = 1};
static const acts_agreed least_agreed = {.act = 1, .person = 1, .key = 1, .random_bytes = 32, .asking_part = 1,
    .device_bytes = 37, .client_bytes = 1, .signature_bytes = 8};
static const acts_ended least_ended = {.act = 1, .how = 1, .asking_part = 1};

static const acts_accepted least_accepted = {.until_us = 1, .act = 1, .person = 1, .kind = 1, .asker_class = 1, .asking_part = 1,
    .agreed = 1, .key = 1};
static const acts_not_counted least_not_counted = {.act = 1, .person = 1, .why = 1, .asking_part = 1};

static const acts_asked most_asked = {.until_us = INT64_MAX, .reference = UINT64_MAX, .asker = UINT32_MAX,
    .whose = UINT32_MAX, .kind = 12, .text_bytes = 2048, .scope_bytes = 128, .asker_class = 3, .asking_part = 5};
static const acts_agreed most_agreed = {.act = INT64_MAX, .reference = UINT64_MAX, .person = UINT32_MAX, .key = UINT32_MAX,
    .random_bytes = 32, .asking_part = 5, .device_bytes = 256, .client_bytes = 1024, .signature_bytes = 72};
static const acts_ended most_ended = {.act = INT64_MAX, .reference = UINT64_MAX, .by_person = UINT32_MAX, .how = 5,
    .asking_part = 5};

static const acts_accepted most_accepted = {.until_us = INT64_MAX, .act = INT64_MAX, .reference = UINT64_MAX,
    .asker = UINT32_MAX, .whose = UINT32_MAX, .person = UINT32_MAX, .kind = 12, .asker_class = 3, .asking_part = 5,
    .agreed = INT64_MAX, .key = UINT32_MAX};
static const acts_not_counted most_not_counted = {.act = INT64_MAX, .reference = UINT64_MAX, .person = UINT32_MAX, .why = 6,
    .asking_part = 5};

static const good_case good_cases[] = {
    {&acts_asked_entry, &least_asked, 64, 1},
    {&acts_asked_entry, &most_asked, 64, 2176},
    {&acts_agreed_entry, &least_agreed, 32, 78},
    {&acts_agreed_entry, &most_agreed, 32, 1384},
    {&acts_ended_entry, &least_ended, 24, 0},
    {&acts_ended_entry, &most_ended, 24, 0},
    {&acts_accepted_entry, &least_accepted, 88, 0},
    {&acts_accepted_entry, &most_accepted, 88, 0},
    {&acts_not_counted_entry, &least_not_counted, 32, 0},
    {&acts_not_counted_entry, &most_not_counted, 32, 0},
};

static const bad_case bad_cases[] = {
    {&acts_asked_entry, offsetof(acts_asked, until_us), 8, 0},
    {&acts_asked_entry, offsetof(acts_asked, kind), 2, 0},
    {&acts_asked_entry, offsetof(acts_asked, kind), 2, 13},
    {&acts_asked_entry, offsetof(acts_asked, text_bytes), 2, 0},
    {&acts_asked_entry, offsetof(acts_asked, text_bytes), 2, 2049},
    {&acts_asked_entry, offsetof(acts_asked, scope_bytes), 2, 129},
    {&acts_asked_entry, offsetof(acts_asked, asker_class), 1, 0},
    {&acts_asked_entry, offsetof(acts_asked, asker_class), 1, 4},
    {&acts_asked_entry, offsetof(acts_asked, asking_part), 1, 0},
    {&acts_asked_entry, offsetof(acts_asked, asking_part), 1, 6},
    {&acts_agreed_entry, offsetof(acts_agreed, act), 8, 0},
    {&acts_agreed_entry, offsetof(acts_agreed, act), 8, (uint64_t)INT64_MAX + 1u},
    {&acts_agreed_entry, offsetof(acts_agreed, person), 4, 0},
    {&acts_agreed_entry, offsetof(acts_agreed, key), 4, 0},
    {&acts_agreed_entry, offsetof(acts_agreed, random_bytes), 1, 31},
    {&acts_agreed_entry, offsetof(acts_agreed, random_bytes), 1, 33},
    {&acts_agreed_entry, offsetof(acts_agreed, asking_part), 1, 0},
    {&acts_agreed_entry, offsetof(acts_agreed, asking_part), 1, 6},
    {&acts_agreed_entry, offsetof(acts_agreed, device_bytes), 2, 36},
    {&acts_agreed_entry, offsetof(acts_agreed, device_bytes), 2, 257},
    {&acts_agreed_entry, offsetof(acts_agreed, client_bytes), 2, 0},
    {&acts_agreed_entry, offsetof(acts_agreed, client_bytes), 2, 1025},
    {&acts_agreed_entry, offsetof(acts_agreed, signature_bytes), 2, 7},
    {&acts_agreed_entry, offsetof(acts_agreed, signature_bytes), 2, 73},
    {&acts_ended_entry, offsetof(acts_ended, act), 8, 0},
    {&acts_ended_entry, offsetof(acts_ended, act), 8, (uint64_t)INT64_MAX + 1u},
    {&acts_ended_entry, offsetof(acts_ended, how), 1, 0},
    {&acts_ended_entry, offsetof(acts_ended, how), 1, 6},
    {&acts_ended_entry, offsetof(acts_ended, asking_part), 1, 0},
    {&acts_ended_entry, offsetof(acts_ended, asking_part), 1, 6},
    {&acts_accepted_entry, offsetof(acts_accepted, until_us), 8, 0},
    {&acts_accepted_entry, offsetof(acts_accepted, act), 8, 0},
    {&acts_accepted_entry, offsetof(acts_accepted, act), 8, (uint64_t)INT64_MAX + 1u},
    {&acts_accepted_entry, offsetof(acts_accepted, person), 4, 0},
    {&acts_accepted_entry, offsetof(acts_accepted, kind), 2, 0},
    {&acts_accepted_entry, offsetof(acts_accepted, kind), 2, 13},
    {&acts_accepted_entry, offsetof(acts_accepted, asker_class), 1, 0},
    {&acts_accepted_entry, offsetof(acts_accepted, asker_class), 1, 4},
    {&acts_accepted_entry, offsetof(acts_accepted, asking_part), 1, 0},
    {&acts_accepted_entry, offsetof(acts_accepted, asking_part), 1, 6},
    {&acts_accepted_entry, offsetof(acts_accepted, agreed), 8, 0},
    {&acts_accepted_entry, offsetof(acts_accepted, agreed), 8, (uint64_t)INT64_MAX + 1u},
    {&acts_accepted_entry, offsetof(acts_accepted, key), 4, 0},
    {&acts_accepted_entry, offsetof(acts_accepted, spare_code), 4, 1},
    {&acts_not_counted_entry, offsetof(acts_not_counted, act), 8, 0},
    {&acts_not_counted_entry, offsetof(acts_not_counted, act), 8, (uint64_t)INT64_MAX + 1u},
    {&acts_not_counted_entry, offsetof(acts_not_counted, person), 4, 0},
    {&acts_not_counted_entry, offsetof(acts_not_counted, why), 1, 0},
    {&acts_not_counted_entry, offsetof(acts_not_counted, why), 1, 7},
    {&acts_not_counted_entry, offsetof(acts_not_counted, asking_part), 1, 0},
    {&acts_not_counted_entry, offsetof(acts_not_counted, asking_part), 1, 6},
    {&acts_not_counted_entry, offsetof(acts_not_counted, spare_code), 2, 1},
    {&acts_not_counted_entry, offsetof(acts_not_counted, spare_number), 8, 1},
};

static const spare_case spare_cases[] = {
    {&acts_ended_entry, 22, 2},
};

static uint32_t put(const good_case *good) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, good->fixed, good->fixed_bytes);
    memset(payload + good->fixed_bytes, 'x', good->tail_bytes);
    return good->fixed_bytes + good->tail_bytes;
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static void expect_only_its_length(ctest_t *test, const good_case *good) {
    uint32_t length = put(good);
    CHECK_EQ_U64(test, good->entry->fixed_bytes, good->fixed_bytes);
    CHECK_EQ_I64(test, verdict(good->entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(good->entry, payload, good->fixed_bytes - 1), EVCAT_SHORT);
    CHECK(test, evcat_layout(good->entry, payload, length - 1) != EVCAT_VALID);
    CHECK(test, evcat_layout(good->entry, payload, length + 1) != EVCAT_VALID);
}

static size_t expect_spare_is_zero(ctest_t *test, const good_case *good) {
    uint32_t length = put(good);
    size_t seen = 0;
    for (size_t index = 0; index < sizeof spare_cases / sizeof spare_cases[0]; index++) {
        const spare_case *spare = &spare_cases[index];
        for (size_t byte = spare->first; spare->entry == good->entry && byte < spare->first + spare->count; byte++) {
            payload[byte] = 1;
            CHECK_EQ_I64(test, evcat_layout(good->entry, payload, length), EVCAT_NOT_ZERO);
            payload[byte] = 0;
            seen++;
        }
    }
    return seen;
}

static size_t expect_numbers_are_known(ctest_t *test, const good_case *good) {
    size_t seen = 0;
    for (size_t index = 0; index < sizeof bad_cases / sizeof bad_cases[0]; index++) {
        const bad_case *bad = &bad_cases[index];
        if (bad->entry != good->entry) continue;
        uint32_t length = put(good);
        memcpy(payload + bad->place, &bad->value, bad->width);
        CHECK_EQ_I64(test, evcat_values(good->entry, payload, length), EVCAT_OUT_OF_RANGE);
        seen++;
    }
    return seen;
}

static void expect_event(ctest_t *test, const ev_entry *entry, size_t spare_bytes, size_t numbers) {
    size_t seen = 0;
    for (size_t index = 0; index < sizeof good_cases / sizeof good_cases[0]; index++) {
        const good_case *good = &good_cases[index];
        if (good->entry != entry) continue;
        expect_only_its_length(test, good);
        CHECK_EQ_U64(test, expect_spare_is_zero(test, good), spare_bytes);
        CHECK_EQ_U64(test, expect_numbers_are_known(test, good), numbers);
        seen++;
    }
    CHECK_EQ_U64(test, seen, 2);
}

static void t_asked_refuses_wrong_lengths_and_numbers(ctest_t *test) {
    expect_event(test, &acts_asked_entry, 0, 10);
}

static void t_agreed_refuses_wrong_lengths_and_numbers(ctest_t *test) {
    expect_event(test, &acts_agreed_entry, 0, 14);
}

static void t_ended_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &acts_ended_entry, 2, 6);
}

static void t_accepted_refuses_wrong_lengths_and_numbers(ctest_t *test) {
    expect_event(test, &acts_accepted_entry, 0, 14);
}

static void t_not_counted_refuses_wrong_lengths_and_numbers(ctest_t *test) {
    expect_event(test, &acts_not_counted_entry, 0, 9);
}

static uint32_t put_proof(acts_agreed agreed) {
    uint32_t tail = (uint32_t)agreed.random_bytes + agreed.device_bytes + agreed.client_bytes + agreed.signature_bytes;
    const good_case proof = {&acts_agreed_entry, &agreed, 32, tail};
    return put(&proof);
}

static void t_an_agreed_act_without_a_whole_proof_is_refused(ctest_t *test) {
    const acts_agreed whole = {.act = 7, .reference = 5, .person = 1, .key = 1, .random_bytes = 32, .asking_part = 1,
                               .device_bytes = 37, .client_bytes = 90, .signature_bytes = 70};
    acts_agreed part = whole;
    CHECK_EQ_I64(test, verdict(&acts_agreed_entry, put_proof(whole)), EVCAT_VALID);
    part.random_bytes = 31;
    CHECK_EQ_I64(test, verdict(&acts_agreed_entry, put_proof(part)), EVCAT_OUT_OF_RANGE);
    part = whole;
    part.device_bytes = 36;
    CHECK_EQ_I64(test, verdict(&acts_agreed_entry, put_proof(part)), EVCAT_OUT_OF_RANGE);
    part = whole;
    part.client_bytes = 0;
    CHECK_EQ_I64(test, verdict(&acts_agreed_entry, put_proof(part)), EVCAT_OUT_OF_RANGE);
    part = whole;
    part.signature_bytes = 0;
    CHECK_EQ_I64(test, verdict(&acts_agreed_entry, put_proof(part)), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, verdict(&acts_agreed_entry, put_proof(whole) - 1), EVCAT_TAIL_MISMATCH);
}

static void t_an_answer_names_the_question_it_belongs_to(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(acts_asked, reference), 40);
    CHECK_EQ_U64(test, offsetof(acts_asked, asking_part), 63);
    CHECK_EQ_U64(test, offsetof(acts_agreed, reference), 8);
    CHECK_EQ_U64(test, offsetof(acts_agreed, asking_part), 25);
    CHECK_EQ_U64(test, offsetof(acts_ended, reference), 8);
    CHECK_EQ_U64(test, offsetof(acts_ended, asking_part), 21);
    acts_agreed agreed = {.act = 7, .reference = UINT64_MAX, .person = 1, .key = 1, .random_bytes = 32, .asking_part = 5,
                          .device_bytes = 37, .client_bytes = 90, .signature_bytes = 70};
    CHECK_EQ_I64(test, verdict(&acts_agreed_entry, put_proof(agreed)), EVCAT_VALID);
    agreed.asking_part = 0;
    CHECK_EQ_I64(test, verdict(&acts_agreed_entry, put_proof(agreed)), EVCAT_OUT_OF_RANGE);
    acts_ended ended = {.act = 7, .reference = UINT64_MAX, .how = 4, .asking_part = 5};
    const good_case answer = {&acts_ended_entry, &ended, 24, 0};
    CHECK_EQ_I64(test, verdict(&acts_ended_entry, put(&answer)), EVCAT_VALID);
    ended.asking_part = 0;
    CHECK_EQ_I64(test, verdict(&acts_ended_entry, put(&answer)), EVCAT_OUT_OF_RANGE);
}

static void t_a_yes_is_consumed_and_not_only_recorded(ctest_t *test) {
    CHECK_EQ_I64(test, acts_agreed_entry.use, EV_CONSUMED);
}

static void t_the_reference_into_a_team_is_person_then_project(ctest_t *test) {
    const people_team_joined joined = {.act = 7, .person = 0x01020304u, .project = 0x0A0B0C0Du};
    acts_asked asked = {.kind = ACTS_INTO_TEAM};
    memcpy(&asked.reference, (const unsigned char *)&joined + 8, sizeof asked.reference);
    CHECK_EQ_U64(test, asked.reference, 0x0A0B0C0D01020304u);
    CHECK_EQ_U64(test, asked.reference, (uint64_t)joined.person | (uint64_t)joined.project << 32);
}

static void t_the_largest_events_stay_below_the_event_limit(ctest_t *test) {
    CHECK_EQ_U64(test, evcat_payload_max(&acts_asked_entry), 64 + 2048 + 128);
    CHECK_EQ_U64(test, evcat_payload_max(&acts_agreed_entry), 32 + 32 + 256 + 1024 + 72);
    CHECK(test, evcat_payload_max(&acts_asked_entry) < EV_MAX_PAYLOAD_BYTES);
    CHECK(test, evcat_payload_max(&acts_agreed_entry) < EV_MAX_PAYLOAD_BYTES);
}

static void t_the_numbers_of_the_old_kinds_are_the_same(ctest_t *test) {
    CHECK_EQ_U64(test, ACTS_NEW_VERSION, 1);
    CHECK_EQ_U64(test, ACTS_KEY, 2);
    CHECK_EQ_U64(test, ACTS_MACHINE_IN, 3);
    CHECK_EQ_U64(test, ACTS_MACHINE_OUT, 4);
    CHECK_EQ_U64(test, ACTS_NEW_OWNER, 5);
    CHECK_EQ_U64(test, ACTS_NEW_PASSKEY, 6);
    CHECK_EQ_U64(test, ACTS_DELETE, 7);
    CHECK_EQ_U64(test, ACTS_STANDING_YES, 8);
    CHECK_EQ_U64(test, ACTS_MONEY_LIMIT, 9);
    CHECK_EQ_U64(test, ACTS_PAPER_OPENER, 10);
    CHECK_EQ_U64(test, ACTS_INTO_TEAM, 11);
}

static evcat_validity verdict_of_asked(uint16_t kind) {
    acts_asked asked = least_asked;
    const good_case question = {&acts_asked_entry, &asked, 64, 1};
    asked.kind = kind;
    return verdict(&acts_asked_entry, put(&question));
}

static evcat_validity verdict_of_accepted(uint16_t kind) {
    acts_accepted accepted = least_accepted;
    const good_case answer = {&acts_accepted_entry, &accepted, 88, 0};
    accepted.kind = kind;
    return verdict(&acts_accepted_entry, put(&answer));
}

static void t_twelve_kinds_pass_in_both_entries_and_no_more(ctest_t *test) {
    CHECK_EQ_U64(test, ACTS_FAULT_WITHOUT_GUARD, 12);
    for (uint16_t kind = 0; kind <= 14; kind++) {
        evcat_validity wanted = kind >= 1 && kind <= 12 ? EVCAT_VALID : EVCAT_OUT_OF_RANGE;
        CHECK_EQ_I64(test, verdict_of_asked(kind), wanted);
        CHECK_EQ_I64(test, verdict_of_accepted(kind), wanted);
    }
}

static void t_codes_keep_their_numbers(ctest_t *test) {
    CHECK_EQ_U64(test, ACTS_PART_QUESTIONS, 1);
    CHECK_EQ_U64(test, ACTS_PART_MONEY, 2);
    CHECK_EQ_U64(test, ACTS_PART_KEYS, 3);
    CHECK_EQ_U64(test, ACTS_PART_PEOPLE, 4);
    CHECK_EQ_U64(test, ACTS_PART_APPLICATION, 5);
    CHECK_EQ_U64(test, ACTS_ASKER_PERSON, 1);
    CHECK_EQ_U64(test, ACTS_ASKER_AGENT, 2);
    CHECK_EQ_U64(test, ACTS_ASKER_MACHINE, 3);
    CHECK_EQ_U64(test, ACTS_REFUSED, 1);
    CHECK_EQ_U64(test, ACTS_LATE, 2);
    CHECK_EQ_U64(test, ACTS_WITHDRAWN, 3);
    CHECK_EQ_U64(test, ACTS_DONE, 4);
    CHECK_EQ_U64(test, ACTS_FAILED, 5);
    CHECK_EQ_U64(test, ACTS_WHY_NO_RIGHT, 1);
    CHECK_EQ_U64(test, ACTS_WHY_OVER, 2);
    CHECK_EQ_U64(test, ACTS_WHY_AGREED_ALREADY, 3);
    CHECK_EQ_U64(test, ACTS_WHY_NO_SUCH_ACT, 4);
    CHECK_EQ_U64(test, ACTS_WHY_OTHER_QUESTION, 5);
    CHECK_EQ_U64(test, ACTS_WHY_NO_TIME, 6);
}

CTEST_SUITE("acts_payload",
            {"asked_refuses_wrong_lengths_and_numbers", t_asked_refuses_wrong_lengths_and_numbers},
            {"agreed_refuses_wrong_lengths_and_numbers", t_agreed_refuses_wrong_lengths_and_numbers},
            {"ended_refuses_wrong_lengths_spare_bytes_and_numbers", t_ended_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"accepted_refuses_wrong_lengths_and_numbers", t_accepted_refuses_wrong_lengths_and_numbers},
            {"not_counted_refuses_wrong_lengths_and_numbers", t_not_counted_refuses_wrong_lengths_and_numbers},
            {"an_agreed_act_without_a_whole_proof_is_refused", t_an_agreed_act_without_a_whole_proof_is_refused},
            {"an_answer_names_the_question_it_belongs_to", t_an_answer_names_the_question_it_belongs_to},
            {"a_yes_is_consumed_and_not_only_recorded", t_a_yes_is_consumed_and_not_only_recorded},
            {"the_reference_into_a_team_is_person_then_project", t_the_reference_into_a_team_is_person_then_project},
            {"the_largest_events_stay_below_the_event_limit", t_the_largest_events_stay_below_the_event_limit},
            {"the_numbers_of_the_old_kinds_are_the_same", t_the_numbers_of_the_old_kinds_are_the_same},
            {"twelve_kinds_pass_in_both_entries_and_no_more", t_twelve_kinds_pass_in_both_entries_and_no_more},
            {"codes_keep_their_numbers", t_codes_keep_their_numbers})
