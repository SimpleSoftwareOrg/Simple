#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/project/catalog/tests/project_bench.h"

static project_bench_log story;
static project_book book;

static const project_bench_facts first = {1, 1, "Clock", "someone/clock", PROJECT_OPEN, 1};
static const project_bench_facts second = {2, 1, "Kettle", "someone/kettle", PROJECT_OPEN, 2};

static void begin(ctest_t *test) {
    memset(&story, 0, sizeof story);
    memset(&book, 0, sizeof book);
    CHECK(test, project_bench_set(&story, &first));
    CHECK(test, project_bench_set(&story, &second));
    project_bench_fold(&book, &story, 0);
    CHECK_EQ_U64(test, book.count, 2);
}

static void take(ctest_t *test, project_bench_facts facts) {
    uint32_t place = story.count;
    CHECK_EQ_I64(test, project_bench_ask(&book, &facts), PROJECT_TAKEN);
    CHECK(test, project_bench_set(&story, &facts));
    project_bench_fold(&book, &story, place);
}

static void refuse(ctest_t *test, project_bench_facts facts, project_answer why) {
    static project_book before;
    uint32_t place = story.count;
    before = book;
    before.refused++;
    CHECK_EQ_I64(test, project_bench_ask(&book, &facts), why);
    CHECK(test, project_bench_set(&story, &facts));
    project_bench_fold(&book, &story, place);
    CHECK(test, memcmp(&before, &book, sizeof book) == 0);
}

static void t_a_project_is_found_by_number_and_by_name(ctest_t *test) {
    const project_row *row;
    begin(test);
    row = project_find(&book, 2);
    CHECK(test, row != NULL && row == project_named(&book, core_str_from_cstr("KETTLE")));
    if (row == NULL) return;
    CHECK(test, core_str_eq(project_texts_of(row).name, core_str_from_cstr("Kettle")));
    CHECK(test, core_str_eq(project_texts_of(row).repository, core_str_from_cstr("someone/kettle")));
    CHECK(test, core_str_eq(project_texts_of(row).branch, core_str_from_cstr("main")));
    CHECK(test, core_str_eq(project_texts_of(row).label, core_str_from_cstr("factory")));
    CHECK_EQ_U64(test, row->facts.digest[PROJECT_DIGEST_BYTES - 1], 2);
    CHECK_EQ_U64(test, row->seq, 102);
    CHECK_EQ_I64(test, row->time_us, 2000000);
}

static void t_an_unknown_number_and_a_part_of_a_name_find_nothing(ctest_t *test) {
    begin(test);
    CHECK(test, project_find(&book, 3) == NULL);
    CHECK(test, project_find(&book, 0) == NULL);
    CHECK(test, project_named(&book, core_str_from_cstr("Kett")) == NULL);
    CHECK(test, project_named(&book, core_str_from_cstr("Kettles")) == NULL);
}

static void t_a_used_number_with_another_repository_is_refused(ctest_t *test) {
    begin(test);
    refuse(test, (project_bench_facts){1, 2, "Clock", "someone/watch", PROJECT_OPEN, 1}, PROJECT_OTHER_REPOSITORY);
    refuse(test, (project_bench_facts){1, 2, "Clock", "someone/clocks", PROJECT_OPEN, 1}, PROJECT_OTHER_REPOSITORY);
    take(test, (project_bench_facts){1, 2, "Clock", "Someone/Clock", PROJECT_OPEN, 1});
}

static void t_a_repository_has_one_number_also_when_it_is_closed(ctest_t *test) {
    begin(test);
    refuse(test, (project_bench_facts){3, 1, "Pot", "SOMEONE/kettle", PROJECT_OPEN, 1}, PROJECT_REPOSITORY_IN_USE);
    take(test, (project_bench_facts){2, 2, "Kettle", "someone/kettle", PROJECT_CLOSED, 2});
    refuse(test, (project_bench_facts){3, 1, "Pot", "someone/kettle", PROJECT_OPEN, 1}, PROJECT_REPOSITORY_IN_USE);
    refuse(test, (project_bench_facts){2, 3, "Kettle", "someone/urn", PROJECT_OPEN, 2}, PROJECT_OTHER_REPOSITORY);
    take(test, (project_bench_facts){2, 3, "Kettle", "someone/kettle", PROJECT_OPEN, 2});
}

