#include <stdbool.h>
#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/mod/explore/catalog/explore_read.h"
#include "lib/mod/explore/catalog/tests/explore_kit.h"

enum {
    TARGET = 0,
    TALLY = 1,
    JUDGED = 2,
    FOUND = 3,
    CHECKED = 4,
    OPENED = 5,
    SEEN = 6,
    CLOSED = 7,
    CHANGED = 8,
    PAUSED = 9,
    TOLD = 11,
    AGAIN = 12,
    NAMED = 13,
    SAID = 14,
    TOLD_SCREENS = 18,
    NOT_CHECKED = 19,
    SAID_RIGHT = 20,
    CLOSED_BY_PERSON = 21
};

static void expect_all(ctest_t *test, size_t line, const char *const *changes, bool sound) {
    CHECK(test, explore_kit_is_sound_with(explore_kit_good[line], ""));
    for (; *changes != NULL; changes++) {
        const char *wrong = explore_kit_is_sound_with(explore_kit_good[line], *changes) == sound ? "" : *changes;
        CHECK_EQ_STR(test, wrong, "");
    }
}

static void t_what_can_never_be_missing_is_not_missing(ctest_t *test) {
    static const char *const cause[] = {"cause=0", NULL};
    static const char *const part[] = {"rule_part=0", NULL};
    static const char *const app[] = {"app_digest=0", NULL};
    static const char *const list[] = {"list_digest=0", NULL};
    expect_all(test, FOUND, cause, false);
    expect_all(test, OPENED, cause, false);
    expect_all(test, SEEN, cause, false);
    expect_all(test, CLOSED, cause, false);
    expect_all(test, AGAIN, cause, false);
    expect_all(test, FOUND, part, false);
    expect_all(test, OPENED, part, false);
    expect_all(test, CHANGED, part, false);
    expect_all(test, NAMED, part, false);
    expect_all(test, SAID, part, false);
    expect_all(test, TARGET, app, false);
    expect_all(test, FOUND, app, false);
    expect_all(test, FOUND, list, false);
    expect_all(test, OPENED, list, false);
}

static void t_no_age_of_a_target_is_above_its_version(ctest_t *test) {
    static const char *const refused[] = {"app_first=4", "screens_first=4", "screens_first=0", "screens_digest=0", NULL};
    static const char *const sound[] = {"app_first=3", "screens_first=3", "app_first=0", "screens_first=0 screens_digest=0", NULL};
    expect_all(test, TARGET, refused, false);
    expect_all(test, TARGET, sound, true);
}

static void t_dull_pieces_are_all_pieces_when_nothing_is_new(ctest_t *test) {
    static const char *const refused[] = {"dull_pieces=60", "dull_pieces=59", "fresh=0", "dull_pieces=60 fresh=0", "pieces=0 dull_pieces=0", NULL};
    static const char *const sound[] = {"dull_pieces=59 fresh=0", "dull_pieces=58", "pieces=0 dull_pieces=0 fresh=0", NULL};
    expect_all(test, TALLY, refused, false);
    expect_all(test, TALLY, sound, true);
}

static void t_a_rule_has_times_exactly_when_it_looked(ctest_t *test) {
    static const char *const refused[] = {
        "40 judged count=2 | 71.3.4.1.999, 55.0.1.1.0", "40 judged count=2 | 71.3.4.1.999, 55.0.1.2.1", "40 judged count=1 | 55.0.1.3.1",
        "40 judged count=1 | 55.0.1.4.1",               "40 judged count=2 | 71.3.4.1.999, 0.0.1.1.5", NULL
    };
    CHECK(test, explore_kit_is_sound_with(explore_kit_good[JUDGED], ""));
    CHECK(test, explore_kit_is_sound_with("40 judged count=3 | 55.0.1.1.4294967295, 56.0.1.2.0, 57.0.1.3.0", ""));
    for (const char *const *line = refused; *line != NULL; line++) CHECK(test, !explore_kit_is_sound_with(*line, ""));
}

static void t_the_rows_of_judged_agree_with_its_count(ctest_t *test) {
    static const explore_judged_row rows[] = {{.rule_part = 71, .times = 5, .rule_family = 1, .state = 1},
                                              {.rule_part = 55, .rule_family = 1, .state = 2}};
    static const explore_judged judged = {.version = 1, .target = 1, .hour = 1, .count = 2, .node = 1};
    static const explore_judged empty = {.version = 1, .target = 1, .hour = 1, .node = 1};
    ev_bytes given = {.bytes = (const unsigned char *)rows, .len = sizeof rows};
    CHECK(test, explore_judged_sound(&judged, given));
    CHECK(test, !explore_judged_sound(&empty, (ev_bytes){.bytes = given.bytes, .len = 0}));
    given.len = sizeof rows - 1;
    CHECK(test, !explore_judged_sound(&judged, given));
    given.len = sizeof rows + 1;
    CHECK(test, !explore_judged_sound(&judged, given));
}

