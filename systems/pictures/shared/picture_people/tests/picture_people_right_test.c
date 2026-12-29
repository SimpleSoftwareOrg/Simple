#include <string.h>

#include "ctest/ctest.h"
#include "systems/pictures/shared/picture_people/tests/picture_people_bench.h"

static uint32_t right_person;

static uint32_t right_of(const char *email) {
    return picture_people_bench_right(email, &right_person);
}

static void right_open(uint8_t role, uint8_t approver) {
    picture_people_bench_open();
    picture_people_bench_added(1, "ada@x.test");
    picture_people_bench_editor(1, role);
    picture_people_bench_approver(1, approver);
}

static void t_nobody_has_a_right_before_a_fact_gives_it(ctest_t *test) {
    picture_people_bench_open();
    CHECK_EQ_U64(test, right_of("ada@x.test"), 0);
    picture_people_bench_added(1, "ada@x.test");
    CHECK_EQ_U64(test, right_of("ada@x.test"), 0);
    CHECK_EQ_U64(test, right_person, 0);
}

static void t_an_editor_brings_in_and_an_approver_gives_the_ok(ctest_t *test) {
    right_open(2, 0);
    CHECK_EQ_U64(test, right_of("ada@x.test"), 1);
    CHECK_EQ_U64(test, right_person, 1);
    right_open(2, 1);
    CHECK_EQ_U64(test, right_of("ada@x.test"), 3);
    right_open(0, 1);
    CHECK_EQ_U64(test, right_of("ada@x.test"), 2);
}

static void t_a_reader_has_no_right(ctest_t *test) {
    right_open(1, 0);
    CHECK_EQ_U64(test, right_of("ada@x.test"), 0);
    CHECK_EQ_U64(test, right_person, 0);
}

static void t_the_email_ignores_ascii_case_and_must_be_whole(ctest_t *test) {
    right_open(2, 0);
    CHECK_EQ_U64(test, right_of("ADA@X.TEST"), 1);
    CHECK_EQ_U64(test, right_of("ada@x.tes"), 0);
    CHECK_EQ_U64(test, right_of("ada@x.testt"), 0);
    CHECK_EQ_U64(test, right_of(""), 0);
}

static void t_a_person_without_an_email_is_nobody(ctest_t *test) {
    picture_people_bench_open();
    picture_people_bench_added(1, "");
    picture_people_bench_approver(1, 1);
    CHECK_EQ_U64(test, right_of(""), 0);
}

static void t_an_email_of_two_people_gives_nothing(ctest_t *test) {
    right_open(2, 1);
    picture_people_bench_added(2, "Ada@x.test");
    CHECK_EQ_U64(test, right_of("ada@x.test"), 0);
    CHECK_EQ_U64(test, right_person, 0);
    picture_people_bench_time(2000);
    picture_people_bench_removed(2);
    CHECK_EQ_U64(test, right_of("ada@x.test"), 3);
}

static void t_a_removed_person_loses_the_right_at_once(ctest_t *test) {
    right_open(2, 1);
    picture_people_bench_time(2000);
    picture_people_bench_removed(1);
    CHECK_EQ_U64(test, right_of("ada@x.test"), 0);
}

static void t_a_right_taken_back_between_two_looks_is_gone(ctest_t *test) {
    right_open(2, 1);
    picture_people_bench_time(2000);
    CHECK_EQ_U64(test, right_of("ada@x.test"), 3);
    picture_people_bench_approver(1, 0);
    CHECK_EQ_U64(test, right_of("ada@x.test"), 1);
    picture_people_bench_editor(1, 1);
    CHECK_EQ_U64(test, right_of("ada@x.test"), 0);
}

static void t_a_changed_email_moves_the_right_with_the_person(ctest_t *test) {
    right_open(2, 0);
    picture_people_bench_time(2000);
    picture_people_bench_email(1, "bo@x.test");
    CHECK_EQ_U64(test, right_of("ada@x.test"), 0);
    CHECK_EQ_U64(test, right_of("bo@x.test"), 1);
}

static void right_change_under_wrong_clocks(void) {
    picture_people_bench_open();
    picture_people_bench_time(INT64_C(4000000000000000));
    picture_people_bench_added(1, "old@x.test");
    picture_people_bench_editor(1, 2);
    picture_people_bench_time(INT64_MIN);
    picture_people_bench_approver(1, 1);
    picture_people_bench_time(2000);
    picture_people_bench_email(1, "new@x.test");
}

static void t_the_last_entry_wins_whatever_time_it_carries(ctest_t *test) {
    static picture_people_state kept;
    right_change_under_wrong_clocks();
    CHECK_EQ_U64(test, right_of("old@x.test"), 0);
    CHECK_EQ_U64(test, right_of("new@x.test"), 3);
    memcpy(&kept, picture_people_bench_state(), sizeof kept);
    right_change_under_wrong_clocks();
    CHECK(test, memcmp(&kept, picture_people_bench_state(), sizeof kept) == 0);
}

static void t_a_right_taken_away_under_any_clock_is_gone(ctest_t *test) {
    right_open(2, 1);
    picture_people_bench_time(500);
    picture_people_bench_approver(1, 0);
    CHECK_EQ_U64(test, right_of("ada@x.test"), 1);
    picture_people_bench_time(INT64_MIN);
    picture_people_bench_editor(1, 1);
    CHECK_EQ_U64(test, right_of("ada@x.test"), 0);
    picture_people_bench_editor(1, 2);
    picture_people_bench_removed(1);
    CHECK_EQ_U64(test, right_of("ada@x.test"), 0);
}

