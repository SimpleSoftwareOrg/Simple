#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum {
    LOOPWORK_CUT_ROUNDS = 6,
    LOOPWORK_CUT_ROUND_MS = 1000,
    LOOPWORK_CUT_LONG_MS = 1200000,
    LOOPWORK_CUT_MOST = 20,
    LOOPWORK_CUT_NINE = 9,
    LOOPWORK_CUT_FLOOR_GB = 50,
    LOOPWORK_CUT_STEPS = 20
};

static const char loopwork_cut_settings[] = "\"check_image\":\"box@sha256:1\",\"check_tools\":\"/tools/one\",\"gate_mirror\":\"/gates\",\"check_minutes\":7";
static const char loopwork_cut_red[] = "exited:Exited (1) 2 seconds ago";
static const char loopwork_cut_green[] = "exited:Exited (0) 2 seconds ago";
static const char loopwork_cut_dead[] = "exited:Exited (255) 2 seconds ago";
static loopwork loopwork_cut_work;
static loopstage loopwork_cut_stage;

static loopbook_state loopwork_cut_state(void) {
    const loopbook_ticket *ticket = loopbook_find(&loopwork_cut_work.book, LOOPSTAGE_ISSUE);
    return ticket != NULL ? ticket->state : LOOPBOOK_NEW;
}

static void loopwork_cut_rounds(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) {
        loopwork_cut_stage.now += LOOPWORK_CUT_ROUND_MS;
        loopwork_round(&loopwork_cut_work);
    }
}

static bool loopwork_cut_open(void) {
    loopwork *work = &loopwork_cut_work;
    memset(work, 0, sizeof *work);
    return loopwork_open(work, &loopwork_cut_stage.world) && loopwork_read_settings(work) && loopwork_read_journal(work, true);
}

static bool loopwork_cut_works(void) {
    loopstage_init(&loopwork_cut_stage);
    loopstage_add_settings(&loopwork_cut_stage, loopwork_cut_settings);
    if (!loopwork_cut_open()) return false;
    loopwork_cut_rounds(LOOPWORK_CUT_ROUNDS);
    loopwork_cut_stage.places = 0;
    return loopwork_cut_stage.counts.checks == 1 && loopwork_cut_state() == LOOPBOOK_WORKS;
}

static void loopwork_cut_ends(const char *box, const char *said) {
    loopwork_cut_stage.check_box = box;
    loopwork_cut_stage.check_said = said;
    loopwork_cut_rounds(1);
}

static void loopwork_cut_base_ends(const char *box, const char *said) {
    loopwork_cut_stage.base_box = box;
    loopwork_cut_stage.base_said = said;
    loopwork_cut_rounds(1);
}

static uint32_t loopwork_cut_count(const char *name, const char *words) {
    static char text[LOOPSTAGE_TEXT];
    const ports_kfs_t port = simfs_port(&loopwork_cut_stage.home.files);
    size_t length = 0;
    uint32_t count = 0;
    core_str_t rest;
    core_str_t head;
    if (port.ops->read_all(port.ctx, core_str_from_cstr(name), text, sizeof text, &length) != PORTS_KFS_OK) return 0;
    rest = (core_str_t){text, length};
    while (core_str_split_once(rest, core_str_from_cstr(words), &head, &rest)) count++;
    return count;
}

static bool loopwork_cut_request_has(const char *words) {
    static char text[LOOPSTAGE_TEXT];
    const ports_kfs_t port = simfs_port(&loopwork_cut_stage.readings[0].files);
    size_t length = 0;
    if (port.ops->read_all(port.ctx, core_str_from_cstr("request.json"), text, sizeof text, &length) != PORTS_KFS_OK) return false;
    return looptext_has((core_str_t){text, length}, words);
}

