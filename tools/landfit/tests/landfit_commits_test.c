#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/landfit/tests/landfit_kit.h"

static landfit_room stack_room;
static landfit_kit_fake stack_fake;
static landfit_kit_commit stack_entry;
static landfit_git_ops stack_ops;
static uint32_t stack_joins;
static char stack_paths[16384];
static size_t stack_paths_len;
static char stack_listing[256];
static const char stack_first[] = "1\n\nLanding: 10 1/3\nLanding-change: 1.1\n"
    "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";
static const char stack_middle[] = "2\n\nLanding: 10 2/3\nLanding-change: 2.1\n"
    "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";
static const char stack_last[] = "3\n\nLanding: 10 3/3\nLanding-change: 3.1\n"
    "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";
static const char stack_later[] = "5\n\nLanding: 11 1/1\nLanding-change: 4.1\n"
    "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";
static const char stack_landed_one[] = "One\n\nLanding: 42 1/2\nLanding-change: 57.1\n"
    "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";
static const char stack_landed_two[] = "Two\n\nWords.\n\nLanding: 42 2/2\nLanding-change: 58.1\n"
    "Landing-question: sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n"
    "Landing-breaks: lib/fmt/example\n";

static void put_stack(uint32_t number, const char *path, const char *message) {
    memset(&stack_entry, 0, sizeof stack_entry);
    landfit_kit_make_id(number, 'a', &stack_entry.commit);
    landfit_kit_make_id(number, 'b', &stack_entry.tree);
    if (number > 1u) landfit_kit_make_id(number - 1u, 'a', &stack_entry.parent);
    stack_entry.present = true;
    stack_entry.parent_count = number > 1u ? 1u : 0u;
    stack_entry.message = message;
    stack_entry.files[0] = (landfit_kit_file){path, message};
    stack_entry.file_count = 1u;
    landfit_kit_add_commit(&stack_fake, &stack_entry);
}

static void start_stack(const char *first_path, const char *first, const char *second_path, const char *second) {
    landfit_kit_fake_reset(&stack_fake);
    stack_ops = *landfit_kit_fake_ops();
    put_stack(1u, "base", "base\n");
    put_stack(2u, first_path, first);
    put_stack(3u, second_path, second);
    landfit_kit_setup_order(&stack_room, &stack_fake.commits[0].commit, 2u);
    landfit_kit_set_change(&stack_room, 0u, 57u, &stack_fake.commits[1].commit);
    landfit_kit_set_change(&stack_room, 1u, 58u, &stack_fake.commits[2].commit);
    stack_room.order.content.fit.make = LANDORDER_MAKE_COMMITS;
}

static const landorder_fitted *run_stack(uint32_t take_back) {
    landfit_options options = {.take_back = take_back};
    (void)landfit_run(&stack_room, &options, &stack_ops, &stack_fake);
    return &stack_room.fitted.content.fitted;
}

static bool why_starts(const char *text) {
    return core_str_starts_with(stack_room.fitted.content.fitted.why, core_str_from_cstr(text));
}

static void commits_stand_on_each_other_with_author_time_and_place(ctest_t *test) {
    start_stack("one", "One\n", "two", "Two\n\nWords.\n\nLanding-breaks: lib/fmt/example\n");
    stack_room.order.content.fit.change[0].author = core_str_from_cstr("Bea <bea@example.invalid>");
    stack_room.order.content.fit.change[1].author = core_str_from_cstr("Cid <cid@example.invalid>");
    CHECK_EQ_U64(test, run_stack(0u)->result, LANDORDER_FITTED_FITS);
    CHECK_EQ_U64(test, stack_fake.commit_counter, 2u);
    const landfit_kit_made *made = stack_fake.made;
    const landorder_step *step = stack_room.fitted.content.fitted.step;
    CHECK(test, strcmp(made[0].parent.hex, stack_fake.commits[0].commit.hex) == 0);
    CHECK(test, core_str_eq(core_str_from_cstr(made[1].parent.hex), step[0].made));
    CHECK(test, core_str_eq(core_str_from_cstr(made[1].tree.hex), step[1].tree));
    CHECK(test, strcmp(made[0].person, "Bea") == 0 && strcmp(made[1].person, "Cid") == 0);
    CHECK(test, strcmp(made[0].address, "bea@example.invalid") == 0);
    CHECK_EQ_U64(test, made[0].seconds, 1700000000u);
    CHECK_EQ_U64(test, made[1].seconds, 1700000000u);
    CHECK(test, strcmp(made[0].message, stack_landed_one) == 0);
    CHECK(test, strcmp(made[1].message, stack_landed_two) == 0);
}

