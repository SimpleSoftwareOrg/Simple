#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/sim/appjudge/src/appjudge_internal.h"

enum { MOST_TOUCHES = 3, VISITOR = APPJUDGE_BY_VISITOR, OTHER = APPJUDGE_BY_OTHER };

typedef struct pair_case {
    uint32_t origins[MOST_TOUCHES];
    uint32_t visitors;
    bool changed;
    bool moved;
    bool lost;
} pair_case;

static uint64_t near_state;
static uint64_t far_state;
static appjudge judge;

static const ev_fold folds[] = {{.kind = EV_SCOPE_KINDS, .entry = &clock_tick_entry}};
static const ev_selector near_parts[] = {
    {.name = "pair.near", .bytes = sizeof near_state, .folds = folds, .fold_count = 1}};
static const ev_selector far_parts[] = {
    {.name = "pair.far", .bytes = sizeof far_state, .folds = folds, .fold_count = 1}};
static const ev_module near_module = {.name = "pair.near", .selectors = near_parts, .selector_count = 1};
static const ev_module far_module = {.name = "pair.far", .selectors = far_parts, .selector_count = 1};
static const ev_instance near_instance = {.module = &near_module, .state = &near_state};
static const ev_instance far_instance = {.module = &far_module, .state = &far_state};
static const ev_subsystem near_subsystem = {.name = "near", .instances = &near_instance, .instance_count = 1};
static const ev_system near_system = {.name = "near", .subsystems = &near_subsystem, .subsystem_count = 1};
static const ev_system far_system = {.name = "far", .shared = &far_instance, .shared_count = 1};
static const ev_system *const systems[] = {&near_system, &far_system};
static const ev_application application = {.name = "pair", .systems = systems, .system_count = 2};

static bool opened(const appjudge_unseen *unseen) {
    const appjudge_config config = {.application = &application, .unseen = unseen, .unseen_count = unseen != NULL};
    near_state = 0;
    far_state = 0;
    if (!appjudge_init(&judge, &config)) return false;
    appjudge_states_note(&judge);
    return true;
}

static void touch(uint16_t system, uint32_t origin) {
    judge.origin = origin;
    appjudge_states_touch(&judge, system, &clock_tick_entry);
}

static const char *moved(void) {
    judge.note = (appjudge_note){0};
    appjudge_states_look(&judge);
    return judge.note.why;
}

static const pair_case cases[] = {
    {{0}, 1, false, false, false},
    {{0}, 1, true, false, true},
    {{VISITOR}, 1, true, true, false},
    {{VISITOR, VISITOR}, 1, false, false, false},
    {{VISITOR, VISITOR}, 2, false, true, false},
    {{VISITOR, OTHER}, 1, false, true, false},
    {{OTHER, VISITOR}, 1, false, true, false},
    {{OTHER}, 1, true, true, false},
    {{OTHER}, 1, false, false, false},
    {{OTHER}, 2, false, false, false},
    {{OTHER, OTHER}, 0, false, true, false},
};

static void t_a_part_has_moved_when_a_record_may_have_changed_it(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const pair_case *given = &cases[index];
        CHECK(test, opened(NULL));
        judge.visitors = given->visitors;
        for (uint32_t turn = 0; turn < MOST_TOUCHES; turn++) {
            if (given->origins[turn] != 0) touch(0, given->origins[turn]);
        }
        near_state += given->changed;
        CHECK_EQ_I64(test, moved() != NULL, given->moved);
        CHECK_EQ_I64(test, judge.note.lost.what != NULL, given->lost);
    }
}

static void t_a_record_touches_only_its_own_system(ctest_t *test) {
    CHECK(test, opened(NULL));
    touch(1, OTHER);
    touch(1, OTHER);
    CHECK_EQ_STR(test, moved(), "pair.far");
    CHECK(test, opened(NULL));
    touch(0, OTHER);
    far_state++;
    CHECK(test, moved() == NULL);
    CHECK_EQ_STR(test, judge.note.lost.what, "pair.far");
    CHECK_EQ_U64(test, judge.note.lost.system, 1);
    near_state++;
    CHECK_EQ_STR(test, moved(), "pair.near");
    CHECK_EQ_STR(test, judge.note.lost.what, "pair.far");
}

