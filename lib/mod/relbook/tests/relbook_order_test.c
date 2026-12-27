#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "lib/ds/relguard/relguard.h"
#include "lib/mod/relbook/tests/relbook_story.h"

enum { ASKER = RELBOOK_STORY_ASKER, DAY = RELBOOK_STORY_DAY, NAME_BYTES = 8 };

static const char unknown_figure[] =
    "relplan 1\nstep shadow\nstep person\nstep share 10% wait 1d good errors=tea.cold\nstep all\nend\n";
static const char unknown_country[] = "relplan 1\nstep shadow\nstep person\nstep share colour=3\nend\n";
static const char no_person[] = "relplan 1\nstep shadow\nstep share 10%\nend\n";

static bool refused(const relbook_story *story, uint32_t reasons_of, uint32_t reason, uint32_t line) {
    release_ended ended;
    if (!relbook_bench_open() || !relbook_story_order(story) || relbook_bench_book()->count != 0u) return false;
    return relbook_bench_last(RELBOOK_BENCH_ENDED, &ended, sizeof ended) && ended.result == RELEASE_REFUSED &&
           ended.reasons_of == reasons_of && ended.reason == reason && ended.line == line &&
           relbook_bench_count(RELBOOK_BENCH_MOVED) + relbook_bench_count(RELBOOK_BENCH_FIGURES_WANTED) == 0u;
}

static void t_a_plan_that_does_not_fit_is_refused_with_its_line(ctest_t *test) {
    relbook_story story = relbook_story_of(1, no_person);
    CHECK(test, refused(&story, RELEASE_REASON_PLAN, RELPLAN_NO_PERSON, 3));
    story.plan = relbook_story_usual;
    story.declaration = "reldecl 1\nperson no all share it\nend\n";
    CHECK(test, refused(&story, RELEASE_REASON_PLAN, RELPLAN_NOT_FOR_ONE_PERSON, 3));
    story = relbook_story_of(1, relbook_story_copy);
    CHECK(test, refused(&story, RELEASE_REASON_PLAN, RELPLAN_NO_REASON, 3));
    story.plan = unknown_figure;
    CHECK(test, refused(&story, RELEASE_REASON_PLAN, RELPLAN_UNKNOWN_FIGURE, 4));
    story.plan = unknown_country;
    CHECK(test, refused(&story, RELEASE_REASON_OWN, RELEASE_UNKNOWN_PROPERTY, 4));
}

static void t_a_text_that_cannot_be_read_is_refused_with_its_line(ctest_t *test) {
    relbook_story story = relbook_story_of(1, "relplan 1\nstep shadow\nstep dance\nend\n");
    CHECK(test, refused(&story, RELEASE_REASON_PLAN, RELPLAN_UNKNOWN_WORD, 3));
    story.plan = relbook_story_usual;
    story.declaration = "reldecl 1\nnew tea.cold\nnew tea.cold\nend\n";
    CHECK(test, refused(&story, RELEASE_REASON_DECLARATION, RELDECL_TWICE, 3));
    story.declaration = "";
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_order(&story));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_REFUSED);
}

static void t_the_numbers_of_the_reasons_stay(ctest_t *test) {
    CHECK_EQ_U64(test, RELPLAN_CUT, 3);
    CHECK_EQ_U64(test, RELPLAN_NO_SHARE, 16);
    CHECK_EQ_U64(test, RELPLAN_NO_PERSON, 22);
    CHECK_EQ_U64(test, RELPLAN_UNKNOWN_FIGURE, 26);
    CHECK_EQ_U64(test, RELDECL_CUT, 3);
    CHECK_EQ_U64(test, RELDECL_TWICE, 16);
    CHECK_EQ_U64(test, RELDECL_NOT_A_NUMBER, 20);
}

static void t_the_words_of_the_guard_are_the_same(ctest_t *test) {
    static const uint8_t reasons[] = {RELEASE_BY_DIFFERENCE, RELEASE_BY_MISSING, RELEASE_BY_DEATH, RELEASE_BY_LATE,
                                      RELEASE_BY_SLOW, RELEASE_BY_WORSE, RELEASE_BY_SILENCE, RELEASE_BY_REQUEST};
    static const uint8_t guard[] = {RELGUARD_DIFFERENT, RELGUARD_MISSING, RELGUARD_DIED, RELGUARD_LATE,
                                    RELGUARD_SLOW, RELGUARD_WORSE, RELGUARD_SILENT, RELGUARD_ASKED};
    for (uint32_t index = 0; index < sizeof reasons; index++) CHECK_EQ_U64(test, reasons[index], guard[index]);
    CHECK_EQ_U64(test, RELEASE_JUDGED_TOO_FEW, RELGUARD_TOO_FEW + 1);
    CHECK_EQ_U64(test, RELEASE_JUDGED_NOT_WORSE, RELGUARD_NOT_WORSE + 1);
    CHECK_EQ_U64(test, RELEASE_JUDGED_WORSE, RELGUARD_GOT_WORSE + 1);
}