static void a_refused_message_leaves_no_step(ctest_t *test) {
    start_stack("one", "One\n", "two", "Two\n\nLanding: 77 1/1\n");
    CHECK_EQ_U64(test, run_stack(0u)->result, LANDORDER_FITTED_REFUSED);
    CHECK(test, why_starts("cannot write landing trailer: message has landing line, line 3"));
    CHECK_EQ_U64(test, stack_room.fitted.content.fitted.steps, 0u);
}

static void check_no_commit(ctest_t *test) {
    CHECK_EQ_U64(test, run_stack(0u)->result, LANDORDER_FITTED_REFUSED);
    CHECK(test, why_starts("commits need a landing number and a question"));
    CHECK_EQ_U64(test, stack_fake.commit_counter, 0u);
}

static void commits_need_a_landing_and_a_question(ctest_t *test) {
    start_stack("one", stack_later, "two", "Two\n");
    stack_room.order.content.fit.landing = 0u;
    check_no_commit(test);
    start_stack("one", "One\n", "two", "Two\n");
    stack_room.order.content.fit.question =
        core_str_from_cstr("0000000000000000000000000000000000000000000000000000000000000000");
    check_no_commit(test);
    stack_room.order.content.fit.make = LANDORDER_MAKE_TREES;
    CHECK_EQ_U64(test, run_stack(0u)->result, LANDORDER_FITTED_FITS);
}

static void start_landing_of_three(const char *middle) {
    landfit_kit_fake_reset(&stack_fake);
    stack_ops = *landfit_kit_fake_ops();
    put_stack(1u, "base", "base\n");
    put_stack(2u, "one", stack_first);
    put_stack(3u, "two", middle);
    put_stack(4u, "three", stack_last);
    put_stack(5u, "base", stack_later);
    landfit_kit_setup_order(&stack_room, &stack_fake.commits[4].commit, 0u);
}

static void a_landing_of_three_is_taken_back_whole(ctest_t *test) {
    start_landing_of_three(stack_middle);
    (void)run_stack(10u);
    CHECK(test, strcmp(stack_fake.last_theirs.hex, stack_fake.commits[0].commit.hex) == 0);
    CHECK(test, strcmp(stack_fake.last_base.hex, stack_fake.commits[3].commit.hex) == 0);
}

static void a_landing_with_a_hole_is_refused(ctest_t *test) {
    start_landing_of_three("2\n");
    CHECK_EQ_U64(test, run_stack(10u)->result, LANDORDER_FITTED_REFUSED);
    CHECK(test, why_starts("landing is not whole"));
    start_landing_of_three(stack_first);
    CHECK_EQ_U64(test, run_stack(10u)->result, LANDORDER_FITTED_REFUSED);
    CHECK(test, why_starts("landing is not whole"));
}

static void a_later_merge_is_not_known(ctest_t *test) {
    start_landing_of_three(stack_middle);
    stack_fake.commits[4].parent_count = 2u;
    CHECK_EQ_U64(test, run_stack(10u)->step[0].built_on, LANDORDER_BUILT_ON_NOT_KNOWN);
}

