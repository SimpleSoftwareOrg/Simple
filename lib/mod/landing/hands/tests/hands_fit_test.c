#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/landing/hands/src/hands_part.h"
#include "lib/mod/landing/hands/tests/hands_kit.h"

enum { STACK = 3 };

static const char tree_one[] = "1111111111111111111111111111111111111111";
static const char tree_none[] = "0000000000000000000000000000000000000000";

static landorder_fitted said;

static void put_step(uint32_t place, const char *tree) {
    landorder_step *step = &said.step[place];
    step->tree = core_str_from_cstr(tree);
    step->made = core_str_from_cstr(tree_none);
    step->built_on = LANDORDER_BUILT_ON_NOT_KNOWN;
    step->layout = LANDORDER_LAYOUT_NO;
    step->protected = LANDORDER_PROTECTED_NOBODY;
    step->folders = 1;
    step->folder[0].folder = core_str_from_cstr("lib/kite");
}

static void say(uint32_t result, uint32_t steps) {
    memset(&said, 0, sizeof said);
    said.result = result;
    said.steps = steps;
    for (uint32_t index = 0; index < steps; index++) put_step(index, result == LANDORDER_FITTED_FITS ? tree_one : tree_none);
}

static bool three_run(uint64_t *order, uint8_t what) {
    for (uint32_t change = 1; change <= STACK; change++) {
        if (!hands_kit_offer(change, 1)) return false;
    }
    *order = hands_kit_want(&(hands_kit_wish){.first = 1, .count = STACK, .what = what});
    return hands_kit_store(*order, IO_STORED_OK) && hands_kit_order(*order)->state == HANDS_RUNS;
}

static landing_fitted fitted_at(uint32_t place) {
    landing_fitted event;
    (void)hands_kit_out(HANDS_BIND_FITTED, place, &event, sizeof event);
    return event;
}

static void t_the_order_of_a_fit(ctest_t *test) {
    static landorder order;
    io_blob_close close;
    CHECK_EQ_U64(test, hands_kit_open(), true);
    CHECK_EQ_U64(test, hands_kit_offer(1, 1), true);
    uint64_t seq = hands_kit_want(&(hands_kit_wish){.first = 1, .count = 1, .what = LANDING_FIT_TREES});
    CHECK_EQ_U64(test, hands_kit_out(HANDS_BIND_BLOB_CLOSE, 0, &close, sizeof close), true);
    CHECK_EQ_U64(test, close.stream, seq);
    CHECK_EQ_U64(test, close.parts, 1);
    CHECK_EQ_U64(test, close.starts, 1);
    CHECK_EQ_U64(test, close.bytes, hands_kit_text().len);
    CHECK_EQ_U64(test, landorder_read(&order, LANDORDER_FORM_FIT, hands_kit_text()).fault, LANDORDER_FINE);
    const landorder_fit *fit = &order.content.fit;
    CHECK_EQ_U64(test, core_str_eq(fit->repository, core_str_from_cstr("/homes/kite.git")), true);
    CHECK_EQ_U64(test, fit->make, LANDORDER_MAKE_TREES);
    CHECK_EQ_U64(test, fit->changes, 1);
    CHECK_EQ_U64(test, fit->change[0].change.change, 1);
    CHECK_EQ_U64(test, fit->change[0].change.version, 1);
    CHECK_EQ_U64(test, core_str_eq(fit->change[0].commit, core_str_from_cstr("6500000007070707070707070707070707070707")), true);
    CHECK_EQ_U64(test, core_str_eq(fit->latest, core_str_from_cstr("7017000007070707070707070707070707070707")), true);
}

