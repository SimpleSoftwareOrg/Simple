#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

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

static void t_a_good_record_of_each_entry_is_sound(ctest_t *test) {
    for (size_t index = 0; index < FAULT_KIT_ENTRIES; index++) {
        CHECK(test, fault_kit_line_is_sound(fault_kit_good[index]));
    }
}

static void t_a_record_with_another_length_is_refused(ctest_t *test) {
    for (size_t index = 0; index < FAULT_KIT_ENTRIES; index++) {
        const ev_entry *entry = fault_catalog.entries[index];
        CHECK(test, fault_kit_read(core_str_from_cstr(fault_kit_good[index]), &record));
        CHECK(test, fault_sound(entry, record.bytes, record.length));
        CHECK(test, !fault_sound(entry, record.bytes, record.length + 1));
        CHECK(test, !fault_sound(entry, record.bytes, record.length - 1));
        CHECK(test, !fault_sound(entry, record.bytes, entry->fixed_bytes - 1));
        CHECK(test, !fault_sound(entry, record.bytes, 0));
    }
}

static void t_a_record_that_stops_early_is_not_read(ctest_t *test) {
    static unsigned char one_byte[1];
    for (size_t index = 0; index < FAULT_KIT_ENTRIES; index++) {
        CHECK(test, !fault_sound(fault_catalog.entries[index], one_byte, sizeof one_byte));
    }
}

static void check_unsound(ctest_t *test, const fault_kit_change *changes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK(test, fault_kit_read(core_str_from_cstr(fault_kit_good[changes[index].line]), &record));
        CHECK(test, fault_kit_change_to(&record, changes[index].changes));
        CHECK_EQ_STR(test, fault_kit_is_sound(&record) ? changes[index].changes : "", "");
    }
}

static void t_a_length_is_that_of_the_text_behind(ctest_t *test) {
    static const fault_kit_change changes[] = {
        {FAULT_KIT_KINDED, "name_bytes=13"},         {FAULT_KIT_KINDED, "name_bytes=15"},       {FAULT_KIT_ANSWERED, "check_name_bytes=23"},
        {FAULT_KIT_CONTROL_WANTED, "name_bytes=13"}, {FAULT_KIT_SWEEP_WANTED, "name_bytes=13"}, {FAULT_KIT_EXCUSE_WANTED, "reason_bytes=29"},
    };
    check_unsound(test, changes, sizeof changes / sizeof changes[0]);
}

static void t_what_the_ranges_refuse_is_not_sound_either(ctest_t *test) {
    static const fault_kit_change changes[] = {
        {FAULT_KIT_OPENED, "when=0"},
        {FAULT_KIT_OPENED, "item.epoch=0"},
        {FAULT_KIT_REFUSED, "item.epoch=0"},
        {FAULT_KIT_ANSWERED, "item.cluster=0"},
        {FAULT_KIT_PROVEN, "parts_wanted=0"},
        {FAULT_KIT_EXCUSED, "ask.epoch=0"},
        {FAULT_KIT_CONTROL_WANTED, "item.epoch=0"},
        {FAULT_KIT_SWEEP_WANTED, "item.epoch=0"},
        {FAULT_KIT_WORK_CLOSED, "item.epoch=0"},
        {FAULT_KIT_WORK_UNDONE, "item.epoch=0"},
        {FAULT_KIT_CLOSED, "item.epoch=0"},
        {FAULT_KIT_OPENED_AGAIN, "item.epoch=0"},
        {FAULT_KIT_KINDED, "said_by=0"},
        {FAULT_KIT_ANSWERED, "said_by=4"},
        {FAULT_KIT_EXCUSE_WANTED, "said_by=4"},
        {FAULT_KIT_PROVEN, "said_by=4"},
    };
    check_unsound(test, changes, sizeof changes / sizeof changes[0]);
}

static void t_an_entry_of_somebody_else_is_never_sound(ctest_t *test) {
    CHECK(test, fault_kit_read(core_str_from_cstr(fault_kit_good[FAULT_KIT_OPENED]), &record));
    for (size_t index = FAULT_KIT_ENTRIES; index < fault_catalog.entry_count; index++) {
        CHECK(test, !fault_sound(fault_catalog.entries[index], record.bytes, record.length));
    }
}

static void t_a_key_is_whole_or_0(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_OPENED, "back.cluster=0"}, {FAULT_KIT_OPENED, "back.epoch=0"}, {FAULT_KIT_OPENED, "back.seq=0"},
        {FAULT_KIT_OPENED, "back=0 back.epoch=1"}, {FAULT_KIT_OPENED, "back=0 back.cluster=1"}, {FAULT_KIT_EXCUSE_WANTED, "item.cluster=0"},
        {FAULT_KIT_EXCUSE_WANTED, "item.epoch=0"}, {FAULT_KIT_EXCUSE_WANTED, "item.seq=0"}, {FAULT_KIT_WORK_CLOSED, "other.cluster=0"},
        {FAULT_KIT_WORK_CLOSED, "item_how=2 other.seq=0"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_OPENED, "back=0"}, {FAULT_KIT_OPENED, "back=960/2"}, {FAULT_KIT_EXCUSE_WANTED, "item=0"},
        {FAULT_KIT_WORK_CLOSED, "item_how=2 other=0"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
}

