#include <string.h>

#include "ctest/ctest.h"
#include "tools/landmove/tests/landmove_kit.h"

static landmove_kit kit;
static char long_list[GUARDFILES_FILE_BYTES + 2];

static const char owner_missing[] = "yes-missing: change 58.1: a protected file needs the yes of an owner";

static void protect(const char *before, const char *after) {
    landmove_kit_good(&kit);
    kit.path = "rules.txt";
    kit.before = before;
    kit.after = after;
}

static bool moves(void) {
    return landmove_kit_run(&kit) && landmove_kit_says(&kit, LANDORDER_MOVED_MOVED, "");
}

static void a_stricter_file_needs_two_readers(ctest_t *test) {
    static const char missing[] = "yes-missing: change 58.1: a protected file needs two readers";
    protect("one\ntwo\n", "one\n");
    CHECK(test, landmove_kit_refuses(&kit, missing));
    landmove_kit_agree(&kit, LANDMOVE_KIT_OFFER_TWO, LANDORDER_KIND_READER, 4);
    CHECK(test, landmove_kit_refuses(&kit, missing));
    landmove_kit_agree(&kit, LANDMOVE_KIT_OFFER_ONE, LANDORDER_KIND_READER, 5);
    CHECK(test, landmove_kit_refuses(&kit, missing));
    landmove_kit_agree(&kit, LANDMOVE_KIT_OFFER_TWO, LANDORDER_KIND_READER, 5);
    CHECK(test, moves());
}

static bool two_rows_count(landorder_agreement first, landorder_agreement second) {
    protect("one\ntwo\n", "one\n");
    landmove_kit_agree(&kit, LANDMOVE_KIT_OFFER_TWO, LANDORDER_KIND_READER, 4);
    landorder_agreement *rows = &kit.order.content.move.agreement[1];
    rows[0].who = first.who;
    rows[0].run = first.run;
    rows[1].who = second.who;
    rows[1].run = second.run;
    return landmove_kit_run(&kit) && kit.moves == 1;
}

static void one_person_or_one_run_is_one_reader(ctest_t *test) {
    CHECK(test, !two_rows_count((landorder_agreement){.who = 4, .run = 7}, (landorder_agreement){.who = 4, .run = 8}));
    CHECK(test, !two_rows_count((landorder_agreement){.who = 4, .run = 7}, (landorder_agreement){.who = 5, .run = 7}));
    CHECK(test, !two_rows_count((landorder_agreement){.run = 7}, (landorder_agreement){.run = 7}));
    CHECK(test, two_rows_count((landorder_agreement){.run = 7}, (landorder_agreement){.run = 8}));
    CHECK(test, two_rows_count((landorder_agreement){.who = 4}, (landorder_agreement){.run = 7}));
}

static void a_looser_file_needs_an_owner(ctest_t *test) {
    protect("one\n", "one\ntwo\n");
    landmove_kit_agree(&kit, LANDMOVE_KIT_OFFER_TWO, LANDORDER_KIND_READER, 5);
    CHECK(test, landmove_kit_refuses(&kit, owner_missing));
    landmove_kit_agree(&kit, LANDMOVE_KIT_OFFER_ONE, LANDORDER_KIND_PROTECTED_FILE, 3);
    CHECK(test, landmove_kit_refuses(&kit, owner_missing));
    landmove_kit_agree(&kit, LANDMOVE_KIT_OFFER_TWO, LANDORDER_KIND_PROTECTED_FILE, 3);
    CHECK(test, moves());
}

static void what_nobody_can_compare_needs_an_owner(ctest_t *test) {
    protect("one\ntwo\n", "one\n");
    kit.mode_after = "120000";
    CHECK(test, landmove_kit_refuses(&kit, owner_missing));
    protect("one\ntwo\n", "one\n");
    kit.mode_after = "000000";
    CHECK(test, landmove_kit_refuses(&kit, owner_missing));
    protect("one\ntwo\n", "one\n");
    kit.fails = LANDMOVE_KIT_BLOB;
    CHECK(test, landmove_kit_refuses(&kit, owner_missing));
}