static void a_box_ended_from_outside_is_begun_once_more(ctest_t *test) {
    static const char *const ends[] = {"created:Created", loopwork_cut_dead};
    for (size_t index = 0; index < sizeof ends / sizeof ends[0]; index++) {
        CHECK(test, loopwork_cut_works());
        loopwork_cut_ends(ends[index], "");
        CHECK_EQ_I64(test, loopwork_cut_state(), LOOPBOOK_WORKS);
        CHECK(test, loopstage_did(&loopwork_cut_stage, "ended loop-check-20\nrm /work/check-20\ngone loop-check-20\n"));
        loopwork_cut_rounds(1);
        CHECK_EQ_U64(test, loopwork_cut_stage.counts.checks, 2);
        loopwork_cut_ends(loopwork_cut_green, "CHECKS GREEN: 1\n");
        CHECK_EQ_I64(test, loopwork_cut_state(), LOOPBOOK_READING);
        CHECK_EQ_U64(test, loopwork_cut_count("asks.log", "PERSON"), 0);
        CHECK_EQ_U64(test, loopwork_cut_count("asks.log", "AGAIN #7 run 20: the box of the checks never began or was ended from outside"), 1);
        CHECK(test, loopwork_cut_request_has("\"checks_again\":\"a box of the checks never began"));
        CHECK_EQ_U64(test, loopwork_cut_stage.counts.starts, 1);
    }
}

static void an_end_that_a_patch_can_cause_goes_to_a_person(ctest_t *test) {
    static const char *const ends[] = {"exited:Exited (137) 2 seconds ago", "exited:Exited (143) 2 seconds ago"};
    for (size_t index = 0; index < sizeof ends / sizeof ends[0]; index++) {
        CHECK(test, loopwork_cut_works());
        loopwork_cut_ends(ends[index], "killed\n");
        CHECK_EQ_I64(test, loopwork_cut_state(), LOOPBOOK_ASIDE);
        CHECK_EQ_U64(test, loopwork_cut_stage.counts.checks, 1);
        CHECK_EQ_U64(test, loopwork_cut_count("asks.log", "AGAIN"), 0);
        CHECK_EQ_U64(test, loopwork_cut_count("asks.log", "PERSON"), 1);
    }
}

static void a_plain_green_says_nothing_of_a_second_box(ctest_t *test) {
    CHECK(test, loopwork_cut_works());
    loopwork_cut_ends(loopwork_cut_green, "CHECKS GREEN: 1\n");
    CHECK_EQ_I64(test, loopwork_cut_state(), LOOPBOOK_READING);
    CHECK(test, loopwork_cut_request_has("CHECKS GREEN: 1"));
    CHECK(test, !loopwork_cut_request_has("checks_again"));
}

static void a_box_that_never_began_twice_is_said_so(ctest_t *test) {
    CHECK(test, loopwork_cut_works());
    loopwork_cut_ends("created:Created", "");
    loopwork_cut_rounds(1);
    loopwork_cut_ends("created:Created", "");
    CHECK_EQ_I64(test, loopwork_cut_state(), LOOPBOOK_ASIDE);
    CHECK_EQ_U64(test, loopwork_cut_count("asks.log", "never began or was ended from outside, twice; see whether"), 1);
}

static void a_later_run_has_a_second_box_of_its_own(ctest_t *test) {
    CHECK(test, loopwork_cut_works());
    loopwork_cut_work.anew[0] = LOOPSTAGE_FIRST_RUN - 1;
    loopwork_cut_work.dropping[0] = LOOPSTAGE_FIRST_RUN - 1;
    loopwork_cut_ends(loopwork_cut_dead, "");
    CHECK_EQ_I64(test, loopwork_cut_state(), LOOPBOOK_WORKS);
    CHECK_EQ_U64(test, loopwork_cut_count("asks.log", "AGAIN"), 1);
}

static void the_second_end_from_outside_goes_to_a_person(ctest_t *test) {
    CHECK(test, loopwork_cut_works());
    loopwork_cut_ends(loopwork_cut_dead, "");
    loopwork_cut_rounds(1);
    loopwork_cut_ends(loopwork_cut_dead, "the last word\n");
    CHECK_EQ_I64(test, loopwork_cut_state(), LOOPBOOK_ASIDE);
    CHECK_EQ_U64(test, loopwork_cut_stage.counts.checks, 2);
    CHECK_EQ_U64(test, loopwork_cut_count("asks.log", "ended from outside, twice; the last words: the last word; see"), 1);
    CHECK_EQ_U64(test, loopbook_find(&loopwork_cut_work.book, LOOPSTAGE_ISSUE)->nos, 0);
}