static void t_a_moment_without_a_meaning_is_refused(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_OPENED, "when=4"}, {FAULT_KIT_OPENED, "when=8"}, {FAULT_KIT_REFUSED, "when=4"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_OPENED, "when=2"}, {FAULT_KIT_OPENED, "when=3"}, {FAULT_KIT_REFUSED, "when=3"}, {FAULT_KIT_OPENED, "seen=0"},
        {FAULT_KIT_OPENED, "seen=16"}, {FAULT_KIT_REFUSED, "reason=16"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
}

static void t_not_found_is_not_forgotten(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_KINDED, "writer=0"}, {FAULT_KIT_KINDED, "written_by=1"}, {FAULT_KIT_KINDED, "written_by=8"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_KINDED, "writer=0 written_by=1"}, {FAULT_KIT_KINDED, "writer=0 written_by=5"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
    CHECK(test, fault_kit_read(core_str_from_cstr(fault_kit_good[FAULT_KIT_KINDED]), &record));
    CHECK(test, fault_kit_change_to(&record, "writer=0 written_by=0"));
    CHECK(test, !fault_kit_is_valid(&record));
    CHECK(test, !fault_kit_is_sound(&record));
}

static void t_a_tree_says_what_sort_of_number_it_is(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_KINDED, "tree=0"}, {FAULT_KIT_KINDED, "tree_form=0"}, {FAULT_KIT_KINDED, "tree=d:a"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_KINDED, "tree=0 tree_form=0"}, {FAULT_KIT_KINDED, "tree=d:a tree_form=2"}, {FAULT_KIT_KINDED, "tree=d:a tree_form=3"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
}

static void t_a_number_belongs_to_the_name_beside_it(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_KINDED, "kind=1"}, {FAULT_KIT_KINDED, "kind=n:a+list+is+ful"}, {FAULT_KIT_ANSWERED, "check=1"},
        {FAULT_KIT_CONTROL_WANTED, "kind=1"}, {FAULT_KIT_SWEEP_WANTED, "kind=1"}, {FAULT_KIT_SWEEP_WANTED, "kind=0"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
}

static void t_a_person_and_an_agent_are_named(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_KINDED, "said_by=1 person=0"}, {FAULT_KIT_KINDED, "said_by=2 run=0"}, {FAULT_KIT_ANSWERED, "said_by=1 person=0"},
        {FAULT_KIT_ANSWERED, "said_by=2 run=0"}, {FAULT_KIT_EXCUSE_WANTED, "said_by=1 person=0"},
        {FAULT_KIT_EXCUSE_WANTED, "said_by=2 run=0"}, {FAULT_KIT_PROVEN, "said_by=1 person=0"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_KINDED, "said_by=1 run=0"}, {FAULT_KIT_KINDED, "said_by=2 person=0"}, {FAULT_KIT_KINDED, "said_by=3 run=0 person=0"},
        {FAULT_KIT_ANSWERED, "said_by=1 run=0"}, {FAULT_KIT_EXCUSE_WANTED, "said_by=2 person=0"}, {FAULT_KIT_PROVEN, "said_by=1 person=4"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
}

static void t_only_a_test_sees_a_fault(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_ANSWERED, "sees=0"}, {FAULT_KIT_ANSWERED, "answer=3 sees=0"}, {FAULT_KIT_ANSWERED, "answer=4 sees=0"},
        {FAULT_KIT_ANSWERED, "answer=1"}, {FAULT_KIT_ANSWERED, "answer=5"}, {FAULT_KIT_ANSWERED, "answer=6"},
        {FAULT_KIT_ANSWERED, "answer=7"}, {FAULT_KIT_CLOSED, "sees=0"}, {FAULT_KIT_CLOSED, "how=4 check=0 answer=0"},
        {FAULT_KIT_GUARD_FAILED, "sees=0"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_ANSWERED, "answer=3 sees=3"}, {FAULT_KIT_ANSWERED, "answer=4 sees=8"}, {FAULT_KIT_ANSWERED, "answer=1 sees=0"},
        {FAULT_KIT_ANSWERED, "answer=7 sees=0"}, {FAULT_KIT_CLOSED, "answer=5 sees=0"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
}