static void t_rights_that_arrive_before_the_person_are_kept(ctest_t *test) {
    picture_people_bench_open();
    picture_people_bench_approver(1, 1);
    CHECK_EQ_U64(test, right_of("ada@x.test"), 0);
    picture_people_bench_email(1, "ada@x.test");
    CHECK_EQ_U64(test, right_of("ada@x.test"), 0);
    picture_people_bench_added(1, "ada@x.test");
    CHECK_EQ_U64(test, right_of("ada@x.test"), 2);
}

static void right_add_numbered(uint32_t person) {
    char email[12] = "p000@x.test";
    email[1] = (char)('0' + person / 100 % 10);
    email[2] = (char)('0' + person / 10 % 10);
    email[3] = (char)('0' + person % 10);
    picture_people_bench_added(person, email);
}

static void t_the_65th_approver_is_refused_and_counted(ctest_t *test) {
    picture_people_bench_open();
    for (uint32_t person = 1; person <= 65; person++) {
        right_add_numbered(person);
        picture_people_bench_approver(person, 1);
    }
    CHECK_EQ_U64(test, right_of("p064@x.test"), 2);
    CHECK_EQ_U64(test, right_of("p065@x.test"), 0);
    CHECK_EQ_U64(test, picture_people_bench_book()->unapplied, 1);
    picture_people_bench_approver(1, 0);
    picture_people_bench_approver(65, 1);
    CHECK_EQ_U64(test, right_of("p065@x.test"), 2);
}

static void t_person_0_and_129_are_refused_and_128_is_taken(ctest_t *test) {
    picture_people_bench_open();
    picture_people_bench_added(0, "a@x.test");
    picture_people_bench_added(129, "a@x.test");
    picture_people_bench_editor(129, 2);
    picture_people_bench_removed(0);
    CHECK_EQ_U64(test, picture_people_bench_book()->unapplied, 4);
    right_add_numbered(128);
    picture_people_bench_editor(128, 2);
    CHECK_EQ_U64(test, right_of("p128@x.test"), 1);
}

static void t_bad_rights_facts_change_nothing_but_the_count(ctest_t *test) {
    right_open(0, 0);
    picture_people_bench_editor(1, 3);
    picture_people_bench_approver(1, 2);
    editorial_posting_approver_set approver = {.person = 1, .enabled = 1, .reserved = {0, 1, 0}};
    (void)picture_people_bench_fold(PICTURES_FOREIGN_EDITORIAL_POSTING_APPROVER_SET, &approver, sizeof approver);
    editorial_posting_editor_set editor = {.person = 1, .role = 2, .reserved = {1}};
    (void)picture_people_bench_fold(PICTURES_FOREIGN_EDITORIAL_POSTING_EDITOR_SET, &editor, sizeof editor);
    CHECK_EQ_U64(test, right_of("ada@x.test"), 0);
    CHECK_EQ_U64(test, picture_people_bench_book()->unapplied, 4);
}

static void t_an_email_of_65_bytes_is_refused(ctest_t *test) {
    char email[66];
    memset(email, 'a', 65);
    email[65] = '\0';
    picture_people_bench_open();
    picture_people_bench_added(1, email);
    picture_people_bench_email(1, email);
    CHECK_EQ_U64(test, picture_people_bench_book()->unapplied, 2);
    email[64] = '\0';
    picture_people_bench_added(1, email);
    picture_people_bench_editor(1, 2);
    CHECK_EQ_U64(test, right_of(email), 1);
}

static void t_the_sizes_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(picture_people_state), 9224);
    CHECK_EQ_U64(test, PICTURE_PEOPLE_PEOPLE, 128);
    CHECK_EQ_U64(test, PICTURE_PEOPLE_APPROVERS, 64);
    CHECK_EQ_U64(test, PICTURE_PEOPLE_EMAIL, 64);
}

CTEST_SUITE("picture_people_right",
            {"nobody_has_a_right_before_a_fact_gives_it", t_nobody_has_a_right_before_a_fact_gives_it},
            {"an_editor_brings_in_and_an_approver_gives_the_ok", t_an_editor_brings_in_and_an_approver_gives_the_ok},
            {"a_reader_has_no_right", t_a_reader_has_no_right},
            {"the_email_ignores_ascii_case_and_must_be_whole", t_the_email_ignores_ascii_case_and_must_be_whole},
            {"a_person_without_an_email_is_nobody", t_a_person_without_an_email_is_nobody},
            {"an_email_of_two_people_gives_nothing", t_an_email_of_two_people_gives_nothing},
            {"a_removed_person_loses_the_right_at_once", t_a_removed_person_loses_the_right_at_once},
            {"a_right_taken_back_between_two_looks_is_gone", t_a_right_taken_back_between_two_looks_is_gone},
            {"a_changed_email_moves_the_right_with_the_person", t_a_changed_email_moves_the_right_with_the_person},
            {"the_last_entry_wins_whatever_time_it_carries", t_the_last_entry_wins_whatever_time_it_carries},
            {"a_right_taken_away_under_any_clock_is_gone", t_a_right_taken_away_under_any_clock_is_gone},
            {"rights_that_arrive_before_the_person_are_kept", t_rights_that_arrive_before_the_person_are_kept},
            {"the_65th_approver_is_refused_and_counted", t_the_65th_approver_is_refused_and_counted},
            {"person_0_and_129_are_refused_and_128_is_taken", t_person_0_and_129_are_refused_and_128_is_taken},
            {"bad_rights_facts_change_nothing_but_the_count", t_bad_rights_facts_change_nothing_but_the_count},
            {"an_email_of_65_bytes_is_refused", t_an_email_of_65_bytes_is_refused},
            {"the_sizes_are_pinned", t_the_sizes_are_pinned})