static void a_base_ended_from_outside_is_begun_alone(ctest_t *test) {
    CHECK(test, loopwork_cut_works());
    loopwork_cut_ends(loopwork_cut_red, "CHECKS RED: size\n");
    CHECK_EQ_U64(test, loopwork_cut_stage.counts.bases, 1);
    loopwork_cut_base_ends(loopwork_cut_dead, "");
    CHECK_EQ_I64(test, loopwork_cut_state(), LOOPBOOK_WORKS);
    CHECK_EQ_STR(test, loopwork_cut_stage.check_box, loopwork_cut_red);
    CHECK_EQ_STR(test, loopwork_cut_stage.base_box, "");
    CHECK_EQ_U64(test, loopwork_cut_count("asks.log", "AGAIN #7 run 20: the box of the checks on the base alone never began"), 1);
    loopwork_cut_rounds(1);
    CHECK_EQ_U64(test, loopwork_cut_stage.counts.checks, 1);
    CHECK_EQ_U64(test, loopwork_cut_stage.counts.bases, 2);
    loopwork_cut_base_ends(loopwork_cut_green, "CHECKS GREEN: 1\n");
    CHECK_EQ_I64(test, loopwork_cut_state(), LOOPBOOK_NO);
}

static void a_base_that_cannot_go_begins_no_check(ctest_t *test) {
    CHECK(test, loopwork_cut_works());
    loopwork_cut_ends(loopwork_cut_red, "CHECKS RED: size\n");
    loopwork_cut_stage.tree_stays = true;
    loopwork_cut_base_ends(loopwork_cut_dead, "");
    loopwork_cut_rounds(LOOPWORK_CUT_ROUNDS);
    CHECK_EQ_I64(test, loopwork_cut_state(), LOOPBOOK_WORKS);
    CHECK_EQ_U64(test, loopwork_cut_stage.counts.checks, 1);
    CHECK_EQ_U64(test, loopwork_cut_stage.counts.bases, 1);
    CHECK_EQ_U64(test, loopwork_cut_count("asks.log", "AGAIN"), 1);
    loopwork_cut_stage.tree_stays = false;
    loopwork_cut_rounds(2);
    CHECK_EQ_U64(test, loopwork_cut_stage.counts.checks, 1);
    CHECK_EQ_U64(test, loopwork_cut_stage.counts.bases, 2);
    loopwork_cut_base_ends(loopwork_cut_dead, "");
    CHECK_EQ_I64(test, loopwork_cut_state(), LOOPBOOK_ASIDE);
}

static void the_second_end_of_a_base_from_outside_goes_to_a_person(ctest_t *test) {
    CHECK(test, loopwork_cut_works());
    loopwork_cut_ends(loopwork_cut_dead, "");
    loopwork_cut_rounds(1);
    loopwork_cut_ends(loopwork_cut_red, "CHECKS RED: size\n");
    loopwork_cut_base_ends(loopwork_cut_dead, "");
    CHECK_EQ_I64(test, loopwork_cut_state(), LOOPBOOK_ASIDE);
    CHECK_EQ_U64(test, loopwork_cut_stage.counts.checks, 2);
    CHECK_EQ_U64(test, loopwork_cut_stage.counts.bases, 1);
    CHECK_EQ_U64(test, loopbook_find(&loopwork_cut_work.book, LOOPSTAGE_ISSUE)->nos, 0);
}

static void an_answer_of_the_checks_themselves_is_not_asked_twice(ctest_t *test) {
    static const char *const ends[] = {"exited:Exited (70) 2 seconds ago", "exited:Exited (124) 2 seconds ago", "exited:Exited (2) 2 seconds ago"};
    for (size_t index = 0; index < sizeof ends / sizeof ends[0]; index++) {
        CHECK(test, loopwork_cut_works());
        loopwork_cut_ends(ends[index], "no\n");
        CHECK_EQ_I64(test, loopwork_cut_state(), LOOPBOOK_ASIDE);
        CHECK_EQ_U64(test, loopwork_cut_stage.counts.checks, 1);
    }
}

static void the_second_check_has_its_own_time(ctest_t *test) {
    CHECK(test, loopwork_cut_works());
    loopwork_cut_stage.now += LOOPWORK_CUT_LONG_MS;
    loopwork_cut_ends(loopwork_cut_dead, "");
    loopwork_cut_rounds(1);
    loopwork_cut_stage.now += LOOPWORK_CUT_LONG_MS;
    loopwork_cut_rounds(1);
    CHECK_EQ_U64(test, loopwork_cut_count("alive.json", "do not come to an end"), 0);
}

