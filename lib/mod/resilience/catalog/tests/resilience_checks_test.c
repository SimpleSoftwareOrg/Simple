#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/resilience/catalog/resilience_checks.h"
#include "lib/mod/resilience/catalog/tests/resilience_kit.h"

enum { BAD = 0, GOOD = 1, UNKNOWN = 200 };

typedef struct check_case {
    int want;
    const char *line;
} check_case;

static void expect_cases(ctest_t *test, const check_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        resilience_kit_record record;
        const char *seen = cases[index].line;
        if (!resilience_kit_read(core_str_from_cstr(seen), &record)) seen = "it was not read";
        if (!resilience_kit_valid(&record)) seen = "a range refuses it";
        if (resilience_kit_sound(&record) != (cases[index].want == GOOD)) seen = "the check says the opposite";
        CHECK_EQ_STR(test, seen, cases[index].line);
    }
}

static void t_a_writer_and_the_reason_belong_together(ctest_t *test) {
    static const check_case cases[] = {
        {GOOD, "list_seen list=1 state=1 writer=1 number=5"},
        {BAD, "list_seen list=1 state=1 writer=1"},
        {GOOD, "list_seen list=1 state=1 writer=1 number=5 reason=1"},
        {BAD, "list_seen list=1 state=1 writer=1 number=5 reason=2"},
        {BAD, "list_seen list=1 state=1 writer=1 number=5 reason=3"},
        {BAD, "list_seen list=1 state=1 writer=1 number=5 reason=4"},
        {BAD, "list_seen list=1 state=1 writer=1 number=5 reason=5"},
        {GOOD, "list_seen list=1 state=1 writer=1 number=5 reason=6"},
        {BAD, "list_seen list=1 state=1 writer=1 number=5 reason=7"},
        {GOOD, "list_seen list=1 state=1 writer=1 number=5 reason=8"},
        {BAD, "list_seen list=1 state=1 writer=1 number=5 reason=9"},
        {GOOD, "list_seen list=1 state=1 writer=1 number=5 reason=10"},
        {GOOD, "list_seen list=1 state=1"},
        {BAD, "list_seen list=1 state=1 reason=1"},
        {BAD, "list_seen list=1 state=1 reason=2"},
        {GOOD, "list_seen list=1 state=1 reason=3"},
        {GOOD, "list_seen list=1 state=1 reason=4"},
        {GOOD, "list_seen list=1 state=1 reason=5"},
        {BAD, "list_seen list=1 state=1 reason=6"},
        {GOOD, "list_seen list=1 state=1 reason=7"},
        {BAD, "list_seen list=1 state=1 reason=8"},
        {GOOD, "list_seen list=1 state=1 reason=9"},
        {GOOD, "list_seen list=1 state=1 reason=10"},
    };
    expect_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_votes_lie_inside_the_voters(ctest_t *test) {
    static const check_case cases[] = {
        {GOOD, "list_seen list=1 state=1 known=1 voters=1+2+4 votes=1+4 forgot=2"},
        {BAD, "list_seen list=1 state=1 known=1 voters=1+2 votes=1+4"},
        {BAD, "list_seen list=1 state=1 known=1 voters=1+2 votes=1 forgot=4"},
        {BAD, "list_seen list=1 state=1 known=1 voters=1+2 votes=1+2 forgot=2"},
        {BAD, "list_seen list=1 state=1 known=1 voters=0+1"},
        {BAD, "list_seen list=1 state=1 known=1 voters=0+1 votes=0"},
        {GOOD, "list_seen list=1 state=1 known=2 whole=1+31"},
        {BAD, "list_seen list=1 state=1 known=2 whole=0+1"},
    };
    expect_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_what_known_does_not_name_is_0(ctest_t *test) {
    static const check_case cases[] = {
        {BAD, "list_seen list=1 state=1 known=30 voters=1"},
        {BAD, "list_seen list=1 state=1 known=29 whole=1"},
        {GOOD, "list_seen list=1 state=1 known=4 gap_from_us=9 gap_because=4"},
        {BAD, "list_seen list=1 state=1 known=27 gap_from_us=9"},
        {BAD, "list_seen list=1 state=1 known=27 gap_because=4"},
        {GOOD, "list_seen list=1 state=1 known=8 place=7"},
        {BAD, "list_seen list=1 state=1 known=23 place=7"},
        {GOOD, "list_seen list=1 state=1 known=16 asides=1"},
        {BAD, "list_seen list=1 state=1 known=15 asides=1"},
        {GOOD, "list_seen list=1 state=1 known=31"},
        {GOOD, "copy_seen list=1 machine=2 state=2 known=3 place=7 behind_ms=9"},
        {BAD, "copy_seen list=1 machine=2 state=2 known=2 place=7"},
        {BAD, "copy_seen list=1 machine=2 state=2 known=1 behind_ms=9"},
    };
    expect_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_copy_that_differs_names_the_system(ctest_t *test) {
    static const check_case cases[] = {
        {GOOD, "copy_seen list=1 machine=2 state=3 differs_system=1 differs_at=7"},
        {GOOD, "copy_seen list=1 machine=2 state=3 differs_system=1"},
        {BAD, "copy_seen list=1 machine=2 state=3"},
        {BAD, "copy_seen list=1 machine=2 state=1 differs_system=1"},
        {BAD, "copy_seen list=1 machine=2 state=6 differs_system=1"},
        {BAD, "copy_seen list=1 machine=2 state=2 differs_at=7"},
        {GOOD, "copy_seen list=1 machine=2 state=7 differs_system=1 differs_at=7"},
    };
    expect_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_an_event_is_put_aside_after_two_deaths(ctest_t *test) {
    static const check_case cases[] = {
        {GOOD, "event_aside seq=9 list=2 system=1 deaths=2 state=1 machines=1"},
        {BAD, "event_aside seq=9 list=2 system=1 deaths=1 state=1 machines=1"},
        {GOOD, "event_aside seq=9 list=2 system=1 deaths=1 state=2 machines=1+2"},
        {BAD, "event_aside seq=9 list=2 system=1 deaths=2 state=1 machines=0+1"},
        {GOOD, "file_missing digest=d1 seq=88 list=2 system=1 machine=1 state=1"},
        {BAD, "file_missing seq=88 list=2 system=1 machine=1 state=1"},
    };
    expect_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_the_last_byte_of_a_digest_counts(ctest_t *test) {
    resilience_file_missing missing = {.seq = 88};
    CHECK(test, !resilience_file_missing_sound(&missing));
    missing.digest[RESILIENCE_DIGEST_BYTES - 1] = 1;
    CHECK(test, resilience_file_missing_sound(&missing));
}

static void t_files_are_in_a_place_that_fits_the_machines(ctest_t *test) {
    static const check_case cases[] = {
        {GOOD, "files_seen set=sessions from=1 into=2 place=1 state=1"},
        {BAD, "files_seen set=sessions from=1 into=1 place=1 state=1"},
        {GOOD, "files_seen set=sessions from=1 into=1 place=2 state=1"},
        {BAD, "files_seen set=sessions from=1 into=2 place=2 state=1"},
        {GOOD, "files_seen set=sessions from=1 into=1 place=3 state=2"},
        {BAD, "files_seen set=sessions from=1 into=2 place=3 state=2"},
        {GOOD, "files_seen set=sessions from=1 into=1 place=4 state=4 drops=1"},
        {BAD, "files_seen set=sessions from=1 into=2 place=4 state=4 drops=1"},
        {BAD, "files_seen set=sessions from=1 into=1 place=4 state=1"},
        {BAD, "files_seen set=sessions from=1 into=1 place=2 state=4"},
        {GOOD, "files_seen set=sessions from=1 into=2 place=1 state=4 drops=1"},
        {BAD, "files_seen set=sessions from=1 into=2 state=1"},
        {BAD, "files_seen set=sessions from=1 into=1 state=1"},
        {BAD, "files_seen set=sessions from=1 place=1 state=3"},
        {GOOD, "files_seen set=sessions from=1 state=3 left_out=2"},
        {GOOD, "files_seen set=sessions from=1 state=4"},
        {BAD, "files_seen set=sessions from=1 state=1"},
        {BAD, "files_seen set=sessions from=1 state=2"},
        {BAD, "files_seen set=sessions from=1 into=2 place=1 state=3"},
        {BAD, "files_seen set=sessions from=1 place=4 state=4"},
    };
    expect_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_files_without_a_copy_have_no_amounts(ctest_t *test) {
    static const check_case cases[] = {
        {GOOD, "files_seen set=sessions from=1 into=2 place=1 state=2 behind_bytes=9 left_out=1 drops=1"},
        {BAD, "files_seen set=sessions from=1 into=2 place=1 state=4 behind_bytes=9"},
        {BAD, "files_seen set=sessions from=1 state=3 behind_bytes=9"},
        {BAD, "files_seen set=sessions from=1 state=3 drops=1"},
        {BAD, "files_seen set=sessions from=1 state=4 drops=1"},
        {BAD, "files_seen set=sessions from=1 into=2 place=1 state=4 left_out=1"},
        {BAD, "files_seen from=1 into=2 place=1 state=1"},
    };
    expect_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_place_that_is_not_known_may_lie_on_no_machine(ctest_t *test) {
    static const check_case cases[] = {
        {GOOD, "files_seen set=sessions from=1 place=5 state=1"},
        {GOOD, "files_seen set=sessions from=1 place=5 state=2 behind_bytes=9 left_out=1 drops=1"},
        {GOOD, "files_seen set=sessions from=1 place=5 state=3"},
        {GOOD, "files_seen set=sessions from=1 place=5 state=4"},
        {GOOD, "files_seen set=sessions from=1 into=2 place=5 state=4"},
        {BAD, "files_seen set=sessions from=1 into=2 place=5 state=3"},
        {BAD, "files_seen set=sessions from=1 place=5 state=3 drops=1"},
    };
    expect_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_an_outside_set_tells_what_it_has(ctest_t *test) {
    static const check_case cases[] = {
        {GOOD, "outside_seen set=keys outcome=3"},
        {BAD, "outside_seen set=keys outcome=3 taken_us=5"},
        {BAD, "outside_seen set=keys outcome=3 restored_us=5 equal=1"},
        {GOOD, "outside_seen set=keys outcome=1 taken_us=5"},
        {BAD, "outside_seen set=keys outcome=1"},
        {GOOD, "outside_seen set=keys outcome=2"},
        {GOOD, "outside_seen set=keys outcome=2 taken_us=5 restored_us=6 equal=2"},
        {BAD, "outside_seen set=keys outcome=1 taken_us=5 restored_us=6"},
        {BAD, "outside_seen set=keys outcome=1 taken_us=5 equal=1"},
        {BAD, "outside_seen outcome=3"},
    };
    expect_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_restart_names_the_start_it_ends(ctest_t *test) {
    static const check_case cases[] = {
        {GOOD, "restart_asked machine=3 boot=103 wish=1"},
        {BAD, "restart_asked machine=3 wish=1"},
        {GOOD, "machine_busy machine=3 boot=103 jobs=1"},
        {BAD, "machine_busy machine=3 jobs=1"},
        {GOOD, "hold_restart machine=3 boot=103 hold=1 sign=1"},
        {BAD, "hold_restart machine=3 hold=1 sign=1"},
        {GOOD, "restart_now asked=20 machine=3 boot=103 why=1"},
        {BAD, "restart_now asked=20 machine=3 why=1"},
        {GOOD, "restart_done asked=20 machine=3 boot_before=103 boot_after=203 how=1"},
        {BAD, "restart_done asked=20 machine=3 boot_after=203 how=1"},
        {BAD, "restart_done asked=20 machine=3 boot_before=103 how=1"},
        {BAD, "restart_done asked=20 machine=3 boot_before=103 boot_after=103 how=1"},
    };
    expect_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_only_an_end_says_why(ctest_t *test) {
    static const check_case cases[] = {
        {GOOD, "empty_machine asked=20 machine=3 boot=103 sign=1"},
        {BAD, "empty_machine asked=20 machine=3 sign=1"},
        {BAD, "empty_machine asked=20 machine=3 boot=103 sign=1 why=1"},
        {BAD, "empty_machine asked=20 machine=3 boot=103 sign=1 why=3"},
        {GOOD, "empty_machine asked=20 machine=3 boot=103 sign=1 why=4"},
        {GOOD, "empty_machine asked=20 machine=3 boot=103 sign=2 why=1"},
        {BAD, "empty_machine asked=20 machine=3 boot=103 sign=2"},
        {GOOD, "empty_machine asked=20 machine=3 boot=103 sign=3"},
        {GOOD, "empty_machine asked=20 machine=3 boot=103 sign=3 why=1"},
    };
    expect_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_list_goes_to_another_machine(ctest_t *test) {
    static const check_case cases[] = {
        {GOOD, "hand_over list=2 writer=3 from=1 into=2 why=1"},
        {BAD, "hand_over list=2 writer=3 from=1 into=1 why=1"},
        {BAD, "hand_over list=2 writer=3 from=1 into=2 why=2"},
        {GOOD, "hand_over list=2 writer=3 from=1 into=2 why=2 asked=20"},
        {BAD, "hand_over list=2 writer=3 from=1 into=2 why=1 asked=20"},
        {BAD, "hand_over list=2 writer=3 from=1 into=2 why=3 asked=20"},
    };
    expect_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_the_time_of_an_end_is_only_told_afterwards(ctest_t *test) {
    static const check_case cases[] = {
        {GOOD, "over what=5 list=2 how=3 until_us=9"},
        {BAD, "over what=5 list=2 how=3"},
        {GOOD, "over what=5 list=2 how=1"},
        {BAD, "over what=5 list=2 how=1 until_us=9"},
        {BAD, "over what=5 list=2 how=4 until_us=9"},
        {GOOD, "over what=5 list=2 how=5 until_us=9"},
        {GOOD, "over what=5 list=2 how=5"},
        {BAD, "over what=5 how=1"},
    };
    expect_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_set_is_a_word_and_nothing_behind_it(ctest_t *test) {
    static const check_case cases[] = {
        {GOOD, "outside_seen outcome=3 set=a"},
        {GOOD, "outside_seen outcome=3 set=z9-"},
        {GOOD, "outside_seen outcome=3 set=abcdefghijklmnop"},
        {BAD, "outside_seen outcome=3 set=abcdefghijklmnoP"},
        {BAD, "outside_seen outcome=3 set=Keys"},
        {BAD, "outside_seen outcome=3 set=9keys"},
        {BAD, "outside_seen outcome=3 set=-keys"},
        {BAD, "outside_seen outcome=3 set=a.b"},
        {BAD, "outside_seen outcome=3 set=a@b"},
        {BAD, "outside_seen outcome=3 set=a/b"},
        {BAD, "outside_seen outcome=3 set=a:b"},
        {BAD, "outside_seen outcome=3 set=a_b"},
        {BAD, "outside_seen outcome=3 set=a{b"},
        {GOOD, "warned what=200 set=keys"},
        {BAD, "warned what=200 set=Keys"},
        {BAD, "over what=200 how=1 set=a.b"},
    };
    expect_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_a_byte_behind_the_first_zero_is_refused(ctest_t *test) {
    resilience_outside_seen outside = {.set = "keys", .outcome = RESILIENCE_OUTSIDE_OPEN};
    resilience_files_seen files = {.set = "keys", .from = 1, .into = 2, .place = RESILIENCE_PLACE_OTHER_MACHINE, .state = RESILIENCE_FILES_IN_TIME};
    resilience_warned warned = {.what = RESILIENCE_WARNS_MACHINE_AWAY, .machine = 1};
    CHECK(test, resilience_outside_seen_sound(&outside));
    CHECK(test, resilience_files_seen_sound(&files));
    CHECK(test, resilience_warned_sound(&warned));
    outside.set[RESILIENCE_SET_BYTES - 1] = 'x';
    files.set[RESILIENCE_SET_BYTES - 1] = 'x';
    warned.set[RESILIENCE_SET_BYTES - 1] = 'x';
    CHECK(test, !resilience_outside_seen_sound(&outside));
    CHECK(test, !resilience_files_seen_sound(&files));
    CHECK(test, !resilience_warned_sound(&warned));
}

static const struct {
    const char *field;
    const char *line;
} codes[] = {
    {"reason", "list_seen list=1 state=1 writer=1 number=5 reason=1"},
    {"reason", "list_seen list=1 state=1 reason=3"},
    {"by_itself", "list_seen list=1 state=1"},
    {"state", "list_seen list=1 state=1"},
    {"known", "list_seen list=1 state=1"},
    {"gap_because", "list_seen list=1 state=1 known=4 gap_from_us=9"},
    {"state", "copy_seen list=1 machine=2 state=1"},
    {"state", "copy_seen list=1 machine=2 state=3 differs_system=1"},
    {"reason", "copy_seen list=1 machine=2 state=1"},
    {"known", "copy_seen list=1 machine=2 state=1"},
    {"kind", "act_unknown seq=1 list=2 system=1 kind=4"},
    {"why", "act_unknown seq=1 list=2 system=1 kind=4"},
    {"state", "event_aside seq=1 list=2 system=1 deaths=1 state=2"},
    {"state", "file_missing digest=d1 seq=1 list=2 system=1 machine=1 state=1"},
    {"place", "files_seen set=sessions from=1 into=2 place=1 state=1"},
    {"place", "files_seen set=sessions from=1 into=1 place=4 state=4"},
    {"state", "files_seen set=sessions from=1 into=2 place=1 state=1"},
    {"state", "files_seen set=sessions from=1 into=1 place=4 state=4"},
    {"state", "files_seen set=sessions from=1 into=1 place=2 state=1"},
    {"place", "files_seen set=sessions from=1 state=3"},
    {"place", "files_seen set=sessions from=1 state=4"},
    {"state", "files_seen set=sessions from=1 state=3"},
    {"state", "way_seen from_list=2 into_list=1 state=1"},
    {"sign", "empty_machine asked=1 boot=1 machine=3 sign=1"},
    {"why", "empty_machine asked=1 boot=1 machine=3 sign=1"},
    {"why", "empty_machine asked=1 boot=1 machine=3 sign=2 why=1"},
    {"what", "warned what=6 list=2 machine=3"},
    {"what", "warned what=16 set=sessions machine=1 about=2"},
    {"because", "warned what=5 list=2 because=4"},
    {"what", "over what=6 list=2 machine=3 how=1"},
    {"how", "over what=5 list=2 how=1"},
    {"how", "over what=5 list=2 how=3 until_us=9"},
};

static void t_resilience_reader_is_calm(ctest_t *test) {
    for (size_t index = 0; index < sizeof codes / sizeof codes[0]; index++) {
        resilience_kit_record record;
        const char *seen = codes[index].line;
        CHECK(test, resilience_kit_read(core_str_from_cstr(seen), &record));
        CHECK(test, resilience_kit_valid(&record) && resilience_kit_sound(&record));
        const resilience_kit_field *field = resilience_kit_find(record.entry, core_str_from_cstr(codes[index].field));
        CHECK(test, field != NULL);
        if (field != NULL) record.bytes[field->offset] = UNKNOWN;
        if (!resilience_kit_valid(&record) || !resilience_kit_sound(&record)) seen = codes[index].field;
        CHECK_EQ_STR(test, seen, codes[index].line);
    }
}

CTEST_SUITE("resilience_checks",
            {"a_writer_and_the_reason_belong_together", t_a_writer_and_the_reason_belong_together},
            {"votes_lie_inside_the_voters", t_votes_lie_inside_the_voters},
            {"what_known_does_not_name_is_0", t_what_known_does_not_name_is_0},
            {"a_copy_that_differs_names_the_system", t_a_copy_that_differs_names_the_system},
            {"an_event_is_put_aside_after_two_deaths", t_an_event_is_put_aside_after_two_deaths},
            {"the_last_byte_of_a_digest_counts", t_the_last_byte_of_a_digest_counts},
            {"files_are_in_a_place_that_fits_the_machines", t_files_are_in_a_place_that_fits_the_machines},
            {"files_without_a_copy_have_no_amounts", t_files_without_a_copy_have_no_amounts},
            {"a_place_that_is_not_known_may_lie_on_no_machine", t_a_place_that_is_not_known_may_lie_on_no_machine},
            {"an_outside_set_tells_what_it_has", t_an_outside_set_tells_what_it_has},
            {"a_restart_names_the_start_it_ends", t_a_restart_names_the_start_it_ends},
            {"only_an_end_says_why", t_only_an_end_says_why},
            {"a_list_goes_to_another_machine", t_a_list_goes_to_another_machine},
            {"the_time_of_an_end_is_only_told_afterwards", t_the_time_of_an_end_is_only_told_afterwards},
            {"a_set_is_a_word_and_nothing_behind_it", t_a_set_is_a_word_and_nothing_behind_it},
            {"a_byte_behind_the_first_zero_is_refused", t_a_byte_behind_the_first_zero_is_refused},
            {"resilience_reader_is_calm", t_resilience_reader_is_calm})