static void t_a_record_of_no_known_kind_may_have_changed_all(ctest_t *test) {
    CHECK(test, opened(NULL));
    judge.origin = OTHER;
    appjudge_states_touch(&judge, 1, NULL);
    far_state++;
    CHECK_EQ_STR(test, moved(), "pair.far");
    CHECK(test, judge.note.lost.what == NULL);
}

static void t_the_first_reason_stays(ctest_t *test) {
    CHECK(test, opened(NULL));
    touch(1, OTHER);
    far_state++;
    CHECK_EQ_STR(test, moved(), "pair.far");
    appjudge_states_note(&judge);
    touch(0, OTHER);
    near_state++;
    appjudge_states_look(&judge);
    CHECK_EQ_STR(test, judge.note.why, "pair.far");
}

static void t_the_first_loss_stays(ctest_t *test) {
    CHECK(test, opened(NULL));
    near_state++;
    appjudge_states_look(&judge);
    CHECK_EQ_STR(test, judge.note.lost.what, "pair.near");
    far_state++;
    appjudge_states_look(&judge);
    CHECK_EQ_STR(test, judge.note.lost.what, "pair.near");
}

static void t_reasons_are_counted_by_their_words(ctest_t *test) {
    static const char again[] = "pair.near";
    static char many[APPJUDGE_REASONS + 1][3];
    CHECK(test, opened(NULL));
    appjudge_pass_over(&judge, APPJUDGE_OTHER_AFTER_RESTART, near_parts[0].name);
    appjudge_pass_over(&judge, APPJUDGE_OTHER_AFTER_RESTART, "call");
    appjudge_pass_over(&judge, APPJUDGE_OTHER_AFTER_RESTART, again);
    appjudge_pass_over(&judge, APPJUDGE_GROWS, NULL);
    CHECK_EQ_STR(test, appjudge_reason_at(&judge, 0)->why, "pair.near");
    CHECK_EQ_U64(test, appjudge_reason_at(&judge, 0)->count, 2);
    CHECK_EQ_U64(test, appjudge_reason_at(&judge, 1)->count, 1);
    CHECK(test, appjudge_reason_at(&judge, 2) == NULL);
    for (uint32_t index = 0; index <= APPJUDGE_REASONS; index++) {
        many[index][0] = "abcdef"[index % 6];
        many[index][1] = "abcdef"[index / 6];
        appjudge_pass_over(&judge, APPJUDGE_OTHER_AFTER_RESTART, many[index]);
    }
    CHECK_EQ_U64(test, appjudge_reason_at(&judge, APPJUDGE_REASONS - 1)->count, 1);
    CHECK(test, appjudge_reason_at(&judge, APPJUDGE_REASONS) == NULL);
    CHECK(test, appjudge_reason_at(NULL, 0) == NULL);
}

static void t_a_part_that_is_unseen_never_moves(ctest_t *test) {
    const appjudge_unseen unseen = {"pair.far", "nobody is shown it"};
    CHECK(test, opened(&unseen));
    far_state++;
    CHECK(test, moved() == NULL && judge.note.lost.what == NULL);
    near_state++;
    CHECK(test, moved() == NULL);
    CHECK_EQ_STR(test, judge.note.lost.what, "pair.near");
}

static void t_a_new_note_starts_anew(ctest_t *test) {
    CHECK(test, opened(NULL));
    touch(0, OTHER);
    touch(0, OTHER);
    near_state++;
    judge.visitors = 2;
    appjudge_states_note(&judge);
    CHECK(test, moved() == NULL);
    CHECK_EQ_U64(test, judge.visitors, 0);
}

CTEST_SUITE("appjudge_states",
            {"a_part_has_moved_when_a_record_may_have_changed_it", t_a_part_has_moved_when_a_record_may_have_changed_it},
            {"a_record_touches_only_its_own_system", t_a_record_touches_only_its_own_system},
            {"a_record_of_no_known_kind_may_have_changed_all", t_a_record_of_no_known_kind_may_have_changed_all},
            {"the_first_reason_stays", t_the_first_reason_stays},
            {"the_first_loss_stays", t_the_first_loss_stays},
            {"reasons_are_counted_by_their_words", t_reasons_are_counted_by_their_words},
            {"a_part_that_is_unseen_never_moves", t_a_part_that_is_unseen_never_moves},
            {"a_new_note_starts_anew", t_a_new_note_starts_anew})