static void a_box_that_cannot_go_is_not_begun_anew(ctest_t *test) {
    CHECK(test, loopwork_cut_works());
    loopwork_cut_stage.tree_stays = true;
    loopwork_cut_ends(loopwork_cut_dead, "");
    CHECK_EQ_U64(test, loopwork_cut_count("alive.json", "#7: the tree of the checks cannot be thrown away"), 1);
    CHECK_EQ_I64(test, loopwork_cut_state(), LOOPBOOK_WORKS);
    loopwork_cut_stage.tree_stays = false;
    loopwork_cut_rounds(2);
    CHECK_EQ_U64(test, loopwork_cut_stage.counts.checks, 2);
}

static void loopwork_cut_dies_at(ctest_t *test, uint32_t step) {
    CHECK(test, loopwork_cut_works());
    loopwork_cut_stage.disk_gb = -1;
    loopwork_cut_stage.dies_at = loopwork_cut_stage.steps + step;
    loopwork_cut_rounds(2);
    CHECK(test, loopstage_revive(&loopwork_cut_stage) && loopwork_cut_open());
    loopwork_cut_rounds(2);
    loopwork_cut_stage.disk_gb = 100;
    loopwork_cut_rounds(LOOPWORK_CUT_ROUNDS);
    CHECK_EQ_I64(test, loopwork_cut_state(), LOOPBOOK_ASIDE);
    CHECK_EQ_U64(test, loopwork_cut_stage.counts.checks, 1);
    CHECK_EQ_STR(test, loopwork_cut_stage.check_box, "");
}

static void loopwork_cut_dies_after(ctest_t *test, uint32_t before) {
    for (uint32_t step = 1; step <= LOOPWORK_CUT_STEPS; step++) loopwork_cut_dies_at(test, before + step);
}

static void a_loop_killed_early_on_a_short_disk_checks_nothing_twice(ctest_t *test) {
    loopwork_cut_dies_after(test, 0);
}

static void a_loop_killed_later_on_a_short_disk_checks_nothing_twice(ctest_t *test) {
    loopwork_cut_dies_after(test, LOOPWORK_CUT_STEPS);
}

static void a_loop_killed_after_a_short_disk_checks_nothing_twice(ctest_t *test) {
    loopwork_cut_dies_after(test, 2u * LOOPWORK_CUT_STEPS);
}

static void a_box_gone_though_refused_counts_as_gone(ctest_t *test) {
    CHECK(test, loopwork_cut_works());
    loopwork_cut_stage.drop_refused = true;
    loopwork_cut_ends(loopwork_cut_dead, "");
    loopwork_cut_stage.drop_refused = false;
    loopwork_cut_stage.check_box = "";
    loopwork_cut_rounds(1);
    CHECK_EQ_U64(test, loopwork_cut_stage.counts.checks, 2);
    loopwork_cut_ends(loopwork_cut_dead, "");
    CHECK_EQ_I64(test, loopwork_cut_state(), LOOPBOOK_ASIDE);
    CHECK_EQ_U64(test, loopwork_cut_stage.counts.checks, 2);
}

static void a_disk_full_to_the_last_byte_is_told_once(ctest_t *test) {
    const simfs_fault_t full = {.kind = SIMFS_FAULT_NO_SPACE};
    CHECK(test, loopwork_cut_works());
    CHECK(test, simfs_fault(&loopwork_cut_stage.home.files, &full));
    loopwork_cut_stage.disk_gb = -1;
    loopwork_cut_stage.full_until_drop = true;
    loopwork_cut_rounds(1);
    CHECK_EQ_I64(test, loopwork_cut_state(), LOOPBOOK_ASIDE);
    loopwork_cut_stage.disk_gb = 100;
    loopwork_cut_rounds(LOOPWORK_CUT_ROUNDS);
    CHECK_EQ_U64(test, loopwork_cut_stage.counts.checks, 1);
    CHECK_EQ_U64(test, loopwork_cut_count("asks.log", "PERSON"), 1);
}

static void a_list_that_fails_is_not_taken_as_clean(ctest_t *test) {
    CHECK(test, loopwork_cut_works());
    loopwork_cut_ends(loopwork_cut_green, "CHECKS GREEN: 1\n");
    loopwork_cut_stage.list_refused = true;
    loopwork_cut_rounds(1);
    CHECK_EQ_U64(test, loopwork_cut_count("alive.json", "the boxes of the checks cannot be listed"), 1);
}

