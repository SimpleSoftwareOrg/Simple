#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_faults/fault/catalog/fault_sound.h"
#include "systems/factory_faults/fault/catalog/tests/fault_kit.h"

static fault_kit_record record;

static void expect_refused(ctest_t *test, const fault_kit_change *changes, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK_EQ_STR(test, fault_kit_wrong(&changes[index], false), "");
}

static void expect_taken(ctest_t *test, const fault_kit_change *changes, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK_EQ_STR(test, fault_kit_wrong(&changes[index], true), "");
}

static bool reason_is_sound(uint16_t bytes, uint8_t seal, uint32_t person) {
    fault_excuse_wanted wanted;
    if (!fault_kit_read(core_str_from_cstr(fault_kit_good[FAULT_KIT_EXCUSE_WANTED]), &record)) return false;
    memcpy(&wanted, record.bytes, sizeof wanted);
    wanted.reason_bytes = bytes;
    wanted.reason_seal = seal;
    wanted.person = person;
    memcpy(record.bytes, &wanted, sizeof wanted);
    memset(record.bytes + sizeof wanted + wanted.name_bytes, 'r', bytes);
    record.length = (uint32_t)(sizeof wanted + wanted.name_bytes + bytes);
    return fault_kit_is_sound(&record);
}

static void t_an_agent_hands_in_no_proof(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_PROVEN, "said_by=2"}, {FAULT_KIT_PROVEN, "said_by=2 person=4"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_PROVEN, "said_by=1 person=4"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
}

static void t_a_part_that_is_missing_is_no_proof(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_PROVEN, "parts_held=30"}, {FAULT_KIT_PROVEN, "parts_held=15"}, {FAULT_KIT_PROVEN, "parts_wanted=95"},
        {FAULT_KIT_PROVEN, "parts_wanted=128 parts_held=159"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_PROVEN, "parts_held=95"}, {FAULT_KIT_PROVEN, "parts_wanted=34 parts_held=34 good=0 good_wanted=0 repeats=0"},
        {FAULT_KIT_PROVEN, "parts_wanted=64 parts_held=64 good=0 good_wanted=0 repeats=0"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
}

static void t_a_proof_has_its_table_and_its_numbers(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_PROVEN, "proof_hash=0"}, {FAULT_KIT_PROVEN, "good=299"}, {FAULT_KIT_PROVEN, "good=29 good_wanted=29"},
        {FAULT_KIT_PROVEN, "repeats=19"}, {FAULT_KIT_PROVEN, "parts_wanted=15 good=299"}, {FAULT_KIT_PROVEN, "parts_wanted=23 repeats=19"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_PROVEN, "good=30 good_wanted=30"}, {FAULT_KIT_PROVEN, "good=301"}, {FAULT_KIT_PROVEN, "repeats=21"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
}

static void t_a_forgotten_end_is_no_exception_for_ever(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_EXCUSE_WANTED, "until_us=0"}, {FAULT_KIT_EXCUSED, "until_us=0"}, {FAULT_KIT_EXCUSE_LOST, "until_us=0"},
        {FAULT_KIT_CLOSED, "how=2 check=0 answer=0 sees=0"}, {FAULT_KIT_OPENED_AGAIN, "until_us=0"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_CLOSED, "how=2 until_us=h9 check=0 answer=0 sees=0"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
}

static void t_only_an_exception_has_an_end(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_EXCUSE_WANTED, "asks=2"}, {FAULT_KIT_EXCUSED, "asks=2"}, {FAULT_KIT_EXCUSE_LOST, "asks=2"},
        {FAULT_KIT_EXCUSE_WANTED, "asks=3"}, {FAULT_KIT_EXCUSED, "asks=8 until_us=0"}, {FAULT_KIT_EXCUSE_LOST, "asks=3"},
        {FAULT_KIT_CLOSED, "until_us=h9"}, {FAULT_KIT_OPENED_AGAIN, "reopened_by=2"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_EXCUSE_WANTED, "asks=2 until_us=0"}, {FAULT_KIT_EXCUSED, "asks=2 until_us=0"},
        {FAULT_KIT_EXCUSE_LOST, "asks=2 until_us=0"}, {FAULT_KIT_OPENED_AGAIN, "reopened_by=2 until_us=0"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
}