static void t_an_unchanged_system_releases_nothing(ctest_t *test) {
    relbook_story story = relbook_story_of(1, relbook_story_usual);
    story.after = story.before;
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_order(&story));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_NOTHING);
    CHECK_EQ_U64(test, relbook_bench_book()->count, 0);
    CHECK_EQ_U64(test, relbook_bench_book()->bar_count, 0);
}

static void t_a_number_is_never_used_twice(ctest_t *test) {
    relbook_story story = relbook_story_of(1, relbook_story_usual);
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_order(&story));
    CHECK(test, relbook_story_ready(1));
    CHECK(test, relbook_story_order(&story));
    CHECK(test, relbook_story_said(1, RELEASE_KNOWN, RELEASE_OLD_NUMBER));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_SHADOW);
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    story.approval = 900;
    CHECK(test, relbook_story_order(&story));
    CHECK(test, relbook_story_said(1, RELEASE_KNOWN, RELEASE_OLD_NUMBER));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_TAKEN_BACK);
    CHECK_EQ_U64(test, relbook_bench_book()->count, 0);
}

static void t_one_release_runs_for_a_system_and_eight_wait(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_begin(1, relbook_story_usual));
    for (uint64_t release = 2; release < 2u + RELBOOK_WAITING; release++) {
        relbook_story story = relbook_story_of(release, relbook_story_usual);
        CHECK(test, relbook_story_order(&story));
        CHECK_EQ_U64(test, relbook_bench_count(RELBOOK_BENCH_FIGURES_WANTED), 0);
        CHECK(test, relbook_story_answer(release, 0, 0));
        CHECK_EQ_U64(test, relbook_story_stage(release), RELEASE_NOT_BEGUN);
    }
    relbook_story one_more = relbook_story_of(10, relbook_story_usual);
    CHECK(test, relbook_story_order(&one_more));
    CHECK_EQ_U64(test, relbook_story_result(10), RELEASE_REFUSED);
    CHECK_EQ_U64(test, relbook_story_reason(10), RELEASE_BOOK_FULL);
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK_EQ_U64(test, relbook_story_row(2)->asked, RELBOOK_ASKED_READY);
    CHECK(test, relbook_story_ready(2));
    CHECK_EQ_U64(test, relbook_story_stage(2), RELEASE_SHADOW);
    CHECK_EQ_U64(test, relbook_story_stage(3), RELEASE_NOT_BEGUN);
    CHECK_EQ_U64(test, relbook_bench_book()->count, RELBOOK_WAITING);
}

static relbook_story order_of_part(uint64_t release, char name[NAME_BYTES]) {
    relbook_story story = relbook_story_of(release, relbook_story_usual);
    (void)snprintf(name, NAME_BYTES, "part%u", (unsigned)(release % 100u));
    story.system = name;
    return story;
}

static bool begin_parts(uint32_t count) {
    for (uint32_t release = 1; release <= count; release++) {
        char name[NAME_BYTES];
        relbook_story story = order_of_part(release, name);
        if (!relbook_story_order(&story) || !relbook_story_ready(release)) return false;
    }
    return true;
}

static void t_twenty_four_releases_are_open_at_most(ctest_t *test) {
    char name[NAME_BYTES];
    relbook_story story = order_of_part(RELBOOK_OPEN + 1, name);
    CHECK(test, relbook_bench_open());
    CHECK(test, begin_parts(RELBOOK_OPEN));
    CHECK_EQ_U64(test, relbook_bench_book()->count, RELBOOK_OPEN);
    CHECK(test, relbook_story_order(&story));
    CHECK_EQ_U64(test, relbook_story_reason(RELBOOK_OPEN + 1), RELEASE_BOOK_FULL);
    CHECK(test, relbook_story_stop(3, RELEASE_STOP));
    story = order_of_part(RELBOOK_OPEN + 2, name);
    CHECK(test, relbook_story_order(&story));
    CHECK(test, relbook_story_ready(RELBOOK_OPEN + 2));
    CHECK(test, relbook_bench_refolds());
}

static bool find_systems(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        char name[NAME_BYTES];
        (void)snprintf(name, sizeof name, "part%u", (unsigned)(index % 100u));
        if (!relbook_story_runs(RELBOOK_STORY_PROJECT, name, 90, 0)) return false;
    }
    return true;
}