static void t_a_find_names_all_that_a_new_run_needs(ctest_t *test) {
    static const char *const refused[] = {"way=4", "generator=0", "way=6 generator=0", "screens_digest=0", "way=6 screens_digest=0", NULL};
    static const char *const sound[] = {"way=4 old_digest=d:A1", "way=7 generator=0 screens_digest=0", "way=8 generator=0", NULL};
    expect_all(test, FOUND, refused, false);
    expect_all(test, FOUND, sound, true);
}

static void t_a_recheck_has_a_list_exactly_when_all_runs_were_made(ctest_t *test) {
    static const char *const refused[] = {"cause=0", "list_digest=0", "list_bytes=0", "steps=0", "runs=0 came_back=0", "came_back=4", "end=2", NULL};
    static const char *const sound[] = {"came_back=0", "came_back=2", "finished=0", NULL};
    static const char *const not_ended[] = {"cause=1", "list_digest=d:x", "list_bytes=1", "steps=1", "runs=1", "came_back=1", "finished=1",
                                            "end=1", NULL};
    static const char *const other_ends[] = {"end=3", "end=4", "processor_ms=5", NULL};
    expect_all(test, CHECKED, refused, false);
    expect_all(test, CHECKED, sound, true);
    expect_all(test, NOT_CHECKED, not_ended, false);
    expect_all(test, NOT_CHECKED, other_ends, true);
}

static void t_a_case_is_about_the_product_exactly_when_it_came_back_every_time(ctest_t *test) {
    static const char *const refused[] = {"came_back=4", "came_back=4 about=2", "came_back=0", "came_back=1", "came_back=2", "about=2", NULL};
    static const char *const sound[] = {"came_back=0 about=2", "came_back=2 about=2", "runs=1 came_back=1", NULL};
    expect_all(test, OPENED, refused, false);
    expect_all(test, OPENED, sound, true);
}

static void t_a_closing_has_a_piece_of_work_or_a_word_and_never_both(ctest_t *test) {
    static const char *const refused[] = {"said=150", "item.seq=0", "item.cluster=0", "item.epoch=0", "item.seq=0 item.cluster=0 item.epoch=0", NULL};
    static const char *const by_person[] = {"said=0", "item.seq=1", "item.seq=1 item.cluster=1 item.epoch=1", NULL};
    expect_all(test, CLOSED, refused, false);
    expect_all(test, CLOSED_BY_PERSON, by_person, false);
}

static void t_a_closing_says_how_long_its_cause_rests(ctest_t *test) {
    static const char *const refused[] = {
        "how=1 quiet=1", "how=1 quiet=2", "how=2 good_version=0", "how=2 good_version=0 quiet=1", "how=3 good_version=0",
        "how=4 good_version=0", "how=4 good_version=0 quiet=2", "how=5 good_version=0 person=0 quiet=1", NULL
    };
    static const char *const sound[] = {
        "how=1", "how=2 good_version=0 quiet=2", "how=3 good_version=0 quiet=2", "how=4 good_version=0 quiet=1",
        "how=5 good_version=0 person=0", "how=6 good_version=0 quiet=2", "how=6 good_version=0 quiet=1 person=0", NULL
    };
    expect_all(test, CLOSED, refused, false);
    expect_all(test, CLOSED, sound, true);
}

static void t_a_closing_names_the_person_who_decided_it(ctest_t *test) {
    static const char *const refused[] = {
        "how=2 good_version=0 quiet=2 person=0", "how=3 good_version=0 quiet=2 person=0", "how=4 good_version=0 quiet=1 person=0",
        "how=5 good_version=0", "how=2 quiet=2", "how=6", NULL
    };
    static const char *const ages[] = {"app_first=4", "screens_first=4", NULL};
    static const char *const sound[] = {"person=0", "good_version=0", "app_first=0", "screens_first=0", "screens_first=3", NULL};
    expect_all(test, CLOSED, refused, false);
    expect_all(test, CLOSED, ages, false);
    expect_all(test, CLOSED, sound, true);
}

static void t_a_rule_of_an_app_names_its_target(ctest_t *test) {
    static const char *const refused[] = {"target=0", "rule_family=1", "rule_family=5", NULL};
    static const char *const sound[] = {"target=0 rule_family=1", "target=0 rule_family=5", "rule_number=0", NULL};
    static const char *const said[] = {"rule_family=4", "target=1", "rule_family=0", NULL};
    expect_all(test, CHANGED, refused, false);
    expect_all(test, CHANGED, sound, true);
    expect_all(test, NAMED, refused, false);
    expect_all(test, NAMED, sound, true);
    expect_all(test, SAID, said, false);
    CHECK(test, explore_kit_is_sound_with(explore_kit_good[SAID], "rule_family=4 target=1"));
}