static void t_a_reason_is_plain_or_sealed_for_a_person(ctest_t *test) {
    CHECK(test, !reason_is_sound(0, 0, 0));
    CHECK(test, reason_is_sound(1, 0, 0));
    CHECK(test, fault_kit_is_valid(&record));
    CHECK(test, reason_is_sound(FAULT_REASON_MOST, 0, 0));
    CHECK(test, !reason_is_sound(FAULT_REASON_MOST + 1, 0, 0));
    CHECK(test, reason_is_sound(FAULT_REASON_HELD_MOST, 1, 4));
    CHECK(test, fault_kit_is_valid(&record));
    CHECK(test, !reason_is_sound(FAULT_REASON_HELD_MOST, 1, 0));
}

static void t_a_wrong_name_of_a_kind_goes_into_no_question(ctest_t *test) {
    CHECK(test, fault_kit_line_is_sound("1 excuse_wanted fault=1 run=6 project=2 item_number=9 reason_bytes=1 said_by=2 origin=3 asks=2 | r"));
    CHECK(test, fault_kit_line_is_sound("1 excuse_wanted fault=1 run=6 project=2 item_number=9 name_bytes=1 reason_bytes=1 said_by=2 origin=3 asks=2 | a; r"));
    CHECK(test, !fault_kit_line_is_sound("1 excuse_wanted fault=1 run=6 project=2 item_number=9 name_bytes=1 reason_bytes=1 said_by=2 origin=3 asks=2 | A; r"));
}

static void t_a_wish_has_its_words(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_CONTROL_WANTED, "words_hash=0"}, {FAULT_KIT_SWEEP_WANTED, "words_hash=0"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_CONTROL_WANTED, "writer=0"}, {FAULT_KIT_SWEEP_WANTED, "writer_first=0 writer_second=0"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
}