static void t_the_order_of_commits(ctest_t *test) {
    static landorder order;
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_offer(1, 1) && hands_kit_offer_of(2, 3, 1), true);
    (void)hands_kit_want(&(hands_kit_wish){.first = 1, .count = 2, .what = LANDING_FIT_COMMITS});
    CHECK_EQ_U64(test, landorder_read(&order, LANDORDER_FORM_FIT, hands_kit_text()).fault, LANDORDER_FINE);
    const landorder_fit *fit = &order.content.fit;
    CHECK_EQ_U64(test, fit->make, LANDORDER_MAKE_COMMITS);
    CHECK_EQ_U64(test, fit->landing, 2);
    CHECK_EQ_U64(test, core_str_eq(fit->question, core_str_from_cstr("0505050505050505050505050505050505050505050505050505050505050505")), true);
    CHECK_EQ_U64(test, fit->time, 1798100000);
    CHECK_EQ_U64(test, fit->changes, 2);
    CHECK_EQ_U64(test, fit->change[1].change.version, 3);
    CHECK_EQ_U64(test, core_str_eq(fit->change[1].commit, core_str_from_cstr("cb00000007070707070707070707070707070707")), true);
}

static bool is_not_written(uint8_t id_bytes) {
    if (!hands_kit_open() || !hands_kit_offer(1, 1)) return false;
    (void)hands_kit_want(&(hands_kit_wish){.first = 1, .count = 1, .what = LANDING_FIT_TREES, .id_bytes = id_bytes});
    return hands_kit_count(HANDS_BIND_BLOB_CLOSE) == 0;
}

static void t_ids_of_another_length_are_not_written(ctest_t *test) {
    CHECK_EQ_U64(test, is_not_written(LANDING_DIGEST_BYTES), true);
    CHECK_EQ_U64(test, is_not_written(HANDS_KIT_ID_BYTES), false);
}

static void t_a_fit_starts_the_program(ctest_t *test) {
    proc_start_wanted event;
    char name[HANDS_NAME_BYTES];
    CHECK_EQ_U64(test, hands_kit_open(), true);
    CHECK_EQ_U64(test, hands_kit_offer(1, 1), true);
    uint64_t seq = hands_kit_want(&(hands_kit_wish){.first = 1, .count = 1, .what = LANDING_FIT_TREES});
    CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_START_WANTED), 0);
    CHECK_EQ_U64(test, hands_kit_store(seq, IO_STORED_OK), true);
    CHECK_EQ_U64(test, hands_kit_out(HANDS_BIND_START_WANTED, 0, &event, sizeof event), true);
    ev_bytes tail = hands_kit_tail(HANDS_BIND_START_WANTED, 0, sizeof event);
    hands_kit_hex(name, hands_kit_order(seq)->digest, LANDING_DIGEST_BYTES);
    CHECK_EQ_U64(test, event.corr_id, seq);
    CHECK_EQ_U64(test, event.arg_count, 1);
    CHECK_EQ_U64(test, event.wall_limit_ms, HANDS_FIT_MOST_MS);
    CHECK_EQ_U64(test, event.starts, 1);
    CHECK_EQ_U64(test, event.run_id, hands_run_id(hands_kit_order(seq)));
    CHECK_EQ_U64(test, tail.len, event.program_bytes + event.args_bytes);
    CHECK_EQ_U64(test, event.args_bytes, sizeof name);
    CHECK_EQ_U64(test, event.program_bytes, 11);
    CHECK_EQ_U64(test, memcmp(tail.bytes, "landing-fit", 11), 0);
    CHECK_EQ_U64(test, memcmp(tail.bytes + 11, name, sizeof name), 0);
}

static void check_what_fits(ctest_t *test, const landing_fitted *event) {
    CHECK_EQ_U64(test, event->change, 1);
    CHECK_EQ_U64(test, event->version, 1);
    CHECK_EQ_U64(test, event->step, 1);
    CHECK_EQ_U64(test, event->steps, 1);
    CHECK_EQ_U64(test, event->result, LANDING_FITTED_FITS);
    CHECK_EQ_U64(test, event->on_landing, 1);
    CHECK_EQ_U64(test, event->tree[0], 17);
    CHECK_EQ_U64(test, event->commit[0], 0);
    CHECK_EQ_U64(test, event->layout, LANDORDER_LAYOUT_YES - 1);
    CHECK_EQ_U64(test, event->protected, LANDORDER_PROTECTED_OWNER - 1);
}