static void two_different_take_back_numbers_are_refused(ctest_t *test) {
    start_landing_of_three(stack_middle);
    stack_room.order.content.fit.make = LANDORDER_MAKE_TAKING_BACK;
    stack_room.order.content.fit.undoes = 11u;
    CHECK_EQ_U64(test, run_stack(10u)->result, LANDORDER_FITTED_REFUSED);
    CHECK(test, why_starts("conflicting take-back numbers"));
}

static void the_guard_is_asked_only_for_a_step_that_fits(ctest_t *test) {
    start_stack("one", "One\n", "one", "Two\n");
    stack_room.order.content.fit.make = LANDORDER_MAKE_TREES;
    stack_fake.guard_answer = LANDORDER_PROTECTED_NOBODY;
    CHECK_EQ_U64(test, run_stack(0u)->result, LANDORDER_FITTED_CONFLICT_WITH_CHANGE);
    CHECK_EQ_U64(test, stack_fake.guard_calls, 1u);
    CHECK_EQ_U64(test, stack_room.fitted.content.fitted.step[0].protected, LANDORDER_PROTECTED_NOBODY);
    CHECK_EQ_U64(test, stack_room.fitted.content.fitted.step[1].protected, LANDORDER_PROTECTED_NOT_KNOWN);
}

static landfit_git_status cut_join(void *context, const gitrun_join_order *order, gitrun_joined *joined) {
    landfit_kit_fake *fake = context;
    stack_joins += 1u;
    if (stack_joins == 2u) {
        fake->conflict_override = stack_paths;
        fake->conflict_override_len = stack_paths_len;
    }
    return landfit_kit_fake_ops()->join(context, order, joined);
}

static uint32_t blame_made_conflicts(uint32_t count) {
    start_stack("one", "One\n", "two", "Two\n");
    int written = snprintf(stack_listing, sizeof stack_listing, "100644 blob %s      12\tmadefiles.tsv",
                           stack_fake.made_blob_id.hex);
    stack_fake.listing = stack_listing;
    stack_fake.listing_len = (size_t)written + 1u;
    stack_fake.made_table = "gen/\t//gen:all\n";
    stack_paths_len = 0u;
    for (uint32_t index = 0u; index < count; index++) {
        int piece = snprintf(stack_paths + stack_paths_len, sizeof stack_paths - stack_paths_len, "gen/f%04u", index);
        stack_paths_len += (size_t)piece + 1u;
    }
    stack_joins = 0u;
    stack_ops.join = cut_join;
    return run_stack(0u)->result;
}

static void a_cut_list_against_latest_is_a_real_conflict(ctest_t *test) {
    CHECK_EQ_U64(test, blame_made_conflicts(LANDORDER_PATHS), LANDORDER_FITTED_MAKE_AGAIN);
    CHECK_EQ_U64(test, blame_made_conflicts(LANDORDER_PATHS + 1u), LANDORDER_FITTED_CONFLICT_WITH_LATEST);
}

CTEST_SUITE("landfit_commits",
            {"commits_stand_on_each_other_with_author_time_and_place",
             commits_stand_on_each_other_with_author_time_and_place},
            {"a_refused_message_leaves_no_step", a_refused_message_leaves_no_step},
            {"commits_need_a_landing_and_a_question", commits_need_a_landing_and_a_question},
            {"a_landing_of_three_is_taken_back_whole", a_landing_of_three_is_taken_back_whole},
            {"a_landing_with_a_hole_is_refused", a_landing_with_a_hole_is_refused},
            {"a_later_merge_is_not_known", a_later_merge_is_not_known},
            {"two_different_take_back_numbers_are_refused", two_different_take_back_numbers_are_refused},
            {"the_guard_is_asked_only_for_a_step_that_fits", the_guard_is_asked_only_for_a_step_that_fits},
            {"a_cut_list_against_latest_is_a_real_conflict", a_cut_list_against_latest_is_a_real_conflict})