static void the_list_protects_itself(ctest_t *test) {
    landmove_kit_good(&kit);
    kit.path = "list.tsv";
    kit.before = kit.list;
    kit.after = "judge\tjudge\n";
    CHECK(test, landmove_kit_refuses(&kit, owner_missing));
}

static void without_a_list_every_change_needs_an_owner(ctest_t *test) {
    landmove_kit_good(&kit);
    kit.list = NULL;
    CHECK(test, landmove_kit_refuses(&kit, "yes-missing: change 57.2: a protected file needs the yes of an owner"));
    landmove_kit_good(&kit);
    kit.list = "no way to compare\n";
    CHECK(test, landmove_kit_refuses(&kit, "yes-missing: change 57.2: a protected file needs the yes of an owner"));
    landmove_kit_agree(&kit, LANDMOVE_KIT_OFFER_ONE, LANDORDER_KIND_PROTECTED_FILE, 3);
    landmove_kit_agree(&kit, LANDMOVE_KIT_OFFER_TWO, LANDORDER_KIND_PROTECTED_FILE, 3);
    CHECK(test, moves());
}

static void a_protected_file_between_others_is_seen(ctest_t *test) {
    protect("one\n", "one\ntwo\n");
    kit.between_others = true;
    CHECK(test, landmove_kit_refuses(&kit, owner_missing));
    landmove_kit_agree(&kit, LANDMOVE_KIT_OFFER_TWO, LANDORDER_KIND_PROTECTED_FILE, 3);
    CHECK(test, moves());
}

static bool is_not_done(const char *why) {
    return landmove_kit_run(&kit) && kit.moves == 0 && landmove_kit_says(&kit, LANDORDER_MOVED_NOT_DONE, why);
}

static void half_a_row_moves_nothing(ctest_t *test) {
    landmove_kit_good(&kit);
    kit.half_a_row = true;
    CHECK(test, is_not_done("git: cannot list the changed files"));
}

static void git_that_dies_at_the_list_is_no_fault_of_the_change(ctest_t *test) {
    landmove_kit_good(&kit);
    kit.fails = LANDMOVE_KIT_LIST;
    CHECK(test, is_not_done("git: cannot read the list of protected files"));
}

static void a_list_over_one_mebibyte_is_no_list(ctest_t *test) {
    landmove_kit_good(&kit);
    memset(long_list, '\n', sizeof long_list - 1);
    kit.list = long_list;
    CHECK(test, landmove_kit_refuses(&kit, "yes-missing: change 57.2: a protected file needs the yes of an owner"));
    CHECK(test, !kit.room.list.there);
}

static void a_change_of_the_judge_is_refused(ctest_t *test) {
    landmove_kit_good(&kit);
    kit.path = "judge/one.c";
    landmove_kit_agree(&kit, LANDMOVE_KIT_OFFER_TWO, LANDORDER_KIND_PROTECTED_FILE, 3);
    CHECK(test, landmove_kit_refuses(&kit, "judge-alone: change 58.1: a change of the judge is not moved here"));
}

CTEST_SUITE("landmove_guarded", {"a_stricter_file_needs_two_readers", a_stricter_file_needs_two_readers},
            {"one_person_or_one_run_is_one_reader", one_person_or_one_run_is_one_reader},
            {"a_looser_file_needs_an_owner", a_looser_file_needs_an_owner},
            {"what_nobody_can_compare_needs_an_owner", what_nobody_can_compare_needs_an_owner}, {"the_list_protects_itself", the_list_protects_itself},
            {"without_a_list_every_change_needs_an_owner", without_a_list_every_change_needs_an_owner},
            {"a_protected_file_between_others_is_seen", a_protected_file_between_others_is_seen},
            {"half_a_row_moves_nothing", half_a_row_moves_nothing},
            {"git_that_dies_at_the_list_is_no_fault_of_the_change", git_that_dies_at_the_list_is_no_fault_of_the_change},
            {"a_list_over_one_mebibyte_is_no_list", a_list_over_one_mebibyte_is_no_list},
            {"a_change_of_the_judge_is_refused", a_change_of_the_judge_is_refused})