static void check_the_folders(ctest_t *test, const landing_fitted *event) {
    ev_bytes tail = hands_kit_tail(HANDS_BIND_FITTED, 0, sizeof *event);
    CHECK_EQ_U64(test, event->paths_bytes, 0);
    CHECK_EQ_U64(test, event->folders_bytes, 10);
    CHECK_EQ_U64(test, tail.len, 10);
    CHECK_EQ_U64(test, memcmp(tail.bytes, "\0lib/rain", 10), 0);
}

static void t_a_fit_that_fits(ctest_t *test) {
    uint64_t order = 0;
    CHECK_EQ_U64(test, hands_kit_open(), true);
    CHECK_EQ_U64(test, hands_kit_fit_runs(1, &order), true);
    CHECK_EQ_U64(test, hands_kit_answers(order, hands_kit_fits(order)), true);
    CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_FITTED), 1);
    landing_fitted event = fitted_at(0);
    CHECK_EQ_U64(test, event.wanted, order);
    check_what_fits(test, &event);
    check_the_folders(test, &event);
    CHECK_EQ_U64(test, hands_kit_order(order) == NULL, true);
    CHECK_EQ_U64(test, hands_kit_folds_again(), true);
}

static void t_three_steps_that_fit(ctest_t *test) {
    uint64_t order = 0;
    CHECK(test, hands_kit_open() && three_run(&order, LANDING_FIT_TREES));
    say(LANDORDER_FITTED_FITS, STACK);
    CHECK(test, hands_kit_answers(order, hands_kit_fitted(order, &said)));
    CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_FITTED), STACK);
    for (uint32_t index = 0; index < STACK; index++) {
        landing_fitted event = fitted_at(index);
        CHECK_EQ_U64(test, event.change, index + 1);
        CHECK_EQ_U64(test, event.step, index + 1);
        CHECK_EQ_U64(test, event.steps, STACK);
        CHECK_EQ_U64(test, event.result, LANDING_FITTED_FITS);
    }
}

static void t_a_step_too_few(ctest_t *test) {
    uint64_t order = 0;
    CHECK(test, hands_kit_open() && three_run(&order, LANDING_FIT_TREES));
    say(LANDORDER_FITTED_FITS, STACK - 1);
    CHECK(test, hands_kit_answers(order, hands_kit_fitted(order, &said)));
    CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_FITTED), 1);
    CHECK_EQ_U64(test, fitted_at(0).result, LANDING_FITTED_NOT_KNOWN);
}

static void t_commits_need_commits(ctest_t *test) {
    for (uint32_t made = 0; made < 2; made++) {
        uint64_t order = 0;
        CHECK(test, hands_kit_open() && three_run(&order, LANDING_FIT_COMMITS));
        say(LANDORDER_FITTED_FITS, STACK);
        for (uint32_t index = 0; index < STACK; index++) {
            if (made != 0) said.step[index].made = core_str_from_cstr("2222222222222222222222222222222222222222");
        }
        CHECK(test, hands_kit_answers(order, hands_kit_fitted(order, &said)));
        CHECK_EQ_U64(test, fitted_at(0).result, made != 0 ? LANDING_FITTED_FITS : LANDING_FITTED_NOT_KNOWN);
        CHECK_EQ_U64(test, fitted_at(0).commit[0], made != 0 ? 34 : 0);
    }
}

static void fill_conflict(uint32_t with) {
    say(LANDORDER_FITTED_CONFLICT_WITH_CHANGE, 2);
    put_step(0, tree_one);
    said.with = (landorder_number){.change = with, .version = 1};
    said.found = 5;
    said.paths = 2;
    said.path[0].path = core_str_from_cstr("lib/kite/a.c");
    said.path[1].path = core_str_from_cstr("lib/kite/b.c");
}