static void each_tree_that_stays_is_named_once(ctest_t *test) {
    static const char *const nine = "exited 30\nexited 31\nexited 32\nexited 33\nexited 34\nexited 35\nexited 36\nexited 37\nexited 38\n";
    CHECK(test, loopwork_cut_works());
    loopwork_cut_stage.all_trees_stay = true;
    loopwork_cut_stage.strange_box = nine;
    loopwork_cut_rounds(LOOPWORK_CUT_MOST);
    CHECK_EQ_U64(test, loopwork_cut_count("asks.log", "CLEAN run 3"), LOOPWORK_CUT_NINE);
    CHECK_EQ_U64(test, loopwork_cut_count("asks.log", "CLEAN run 30: the tree of the checks cannot be thrown away: Permission denied\n"), 1);
    CHECK_EQ_U64(test, loopwork_cut_count("asks.log", "CLEAN run 38: "), 1);
    CHECK(test, loopstage_did(&loopwork_cut_stage, "kept /work/base-30\nended loop-check-31\nkept /work/check-31\n"));
}

static void the_tree_of_the_patch_alone_is_said_too(ctest_t *test) {
    CHECK(test, loopwork_cut_works());
    loopwork_cut_stage.patch_tree_stays = true;
    loopwork_cut_ends(loopwork_cut_green, "CHECKS GREEN: 1\n");
    loopwork_cut_rounds(1);
    CHECK(test, loopstage_did(&loopwork_cut_stage, "rm /work/base-20\ngone loop-base-20\n"));
    CHECK_EQ_U64(test, loopwork_cut_count("alive.json", "clean-up: the tree of the checks cannot be thrown away"), 1);
    CHECK_EQ_U64(test, loopwork_cut_count("asks.log", "CLEAN run 20: "), 1);
}

static void a_box_that_does_not_end_keeps_its_tree(ctest_t *test) {
    CHECK(test, loopwork_cut_works());
    loopwork_cut_stage.stop_box_refused = true;
    loopwork_cut_ends(loopwork_cut_green, "CHECKS GREEN: 1\n");
    loopwork_cut_rounds(1);
    CHECK_EQ_STR(test, loopwork_cut_stage.check_box, loopwork_cut_green);
    CHECK_EQ_U64(test, loopwork_cut_count("alive.json", "clean-up: the box of the checks cannot be thrown away"), 1);
}

static void the_reason_why_a_check_waits_is_said(ctest_t *test) {
    CHECK(test, loopwork_cut_works());
    loopwork_cut_work.conf.number[LOOPCONF_DISK_FLOOR] = LOOPWORK_CUT_FLOOR_GB;
    loopwork_cut_stage.disk_gb = LOOPWORK_CUT_FLOOR_GB + LOOPWORK_CUT_NINE;
    loopwork_cut_ends(loopwork_cut_red, "CHECKS RED: size\n");
    CHECK_EQ_U64(test, loopwork_cut_stage.counts.bases, 0);
    CHECK_EQ_U64(test, loopwork_cut_count("alive.json", "wait for their checks: 1 (the disk has less than 10 GB above its floor)"), 1);
    loopwork_cut_stage.disk_gb = LOOPWORK_CUT_FLOOR_GB - 1;
    loopwork_cut_rounds(1);
    CHECK_EQ_U64(test, loopwork_cut_count("alive.json", "wait for their checks: 1 (the disk is below its floor)"), 1);
    loopwork_cut_stage.disk_gb = LOOPWORK_CUT_FLOOR_GB + LOOPWORK_CUT_NINE + 1;
    loopwork_cut_stage.memory_is_short = true;
    loopwork_cut_rounds(1);
    CHECK_EQ_U64(test, loopwork_cut_count("alive.json", "wait for their checks: 1 (the memory is below its floor)"), 1);
    loopwork_cut_stage.memory_is_short = false;
    loopwork_cut_stage.strange_box = "running 20\n";
    loopwork_cut_rounds(1);
    CHECK_EQ_U64(test, loopwork_cut_count("alive.json", "wait for their checks: 1 (another check is at work)"), 1);
    loopwork_cut_stage.strange_box = NULL;
    looptext_fit(loopwork_cut_work.book.halt, sizeof loopwork_cut_work.book.halt, core_str_from_cstr("three in a row"));
    loopwork_cut_rounds(1);
    CHECK_EQ_U64(test, loopwork_cut_count("alive.json", "wait for their checks: 1 (the loop is stopped)"), 1);
    loopwork_cut_work.book.halt[0] = '\0';
    loopwork_cut_rounds(1);
    CHECK_EQ_U64(test, loopwork_cut_stage.counts.bases, 1);
}