static void t_a_changed_rule_says_what_is_behind_it(ctest_t *test) {
    static const char *const refused[] = {
        "state=1", "why=2", "why=3", "find=5", "said=5", "person=5", "said=5 person=5", "why=3 said=5", "why=3 person=5",
        "why=3 said=5 person=5 find=5", "why=2 find=5 said=5 person=5", NULL
    };
    static const char *const sound[] = {"why=2 find=5", "why=3 said=5 person=5", "why=4", "why=4 find=5 said=5", NULL};
    expect_all(test, CHANGED, refused, false);
    expect_all(test, CHANGED, sound, true);
}

static void t_a_pause_says_what_is_behind_it(ctest_t *test) {
    static const char *const refused[] = {"case_number=0", "why=1", "why=3", "why=4", "said=5", "person=5", "said=5 person=5", "why=3 case_number=0", NULL};
    static const char *const sound[] = {"why=1 case_number=0", "why=1 case_number=0 said=5 person=5", "why=3 case_number=0 said=5 person=5",
                                        "why=4 case_number=0", NULL};
    expect_all(test, PAUSED, refused, false);
    expect_all(test, PAUSED, sound, true);
}

static void t_a_word_about_a_program_names_all_of_it(ctest_t *test) {
    static const char *const refused[] = {"project=0", "kind=0", "name_bytes=0", "app_digest=0", "screens_digest=d:J1", "source=0",
                                          "source_system=0", "what=6", NULL};
    static const char *const sound[] = {"source=0 source_system=0", "has_screen=0", "good_version=0", "what=1", "what=5", NULL};
    static const char *const screens[] = {"project=1", "kind=1", "name_bytes=4", "app_digest=d:A1", "screens_digest=0", "what=1", "source=5", NULL};
    expect_all(test, TOLD, refused, false);
    expect_all(test, TOLD, sound, true);
    expect_all(test, TOLD_SCREENS, screens, false);
    CHECK(test, explore_kit_is_sound_with(explore_kit_good[TOLD_SCREENS], "source=5 source_system=1"));
}

static void t_a_reason_without_a_seal_is_refused(ctest_t *test) {
    static const char *const refused[] = {"reason_seal=0", "reason_digest=0", "reason_bytes=0", "reason_digest=0 reason_bytes=0",
                                          "reason_seal=0 reason_bytes=0", NULL};
    static const char *const sound[] = {"reason_seal=0 reason_digest=0 reason_bytes=0", "reason_seal=9", NULL};
    expect_all(test, SAID, refused, false);
    expect_all(test, SAID, sound, true);
}

static void t_right_as_it_is_needs_a_case_and_a_reason_and_names_no_rule(ctest_t *test) {
    static const char *const refused[] = {"case_number=0", "reason_seal=0 reason_digest=0 reason_bytes=0", "rule_part=56", "rule_number=3",
                                          "rule_family=1", NULL};
    static const char *const others[] = {"say=1", "say=4", NULL};
    static const char *const sound[] = {"say=1 case_number=0", "say=3", "case_number=0", NULL};
    expect_all(test, SAID_RIGHT, refused, false);
    expect_all(test, SAID, others, false);
    expect_all(test, SAID, sound, true);
}

CTEST_SUITE("explore_read",
            {"what_can_never_be_missing_is_not_missing", t_what_can_never_be_missing_is_not_missing},
            {"no_age_of_a_target_is_above_its_version", t_no_age_of_a_target_is_above_its_version},
            {"dull_pieces_are_all_pieces_when_nothing_is_new", t_dull_pieces_are_all_pieces_when_nothing_is_new},
            {"a_rule_has_times_exactly_when_it_looked", t_a_rule_has_times_exactly_when_it_looked},
            {"the_rows_of_judged_agree_with_its_count", t_the_rows_of_judged_agree_with_its_count},
            {"a_find_names_all_that_a_new_run_needs", t_a_find_names_all_that_a_new_run_needs},
            {"a_recheck_has_a_list_exactly_when_all_runs_were_made", t_a_recheck_has_a_list_exactly_when_all_runs_were_made},
            {"a_case_is_about_the_product_exactly_when_it_came_back_every_time",
             t_a_case_is_about_the_product_exactly_when_it_came_back_every_time},
            {"a_closing_has_a_piece_of_work_or_a_word_and_never_both", t_a_closing_has_a_piece_of_work_or_a_word_and_never_both},
            {"a_closing_says_how_long_its_cause_rests", t_a_closing_says_how_long_its_cause_rests},
            {"a_closing_names_the_person_who_decided_it", t_a_closing_names_the_person_who_decided_it},
            {"a_rule_of_an_app_names_its_target", t_a_rule_of_an_app_names_its_target},
            {"a_changed_rule_says_what_is_behind_it", t_a_changed_rule_says_what_is_behind_it},
            {"a_pause_says_what_is_behind_it", t_a_pause_says_what_is_behind_it},
            {"a_word_about_a_program_names_all_of_it", t_a_word_about_a_program_names_all_of_it},
            {"a_reason_without_a_seal_is_refused", t_a_reason_without_a_seal_is_refused},
            {"right_as_it_is_needs_a_case_and_a_reason_and_names_no_rule", t_right_as_it_is_needs_a_case_and_a_reason_and_names_no_rule})