static void t_a_conflict_with_one_ahead(ctest_t *test) {
    uint64_t order = 0;
    CHECK_EQ_U64(test, hands_kit_open(), true);
    CHECK_EQ_U64(test, three_run(&order, LANDING_FIT_TREES), true);
    fill_conflict(1);
    CHECK_EQ_U64(test, hands_kit_answers(order, hands_kit_fitted(order, &said)), true);
    CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_FITTED), 2);
    CHECK_EQ_U64(test, fitted_at(0).result, LANDING_FITTED_FITS);
    landing_fitted event = fitted_at(1);
    ev_bytes tail = hands_kit_tail(HANDS_BIND_FITTED, 1, sizeof event);
    CHECK_EQ_U64(test, event.result, LANDING_FITTED_NOT_AHEAD);
    CHECK_EQ_U64(test, event.change, 2);
    CHECK_EQ_U64(test, event.other_change, 1);
    CHECK_EQ_U64(test, event.other_version, 1);
    CHECK_EQ_U64(test, event.paths_bytes, 26);
    CHECK_EQ_U64(test, event.more_paths, 3);
    CHECK_EQ_U64(test, event.tree[0], 0);
    CHECK_EQ_U64(test, tail.len, 35);
    CHECK_EQ_U64(test, memcmp(tail.bytes, "lib/kite/a.c\0lib/kite/b.c\0lib/kite", 35), 0);
}

static landing_fitted conflict_with(uint32_t version, uint32_t found) {
    uint64_t order = 0;
    landing_fitted none = {.result = 0};
    if (!hands_kit_open() || !hands_kit_offer_of(1, 2, 1) || !hands_kit_offer(2, 1)) return none;
    order = hands_kit_want(&(hands_kit_wish){.first = 1, .count = 2, .what = LANDING_FIT_TREES});
    fill_conflict(1);
    said.with.version = version;
    said.found = found;
    if (!hands_kit_store(order, IO_STORED_OK) || !hands_kit_answers(order, hands_kit_fitted(order, &said))) return none;
    return version == 2 ? fitted_at(1) : fitted_at(0);
}

static void t_the_version_ahead_counts(ctest_t *test) {
    landing_fitted event = conflict_with(2, 70000);
    CHECK_EQ_U64(test, event.result, LANDING_FITTED_NOT_AHEAD);
    CHECK_EQ_U64(test, event.other_version, 2);
    CHECK_EQ_U64(test, event.more_paths, UINT16_MAX);
    CHECK_EQ_U64(test, conflict_with(1, 2).result, LANDING_FITTED_NOT_KNOWN);
}

static void t_a_path_that_is_too_long(ctest_t *test) {
    static char name[LANDING_PATHS_BYTES_MOST + 1];
    uint64_t order = 0;
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_fit_runs(1, &order), true);
    say(LANDORDER_FITTED_CONFLICT_WITH_LATEST, 1);
    memset(name, 'a', sizeof name);
    said.found = 1;
    said.paths = 1;
    said.path[0].path = (core_str_t){name, sizeof name};
    CHECK_EQ_U64(test, hands_kit_answers(order, hands_kit_fitted(order, &said)), true);
    CHECK_EQ_U64(test, fitted_at(0).result, LANDING_FITTED_NOT_LATEST);
    CHECK_EQ_U64(test, fitted_at(0).paths_bytes, 1);
    CHECK_EQ_U64(test, fitted_at(0).more_paths, 1);
}

static void t_a_conflict_with_a_stranger(ctest_t *test) {
    static const uint32_t strangers[] = {2, 3, 9};
    for (uint32_t index = 0; index < 3; index++) {
        uint64_t order = 0;
        CHECK(test, hands_kit_open() && three_run(&order, LANDING_FIT_TREES));
        fill_conflict(strangers[index]);
        CHECK(test, hands_kit_answers(order, hands_kit_fitted(order, &said)));
        CHECK_EQ_U64(test, fitted_at(0).result, LANDING_FITTED_NOT_KNOWN);
    }
}