static void a_short_disk_ends_a_check_without_its_old_words(ctest_t *test) {
    CHECK(test, loopwork_cut_works());
    loopwork_cut_ends(loopwork_cut_red, "CHECKS RED: size\n");
    loopwork_cut_stage.disk_gb = -1;
    loopwork_cut_rounds(1);
    CHECK_EQ_I64(test, loopwork_cut_state(), LOOPBOOK_ASIDE);
    CHECK_EQ_STR(test, loopwork_cut_work.box.said, "");
}

static void a_box_has_both_mirrors_and_a_small_log(ctest_t *test) {
    static const char *const words[] = {"\n--volume=/mirror:/run/mirror:ro\n",
                                        "\n--volume=/gates:/run/gate-mirror:ro\n", "\n--log-opt=max-size=4m\n", "\n--init\n"};
    CHECK(test, loopwork_cut_works());
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        CHECK(test, looptext_has(core_str_from_cstr(loopwork_cut_stage.check_command), words[index]));
    }
}

CTEST_SUITE("loopwork_cut", {"a_box_ended_from_outside_is_begun_once_more", a_box_ended_from_outside_is_begun_once_more},
            {"an_end_that_a_patch_can_cause_goes_to_a_person", an_end_that_a_patch_can_cause_goes_to_a_person},
            {"a_plain_green_says_nothing_of_a_second_box", a_plain_green_says_nothing_of_a_second_box},
            {"a_box_that_never_began_twice_is_said_so", a_box_that_never_began_twice_is_said_so},
            {"a_later_run_has_a_second_box_of_its_own", a_later_run_has_a_second_box_of_its_own},
            {"the_second_end_from_outside_goes_to_a_person", the_second_end_from_outside_goes_to_a_person},
            {"a_base_ended_from_outside_is_begun_alone", a_base_ended_from_outside_is_begun_alone},
            {"a_base_that_cannot_go_begins_no_check", a_base_that_cannot_go_begins_no_check},
            {"the_second_end_of_a_base_from_outside_goes_to_a_person", the_second_end_of_a_base_from_outside_goes_to_a_person},
            {"an_answer_of_the_checks_themselves_is_not_asked_twice", an_answer_of_the_checks_themselves_is_not_asked_twice},
            {"the_second_check_has_its_own_time", the_second_check_has_its_own_time},
            {"a_box_that_cannot_go_is_not_begun_anew", a_box_that_cannot_go_is_not_begun_anew},
            {"a_loop_killed_early_on_a_short_disk_checks_nothing_twice", a_loop_killed_early_on_a_short_disk_checks_nothing_twice},
            {"a_loop_killed_later_on_a_short_disk_checks_nothing_twice", a_loop_killed_later_on_a_short_disk_checks_nothing_twice},
            {"a_loop_killed_after_a_short_disk_checks_nothing_twice", a_loop_killed_after_a_short_disk_checks_nothing_twice},
            {"a_box_gone_though_refused_counts_as_gone", a_box_gone_though_refused_counts_as_gone},
            {"a_disk_full_to_the_last_byte_is_told_once", a_disk_full_to_the_last_byte_is_told_once},
            {"a_list_that_fails_is_not_taken_as_clean", a_list_that_fails_is_not_taken_as_clean},
            {"each_tree_that_stays_is_named_once", each_tree_that_stays_is_named_once},
            {"the_tree_of_the_patch_alone_is_said_too", the_tree_of_the_patch_alone_is_said_too},
            {"a_box_that_does_not_end_keeps_its_tree", a_box_that_does_not_end_keeps_its_tree},
            {"the_reason_why_a_check_waits_is_said", the_reason_why_a_check_waits_is_said},
            {"a_short_disk_ends_a_check_without_its_old_words", a_short_disk_ends_a_check_without_its_old_words},
            {"a_box_has_both_mirrors_and_a_small_log", a_box_has_both_mirrors_and_a_small_log})