static void t_a_guard_is_wished_for_a_kind(ctest_t *test) {
    CHECK(test, fault_kit_line_is_sound("1 control_wanted fault=1 item=9 words_bytes=1 words_hash=d:w project=2 item_number=9 round=1 what=1 why=2 origin=3"));
    CHECK(test, !fault_kit_line_is_sound("1 control_wanted fault=1 item=9 words_bytes=1 words_hash=d:w project=2 item_number=9 round=1 what=2 why=2 origin=3"));
    static const fault_kit_change refused[] = {
        {FAULT_KIT_CONTROL_WANTED, "what=3"}, {FAULT_KIT_CONTROL_WANTED, "kind=0 what=1"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_CONTROL_WANTED, "what=1"}, {FAULT_KIT_CONTROL_WANTED, "why=16"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
}

static void t_closed_work_says_how_and_for_what(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_WORK_CLOSED, "cause=0"}, {FAULT_KIT_WORK_CLOSED, "cause_kind=0"}, {FAULT_KIT_WORK_CLOSED, "other=0"},
        {FAULT_KIT_WORK_CLOSED, "item_how=7"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_WORK_CLOSED, "cause=0 cause_kind=0"}, {FAULT_KIT_WORK_CLOSED, "item_how=6 other=0"},
        {FAULT_KIT_WORK_CLOSED, "item_kind=32"}, {FAULT_KIT_WORK_CLOSED, "cause_kind=32"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
}

static void t_a_wish_that_still_waits_is_not_lost(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_WISH_LOST, "code=1"}, {FAULT_KIT_WISH_LOST, "code=2"}, {FAULT_KIT_WISH_LOST, "code=5"},
        {FAULT_KIT_WISH_LOST, "lost_by=2"}, {FAULT_KIT_WISH_LOST, "lost_by=3 code=3"}, {FAULT_KIT_WISH_LOST, "lost_by=8"},
        {FAULT_KIT_WISH_LOST, "cause=0"}, {FAULT_KIT_WISH_LOST, "cause_kind=5"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_WISH_LOST, "lost_by=2 code=1"}, {FAULT_KIT_WISH_LOST, "cause_kind=4"}, {FAULT_KIT_WISH_LOST, "cause_kind=14"},
        {FAULT_KIT_WISH_LOST, "code=64"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
}

static void t_a_question_that_is_open_is_not_lost(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_EXCUSE_LOST, "lost_by=1"}, {FAULT_KIT_EXCUSE_LOST, "lost_by=2"}, {FAULT_KIT_EXCUSE_LOST, "lost_by=6"},
        {FAULT_KIT_EXCUSE_LOST, "own=9"}, {FAULT_KIT_EXCUSE_LOST, "lost_by=5 own=9"}, {FAULT_KIT_EXCUSE_LOST, "lost_by=3 until_us=0"},
        {FAULT_KIT_EXCUSE_LOST, "lost_by=3 own=9 until_us=0 code=5"}, {FAULT_KIT_EXCUSE_LOST, "lost_by=3 own=9"},
        {FAULT_KIT_EXCUSE_LOST, "lost_by=3 own=9 until_us=0 asks=3"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_EXCUSE_LOST, "lost_by=5"}, {FAULT_KIT_EXCUSE_LOST, "code=5"}, {FAULT_KIT_EXCUSE_LOST, "lost_by=3 own=9 until_us=0"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
}

static void t_a_fault_closes_in_one_way(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_CLOSED, "how=5 check=0 answer=0 sees=0"}, {FAULT_KIT_CLOSED, "how=3 check=0 answer=0 sees=0"},
        {FAULT_KIT_CLOSED, "other=1100"}, {FAULT_KIT_CLOSED, "answer=0 sees=0"}, {FAULT_KIT_CLOSED, "how=4"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_CLOSED, "how=3 other=1100 check=0 answer=0 sees=0"}, {FAULT_KIT_CLOSED, "how=4 check=0 answer=0 sees=0"},
        {FAULT_KIT_CLOSED, "how=4 check=0"}, {FAULT_KIT_WORK_UNDONE, "undone_why=9"}, {FAULT_KIT_OPENED_AGAIN, "reopened_by=16 until_us=0"},
        {FAULT_KIT_CLOSED, "how_before=9"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
}

CTEST_SUITE("fault_sound_wishes",
            {"an_agent_hands_in_no_proof", t_an_agent_hands_in_no_proof},
            {"a_part_that_is_missing_is_no_proof", t_a_part_that_is_missing_is_no_proof},
            {"a_proof_has_its_table_and_its_numbers", t_a_proof_has_its_table_and_its_numbers},
            {"a_forgotten_end_is_no_exception_for_ever", t_a_forgotten_end_is_no_exception_for_ever},
            {"only_an_exception_has_an_end", t_only_an_exception_has_an_end},
            {"a_reason_is_plain_or_sealed_for_a_person", t_a_reason_is_plain_or_sealed_for_a_person},
            {"a_wrong_name_of_a_kind_goes_into_no_question", t_a_wrong_name_of_a_kind_goes_into_no_question},
            {"a_wish_has_its_words", t_a_wish_has_its_words},
            {"a_guard_is_wished_for_a_kind", t_a_guard_is_wished_for_a_kind},
            {"closed_work_says_how_and_for_what", t_closed_work_says_how_and_for_what},
            {"a_wish_that_still_waits_is_not_lost", t_a_wish_that_still_waits_is_not_lost},
            {"a_question_that_is_open_is_not_lost", t_a_question_that_is_open_is_not_lost},
            {"a_fault_closes_in_one_way", t_a_fault_closes_in_one_way})