static void t_the_name_of_a_closed_project_is_free(ctest_t *test) {
    begin(test);
    refuse(test, (project_bench_facts){3, 1, "clock", "someone/pot", PROJECT_OPEN, 1}, PROJECT_NAME_IN_USE);
    take(test, (project_bench_facts){1, 2, "Clock", "someone/clock", PROJECT_CLOSED, 1});
    CHECK(test, project_named(&book, core_str_from_cstr("Clock")) == NULL);
    take(test, (project_bench_facts){3, 1, "clock", "someone/pot", PROJECT_OPEN, 1});
    refuse(test, (project_bench_facts){1, 3, "Clock", "someone/clock", PROJECT_OPEN, 1}, PROJECT_NAME_IN_USE);
    take(test, (project_bench_facts){1, 3, "Clock", "someone/clock", PROJECT_CLOSED, 4});
}

static void t_only_the_next_version_is_taken(ctest_t *test) {
    begin(test);
    refuse(test, (project_bench_facts){1, 1, "Clock", "someone/clock", PROJECT_OPEN, 9}, PROJECT_OUT_OF_DATE);
    refuse(test, (project_bench_facts){1, 3, "Clock", "someone/clock", PROJECT_OPEN, 9}, PROJECT_OUT_OF_DATE);
    refuse(test, (project_bench_facts){3, 2, "Pot", "someone/pot", PROJECT_OPEN, 9}, PROJECT_OUT_OF_DATE);
    take(test, (project_bench_facts){1, 2, "Clock", "someone/clock", PROJECT_OPEN, 9});
    CHECK_EQ_U64(test, project_find(&book, 1)->facts.digest[0], 9);
    CHECK_EQ_U64(test, book.count, 2);
}

static void t_a_full_book_takes_changes_and_no_new_project(ctest_t *test) {
    static char repository[] = "someone/project-aa";
    begin(test);
    for (uint32_t number = 3; number <= PROJECT_MOST; number++) {
        repository[sizeof repository - 2u] = "abcdefghijklmnopqrstuvwxyz0123456789"[number];
        story.count = 0;
        take(test, (project_bench_facts){number, 1, repository, repository, PROJECT_OPEN, 1});
    }
    story.count = 0;
    refuse(test, (project_bench_facts){PROJECT_MOST + 1, 1, "Pot", "someone/pot", PROJECT_OPEN, 1}, PROJECT_NO_ROOM);
    take(test, (project_bench_facts){PROJECT_MOST, 2, repository, repository, PROJECT_CLOSED, 1});
}

static void t_a_set_that_is_not_whole_is_refused(ctest_t *test) {
    const unsigned char text[] = "abcdefgh";
    project_set event = {.project = 1, .version = 1, .name_bytes = 1, .repository_bytes = 3, .branch_bytes = 2,
                         .label_bytes = 2, .state = PROJECT_OPEN};
    memset(&book, 0, sizeof book);
    CHECK_EQ_I64(test, project_may_set(&book, &event, (ev_bytes){.bytes = text, .len = 8}), PROJECT_TAKEN);
    CHECK_EQ_I64(test, project_may_set(&book, &event, (ev_bytes){.bytes = text, .len = 7}), PROJECT_NOT_WHOLE);
    event.project = 0;
    CHECK_EQ_I64(test, project_may_set(&book, &event, (ev_bytes){.bytes = text, .len = 8}), PROJECT_NOT_WHOLE);
    event.project = 1;
    event.name_bytes = PROJECT_NAME_MOST + 1;
    CHECK_EQ_I64(test, project_may_set(&book, &event, (ev_bytes){.bytes = text, .len = 1024}), PROJECT_NOT_WHOLE);
}

CTEST_SUITE("project_set",
            {"a_project_is_found_by_number_and_by_name", t_a_project_is_found_by_number_and_by_name},
            {"an_unknown_number_and_a_part_of_a_name_find_nothing", t_an_unknown_number_and_a_part_of_a_name_find_nothing},
            {"a_used_number_with_another_repository_is_refused", t_a_used_number_with_another_repository_is_refused},
            {"a_repository_has_one_number_also_when_it_is_closed", t_a_repository_has_one_number_also_when_it_is_closed},
            {"the_name_of_a_closed_project_is_free", t_the_name_of_a_closed_project_is_free},
            {"only_the_next_version_is_taken", t_only_the_next_version_is_taken},
            {"a_full_book_takes_changes_and_no_new_project", t_a_full_book_takes_changes_and_no_new_project},
            {"a_set_that_is_not_whole_is_refused", t_a_set_that_is_not_whole_is_refused})