static void t_an_answer_without_a_meaning_is_refused(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_ANSWERED, "answer=8 sees=0"}, {FAULT_KIT_ANSWERED, "answer=16 sees=0"}, {FAULT_KIT_CLOSED, "answer=8 sees=0"},
        {FAULT_KIT_CLOSED, "how=4 check=0 answer=8 sees=0"}, {FAULT_KIT_GUARD_FAILED, "answer=8 sees=0 check_version=0"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
}

static void t_only_a_guard_by_design_has_no_name(ctest_t *test) {
    CHECK(test, fault_kit_line_is_sound("1 answered fault=1 item=9 run=6 said_by=2 answer=1 origin=3"));
    CHECK(test, !fault_kit_line_is_sound("1 answered fault=1 item=9 run=6 said_by=2 answer=2 sees=1 origin=3"));
    CHECK(test, !fault_kit_line_is_sound("1 answered fault=1 item=9 run=6 said_by=2 answer=5 origin=3"));
    CHECK(test, !fault_kit_line_is_sound("1 answered fault=1 item=9 check=7 run=6 said_by=2 answer=1 origin=3"));
    static const fault_kit_change refused[] = {
        {FAULT_KIT_CLOSED, "check=0"}, {FAULT_KIT_CLOSED, "check=0 answer=7 sees=0"}, {FAULT_KIT_GUARD_FAILED, "check=0"},
        {FAULT_KIT_GUARD_FAILED, "check=0 answer=5 sees=0 check_version=0"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_CLOSED, "check=0 answer=1 sees=0"}, {FAULT_KIT_GUARD_FAILED, "check=0 answer=1 sees=0 check_version=0"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
}

static void t_a_version_belongs_to_a_test_or_a_check(ctest_t *test) {
    static const fault_kit_change refused[] = {
        {FAULT_KIT_GUARD_FAILED, "answer=2 check_version=0"}, {FAULT_KIT_GUARD_FAILED, "answer=3 check_version=0"},
        {FAULT_KIT_GUARD_FAILED, "answer=4 check_version=0"}, {FAULT_KIT_GUARD_FAILED, "answer=1 sees=0"},
        {FAULT_KIT_GUARD_FAILED, "answer=5 sees=0"}, {FAULT_KIT_GUARD_FAILED, "answer=6 sees=0"},
        {FAULT_KIT_GUARD_FAILED, "answer=7 sees=0"}, {FAULT_KIT_PROVEN, "check=0"},
    };
    expect_refused(test, refused, sizeof refused / sizeof refused[0]);
    static const fault_kit_change taken[] = {
        {FAULT_KIT_GUARD_FAILED, "answer=3"}, {FAULT_KIT_GUARD_FAILED, "answer=4"},
        {FAULT_KIT_GUARD_FAILED, "answer=5 sees=0 check_version=0"}, {FAULT_KIT_GUARD_FAILED, "answer=6 sees=0 check_version=0"},
        {FAULT_KIT_GUARD_FAILED, "answer=7 sees=0 check_version=0"}, {FAULT_KIT_PROVEN, "check=0 check_version=0"},
        {FAULT_KIT_PROVEN, "check_version=0"},
    };
    expect_taken(test, taken, sizeof taken / sizeof taken[0]);
}

CTEST_SUITE("fault_sound",
            {"a_good_record_of_each_entry_is_sound", t_a_good_record_of_each_entry_is_sound},
            {"a_record_with_another_length_is_refused", t_a_record_with_another_length_is_refused},
            {"a_record_that_stops_early_is_not_read", t_a_record_that_stops_early_is_not_read},
            {"a_length_is_that_of_the_text_behind", t_a_length_is_that_of_the_text_behind},
            {"what_the_ranges_refuse_is_not_sound_either", t_what_the_ranges_refuse_is_not_sound_either},
            {"an_entry_of_somebody_else_is_never_sound", t_an_entry_of_somebody_else_is_never_sound},
            {"a_key_is_whole_or_0", t_a_key_is_whole_or_0},
            {"a_moment_without_a_meaning_is_refused", t_a_moment_without_a_meaning_is_refused},
            {"not_found_is_not_forgotten", t_not_found_is_not_forgotten},
            {"a_tree_says_what_sort_of_number_it_is", t_a_tree_says_what_sort_of_number_it_is},
            {"a_number_belongs_to_the_name_beside_it", t_a_number_belongs_to_the_name_beside_it},
            {"a_person_and_an_agent_are_named", t_a_person_and_an_agent_are_named},
            {"only_a_test_sees_a_fault", t_only_a_test_sees_a_fault},
            {"an_answer_without_a_meaning_is_refused", t_an_answer_without_a_meaning_is_refused},
            {"only_a_guard_by_design_has_no_name", t_only_a_guard_by_design_has_no_name},
            {"a_version_belongs_to_a_test_or_a_check", t_a_version_belongs_to_a_test_or_a_check})
