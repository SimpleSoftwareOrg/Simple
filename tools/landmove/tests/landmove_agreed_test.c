#include "ctest/ctest.h"
#include "tools/landmove/tests/landmove_kit.h"

static landmove_kit kit;

static landorder_agreement *good_first(void) {
    landmove_kit_good(&kit);
    return &kit.order.content.move.agreement[0];
}

static void a_change_without_a_reader_is_refused(ctest_t *test) {
    landmove_kit_good(&kit);
    kit.order.content.move.agreements = 1;
    CHECK(test, landmove_kit_refuses(&kit, "yes-missing: change 58.1: no reader agreed to it"));
    landmove_kit_good(&kit);
    kit.order.content.move.agreements = 1;
    landmove_kit_agree(&kit, LANDMOVE_KIT_OFFER_TWO, LANDORDER_KIND_PROTECTED_FILE, 3);
    CHECK(test, landmove_kit_refuses(&kit, "yes-missing: change 58.1: no reader agreed to it"));
}

static void an_agreement_holds_for_one_version_and_one_commit(ctest_t *test) {
    good_first()->agreement.version = 1;
    CHECK(test, landmove_kit_refuses(&kit, "not-what-was-read: change 57.1: an agreement is for a change or a version that does not land"));
    good_first()->agreement.change = 56;
    CHECK(test, landmove_kit_refuses(&kit, "not-what-was-read: change 56.2: an agreement is for a change or a version that does not land"));
    good_first()->commit = core_str_from_cstr(kit.commits[LANDMOVE_KIT_OFFER_TWO].commit.hex);
    landmove_kit_agree(&kit, LANDMOVE_KIT_OFFER_ONE, LANDORDER_KIND_READER, 5);
    CHECK(test, landmove_kit_refuses(&kit, "not-what-was-read: change 57.2: its agreements are for different commits"));
}

static void an_agreement_to_another_commit_is_refused(ctest_t *test) {
    good_first()->commit = core_str_from_cstr(kit.commits[LANDMOVE_KIT_ASIDE].commit.hex);
    kit.conflict = true;
    CHECK(test, landmove_kit_refuses(&kit, "not-what-was-read: change 57.2: its commit does not hold what was agreed to"));
}

static void agreements_that_do_not_count_are_refused(ctest_t *test) {
    good_first()->who = 0;
    CHECK(test, landmove_kit_refuses(&kit, "yes-missing: change 57.2: an agreement is by nobody"));
    good_first()->kind = LANDORDER_KIND_READ_AFTER;
    CHECK(test, landmove_kit_refuses(&kit, "yes-missing: change 57.2: a reading after the landing is no agreement to it"));
    good_first()->kind = LANDORDER_KIND_BREAK;
    CHECK(test, landmove_kit_refuses(&kit, "yes-missing: change 57.2: an agreement that folders may break is not used here"));
    good_first()->folders = 1;
    kit.order.content.move.agreement[0].folder[0].folder = core_str_from_cstr("lib/one");
    CHECK(test, landmove_kit_refuses(&kit, "yes-missing: change 57.2: an agreement that folders may break is not used here"));
    good_first()->kind = LANDORDER_KIND_TAKEN_BACK_BY_RULE;
    CHECK(test, landmove_kit_refuses(&kit, "not-that-undoing: change 57.2: an agreement to take a landing back is not used here"));
    good_first()->undoes = 9;
    CHECK(test, landmove_kit_refuses(&kit, "not-that-undoing: change 57.2: an agreement to take a landing back is not used here"));
    good_first()->kind = LANDORDER_KIND_PROTECTED_FILE;
    CHECK(test, landmove_kit_refuses(&kit, "yes-missing: change 57.2: the yes of an owner has no question behind it"));
}

static void a_run_counts_as_a_reader(ctest_t *test) {
    landorder_agreement *row = good_first();
    row->who = 0;
    row->run = 7;
    row->run_cluster = 1;
    row->run_epoch = 1;
    CHECK(test, landmove_kit_run(&kit) && landmove_kit_says(&kit, LANDORDER_MOVED_MOVED, ""));
}

CTEST_SUITE("landmove_agreed", {"a_change_without_a_reader_is_refused", a_change_without_a_reader_is_refused},
            {"an_agreement_holds_for_one_version_and_one_commit", an_agreement_holds_for_one_version_and_one_commit},
            {"an_agreement_to_another_commit_is_refused", an_agreement_to_another_commit_is_refused},
            {"agreements_that_do_not_count_are_refused", agreements_that_do_not_count_are_refused}, {"a_run_counts_as_a_reader", a_run_counts_as_a_reader})