static void t_one_system_too_many_is_refused_until_a_place_is_free(ctest_t *test) {
    relbook_story first = relbook_story_of(1, relbook_story_usual);
    relbook_story second = relbook_story_of(2, relbook_story_usual);
    relbook_story third = relbook_story_of(3, relbook_story_usual);
    first.system = "door";
    CHECK(test, relbook_bench_open());
    CHECK(test, find_systems(RELBOOK_SYSTEMS - 1));
    CHECK(test, relbook_story_order(&first));
    CHECK(test, relbook_story_order(&second));
    CHECK_EQ_U64(test, relbook_story_reason(2), RELEASE_SYSTEMS_FULL);
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK(test, relbook_story_order(&third));
    CHECK(test, relbook_story_ready(3));
    CHECK_EQ_U64(test, relbook_story_stage(3), RELEASE_SHADOW);
    CHECK(test, relbook_bench_refolds());
}

static void both_freezes_end(ctest_t *test) {
    CHECK(test, relbook_story_freeze(0, RELEASE_FROZEN_BY_PERSON, 7));
    CHECK_EQ_U64(test, relbook_story_row(1)->asked, RELBOOK_NOT_ASKED);
    CHECK(test, relbook_story_freeze(0, RELEASE_FROZEN_BY_TEST, 0));
    CHECK(test, relbook_story_ready(1));
    CHECK(test, relbook_story_ready(2));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_ONE_PERSON);
    CHECK_EQ_U64(test, relbook_story_stage(2), RELEASE_SHADOW);
}

static void t_a_freeze_holds_back_new_steps_and_new_orders(ctest_t *test) {
    relbook_story other = relbook_story_of(2, relbook_story_usual);
    other.system = "door";
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_begin(1, relbook_story_usual));
    CHECK(test, relbook_story_found(1, ASKER));
    CHECK(test, relbook_story_freeze(1, RELEASE_FROZEN_BY_PERSON, 0));
    CHECK_EQ_U64(test, relbook_bench_book()->frozen, 0);
    CHECK(test, relbook_story_freeze(1, RELEASE_FROZEN_BY_PERSON, 7));
    CHECK(test, relbook_story_freeze(1, RELEASE_FROZEN_BY_TEST, 0));
    CHECK(test, relbook_story_answer(1, 200, 0));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_SHADOW);
    CHECK(test, relbook_story_order(&other));
    CHECK_EQ_U64(test, relbook_story_row(2)->asked, RELBOOK_NOT_ASKED);
    both_freezes_end(test);
}

static void t_a_freeze_stops_nothing_that_runs(ctest_t *test) {
    CHECK(test, relbook_bench_open());
    CHECK(test, relbook_story_live_for_one(1, relbook_story_usual));
    CHECK(test, relbook_story_freeze(1, RELEASE_FROZEN_BY_FACTORY, 0));
    CHECK(test, relbook_story_has("till", ASKER, 0));
    CHECK(test, relbook_story_yes(1, 3, 50, RELEASE_QUESTION));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_ONE_PERSON);
    CHECK(test, relbook_story_freeze(0, RELEASE_FROZEN_BY_FACTORY, 0));
    CHECK(test, relbook_story_ready(1));
    CHECK_EQ_U64(test, relbook_story_stage(1), RELEASE_A_SHARE);
    CHECK(test, relbook_story_freeze(1, RELEASE_FROZEN_BY_FACTORY, 0));
    CHECK(test, relbook_story_stop(1, RELEASE_STOP));
    CHECK_EQ_U64(test, relbook_story_result(1), RELEASE_TAKEN_BACK);
}

CTEST_SUITE("relbook_order",
            {"a_plan_that_does_not_fit_is_refused_with_its_line", t_a_plan_that_does_not_fit_is_refused_with_its_line},
            {"a_text_that_cannot_be_read_is_refused_with_its_line", t_a_text_that_cannot_be_read_is_refused_with_its_line},
            {"the_numbers_of_the_reasons_stay", t_the_numbers_of_the_reasons_stay},
            {"the_words_of_the_guard_are_the_same", t_the_words_of_the_guard_are_the_same},
            {"an_unchanged_system_releases_nothing", t_an_unchanged_system_releases_nothing},
            {"a_number_is_never_used_twice", t_a_number_is_never_used_twice},
            {"one_release_runs_for_a_system_and_eight_wait", t_one_release_runs_for_a_system_and_eight_wait},
            {"twenty_four_releases_are_open_at_most", t_twenty_four_releases_are_open_at_most},
            {"one_system_too_many_is_refused_until_a_place_is_free", t_one_system_too_many_is_refused_until_a_place_is_free},
            {"a_freeze_holds_back_new_steps_and_new_orders", t_a_freeze_holds_back_new_steps_and_new_orders},
            {"a_freeze_stops_nothing_that_runs", t_a_freeze_stops_nothing_that_runs})