static uint8_t result_of_why(uint32_t result, uint32_t steps, const char *why) {
    uint64_t order = 0;
    if (!hands_kit_open() || !hands_kit_fit_runs(1, &order)) return 0;
    say(result, steps);
    said.why = core_str_from_cstr(why);
    said.found = result == LANDORDER_FITTED_CONFLICT_WITH_LATEST ? 1 : 0;
    if (steps != 0) put_step(0, tree_none);
    return hands_kit_answers(order, hands_kit_fitted(order, &said)) ? fitted_at(0).result : 0;
}

static uint8_t result_of_one(uint32_t result, uint32_t steps) {
    return result_of_why(result, steps, "");
}

static void t_who_is_not_here(ctest_t *test) {
    CHECK_EQ_U64(test, result_of_why(LANDORDER_FITTED_NOT_HERE, 0, "change commit missing"), LANDING_FITTED_NOT_HERE);
    CHECK_EQ_U64(test, result_of_why(LANDORDER_FITTED_NOT_HERE, 0, "latest commit missing"), LANDING_FITTED_LATEST_NOT_HERE);
    CHECK_EQ_U64(test, result_of_why(LANDORDER_FITTED_NOT_HERE, 0, "history commit missing"), LANDING_FITTED_NOT_KNOWN);
    CHECK_EQ_U64(test, result_of_why(LANDORDER_FITTED_REFUSED, 0, "change commit missing"), LANDING_FITTED_NOT_KNOWN);
}

static void t_the_other_words(ctest_t *test) {
    CHECK_EQ_U64(test, result_of_one(LANDORDER_FITTED_CONFLICT_WITH_LATEST, 1), LANDING_FITTED_NOT_LATEST);
    CHECK(test, fitted_at(0).paths_bytes == 1 && fitted_at(0).more_paths == 1);
    CHECK_EQ_U64(test, result_of_one(LANDORDER_FITTED_MAKE_AGAIN, 1), LANDING_FITTED_MAKE_AGAIN);
    CHECK_EQ_U64(test, result_of_one(LANDORDER_FITTED_NOT_HERE, 0), LANDING_FITTED_NOT_KNOWN);
    CHECK_EQ_U64(test, result_of_one(LANDORDER_FITTED_REFUSED, 0), LANDING_FITTED_NOT_KNOWN);
    CHECK_EQ_U64(test, result_of_one(LANDORDER_FITTED_FITS, 1), LANDING_FITTED_NOT_KNOWN);
}

static void t_a_conflict_without_a_path(ctest_t *test) {
    uint64_t order = 0;
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_fit_runs(1, &order), true);
    say(LANDORDER_FITTED_CONFLICT_WITH_LATEST, 1);
    CHECK_EQ_U64(test, hands_kit_answers(order, hands_kit_fitted(order, &said)), true);
    CHECK_EQ_U64(test, fitted_at(0).result, LANDING_FITTED_NOT_KNOWN);
}

static void t_not_here_among_three(ctest_t *test) {
    uint64_t order = 0;
    CHECK(test, hands_kit_open() && three_run(&order, LANDING_FIT_TREES));
    say(LANDORDER_FITTED_NOT_HERE, 0);
    said.why = core_str_from_cstr("change commit missing");
    CHECK(test, hands_kit_answers(order, hands_kit_fitted(order, &said)));
    CHECK_EQ_U64(test, fitted_at(0).result, LANDING_FITTED_NOT_KNOWN);
}

static void t_folders_that_are_too_long(ctest_t *test) {
    static char names[LANDORDER_FOLDERS][101];
    uint64_t order = 0;
    CHECK(test, hands_kit_open() && hands_kit_fit_runs(1, &order));
    say(LANDORDER_FITTED_FITS, 1);
    said.step[0].folders = LANDORDER_FOLDERS;
    for (uint32_t index = 0; index < LANDORDER_FOLDERS; index++) {
        memset(names[index], 'a', 100);
        names[index][0] = "abcdefghijklmnopqrstuvwxyzABCDEF"[index];
        said.step[0].folder[index].folder = (core_str_t){names[index], 100};
    }
    CHECK(test, hands_kit_answers(order, hands_kit_fitted(order, &said)));
    landing_fitted event = fitted_at(0);
    CHECK(test, event.result == LANDING_FITTED_FITS && event.folders_bytes == 1);
}

static void t_a_landing_taken_back_is_not_known(ctest_t *test) {
    CHECK(test, hands_kit_open());
    uint64_t order = hands_kit_want(&(hands_kit_wish){.what = LANDING_FIT_UNDO});
    CHECK(test, hands_kit_count(HANDS_BIND_BLOB_CLOSE) == 0 && hands_kit_tick(1));
    landing_fitted event = fitted_at(0);
    CHECK(test, event.wanted == order && event.result == LANDING_FITTED_NOT_KNOWN && event.takes_back == 1 && event.change == 0);
}

static uint32_t bad_layout_emitted;

static unsigned char *bad_layout_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    (void)out;
    (void)kind;
    (void)len;
    bad_layout_emitted++;
    return NULL;
}

static void bad_layout_commit(ev_out *out) {
    (void)out;
}

static const ev_out_ops bad_layout_out_ops = {.reserve = bad_layout_reserve, .commit = bad_layout_commit};

static void t_two_steps_with_bad_layout_emit_nothing(ctest_t *test) {
    static hands_scratch scratch;
    static const uint16_t slots[HANDS_BIND_COUNT] = {0};
    const ev_view view = {.slots = slots, .slot_count = HANDS_BIND_COUNT};
    const ev_head head = {.seq = 1};
    ev_out out = {.ops = &bad_layout_out_ops};
    static hands_order row = {.order = 1, .what = LANDING_FIT_TREES, .count = 2, .id_bytes = LANDING_ID_BYTES_LEAST,
                              .named = {{.change = 1, .version = 1}, {.change = 2, .version = 1}}};
    hands_step step = {.view = &view, .head = &head, .out = &out, .scratch = &scratch};
    say(LANDORDER_FITTED_FITS, 2);
    said.step[1].layout = 0;
    bad_layout_emitted = 0;
    CHECK(test, !hands_tell_fitted(&step, &row, &said));
    CHECK_EQ_U64(test, bad_layout_emitted, 0);
}

CTEST_SUITE("hands_fit", {"the_order_of_a_fit", t_the_order_of_a_fit},
            {"a_fit_starts_the_program", t_a_fit_starts_the_program},
            {"a_fit_that_fits", t_a_fit_that_fits},
            {"three_steps_that_fit", t_three_steps_that_fit},
            {"a_step_too_few", t_a_step_too_few},
            {"commits_need_commits", t_commits_need_commits},
            {"a_conflict_with_one_ahead", t_a_conflict_with_one_ahead},
            {"a_conflict_with_a_stranger", t_a_conflict_with_a_stranger},
            {"the_other_words", t_the_other_words},
            {"who_is_not_here", t_who_is_not_here},
            {"the_order_of_commits", t_the_order_of_commits},
            {"ids_of_another_length_are_not_written", t_ids_of_another_length_are_not_written},
            {"the_version_ahead_counts", t_the_version_ahead_counts},
            {"a_path_that_is_too_long", t_a_path_that_is_too_long},
            {"a_conflict_without_a_path", t_a_conflict_without_a_path},
            {"not_here_among_three", t_not_here_among_three},
            {"folders_that_are_too_long", t_folders_that_are_too_long},
            {"a_landing_taken_back_is_not_known", t_a_landing_taken_back_is_not_known},
            {"two_steps_with_bad_layout_emit_nothing", t_two_steps_with_bad_layout_emit_nothing})
