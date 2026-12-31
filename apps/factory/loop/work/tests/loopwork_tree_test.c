#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum { LOOPWORK_TREE_ROUNDS = 6, LOOPWORK_TREE_ROUND_MS = 1000, LOOPWORK_TREE_LITTLE_GB = 9 };

static const char loopwork_tree_settings[] = "\"check_image\":\"box@sha256:1\",\"check_tools\":\"/tools/one\",\"gate_mirror\":\"/gates\",\"check_minutes\":7";
static const char loopwork_tree_red[] = "exited:Exited (1) 2 seconds ago";
static const char loopwork_tree_green[] = "exited:Exited (0) 2 seconds ago";
static loopwork loopwork_tree_work;
static loopstage loopwork_tree_stage;

static loopbook_state loopwork_tree_state(void) {
    const loopbook_ticket *ticket = loopbook_find(&loopwork_tree_work.book, LOOPSTAGE_ISSUE);
    return ticket != NULL ? ticket->state : LOOPBOOK_NEW;
}

static void loopwork_tree_rounds(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) {
        loopwork_tree_stage.now += LOOPWORK_TREE_ROUND_MS;
        loopwork_round(&loopwork_tree_work);
    }
}

static bool loopwork_tree_begin(void) {
    loopwork *work = &loopwork_tree_work;
    memset(work, 0, sizeof *work);
    loopstage_init(&loopwork_tree_stage);
    loopstage_add_settings(&loopwork_tree_stage, loopwork_tree_settings);
    return loopwork_open(work, &loopwork_tree_stage.world) && loopwork_read_settings(work) && loopwork_read_journal(work, true);
}

static bool loopwork_tree_works(void) {
    if (!loopwork_tree_begin()) return false;
    loopwork_tree_rounds(LOOPWORK_TREE_ROUNDS);
    loopwork_tree_stage.places = 0;
    return loopwork_tree_stage.counts.checks == 1 && loopwork_tree_state() == LOOPBOOK_WORKS;
}

static void loopwork_tree_ends(const char *box, const char *said) {
    loopwork_tree_stage.check_box = box;
    loopwork_tree_stage.check_said = said;
    loopwork_tree_rounds(1);
}

static uint32_t loopwork_tree_count(const char *name, const char *words) {
    static char text[LOOPSTAGE_TEXT];
    const ports_kfs_t port = simfs_port(&loopwork_tree_stage.home.files);
    size_t length = 0;
    uint32_t count = 0;
    core_str_t rest;
    core_str_t head;
    if (port.ops->read_all(port.ctx, core_str_from_cstr(name), (ports_room_t){text, sizeof text}, &length) != PORTS_KFS_OK) return 0;
    rest = (core_str_t){text, length};
    while (core_str_split_once(rest, core_str_from_cstr(words), &head, &rest)) count++;
    return count;
}

static void loopwork_tree_stop(const char *words) {
    const ports_kfs_t home = simfs_port(&loopwork_tree_stage.home.files);
    if (words[0] == '\0') (void)home.ops->remove(home.ctx, core_str_from_cstr("STOP"));
    else loopstage_put(&loopwork_tree_stage, "STOP", words);
}

static void a_check_starts_in_a_new_tree(ctest_t *test) {
    CHECK(test, loopwork_tree_works());
    CHECK(test, loopstage_did(&loopwork_tree_stage, "rm /work/check-20\ngone loop-check-20\nmake /work/check-20/repo/gate/toolchains/prefetched\n"
                                                    "make /work/check-20/cache\nrun patch\n"));
    loopwork_tree_ends(loopwork_tree_red, "CHECKS RED: size\n");
    CHECK(test, loopstage_did(&loopwork_tree_stage, "rm /work/base-20\ngone loop-base-20\nmake /work/base-20/repo/gate/toolchains/prefetched\n"
                                                    "make /work/base-20/cache\nrun base\n"));
}

static void the_box_goes_after_its_tree(ctest_t *test) {
    CHECK(test, loopwork_tree_works());
    loopwork_tree_ends(loopwork_tree_green, "CHECKS GREEN: 1\n");
    CHECK(test, !loopstage_did(&loopwork_tree_stage, "ended"));
    loopwork_tree_rounds(1);
    CHECK(test, loopstage_did(&loopwork_tree_stage, "ended loop-check-20\nrm /work/check-20\ngone loop-check-20\nrm /work/base-20\ngone loop-base-20\n"));
}

static void a_tree_without_the_right_to_write_is_opened(ctest_t *test) {
    CHECK(test, loopwork_tree_works());
    loopwork_tree_stage.tree_is_shut = true;
    loopwork_tree_ends(loopwork_tree_green, "CHECKS GREEN: 1\n");
    loopwork_tree_rounds(1);
    CHECK(test, loopstage_did(&loopwork_tree_stage, "kept /work/check-20\nopen /work/check-20\nrm /work/check-20\ngone loop-check-20\n"));
    CHECK_EQ_U64(test, loopwork_tree_count("alive.json", "cannot be thrown away"), 0);
}

static void a_tree_that_stays_is_said_until_it_is_gone(ctest_t *test) {
    static const char line[] = "CLEAN run 20: the tree of the checks cannot be thrown away: Permission denied\n";
    CHECK(test, loopwork_tree_works());
    loopwork_tree_stage.tree_stays = true;
    loopwork_tree_stage.strange_box = "exited 30\nexited 31\n";
    loopwork_tree_ends(loopwork_tree_green, "CHECKS GREEN: 1\n");
    for (uint32_t round = 0; round < LOOPWORK_TREE_ROUNDS; round++) {
        loopwork_tree_rounds(1);
        CHECK_EQ_U64(test, loopwork_tree_count("alive.json", "clean-up: the tree of the checks cannot be thrown away"), 1);
    }
    CHECK_EQ_U64(test, loopwork_tree_count("asks.log", line), 1);
    CHECK_EQ_STR(test, loopwork_tree_stage.check_box, loopwork_tree_green);
    CHECK(test, loopstage_did(&loopwork_tree_stage, "kept /work/base-20\nended loop-check-30\nrm /work/check-30\n"));
    CHECK(test, loopstage_did(&loopwork_tree_stage, "rm /work/base-31\ngone loop-base-31\n"));
    loopwork_tree_stage.tree_stays = false;
    loopwork_tree_stage.strange_box = NULL;
    loopwork_tree_rounds(1);
    CHECK_EQ_STR(test, loopwork_tree_stage.check_box, "");
    CHECK_EQ_U64(test, loopwork_tree_count("alive.json", "cannot be thrown away"), 0);
    CHECK_EQ_U64(test, loopwork_tree_count("asks.log", "CLEAN"), 1);
}

static void boxes_that_cannot_be_listed_start_none(ctest_t *test) {
    CHECK(test, loopwork_tree_begin());
    loopwork_tree_stage.list_refused = true;
    loopwork_tree_rounds(LOOPWORK_TREE_ROUNDS);
    CHECK_EQ_U64(test, loopwork_tree_stage.counts.checks, 0);
    CHECK(test, loopwork_tree_count("alive.json", "the boxes of the checks cannot be listed") > 0);
    CHECK_EQ_U64(test, loopwork_tree_count("asks.log", "CLEAN"), 0);
    loopwork_tree_stage.list_refused = false;
    loopwork_tree_rounds(2);
    CHECK_EQ_U64(test, loopwork_tree_stage.counts.checks, 1);
}

static void the_base_does_not_begin_while_the_loop_is_stopped(ctest_t *test) {
    CHECK(test, loopwork_tree_works());
    loopwork_tree_stop("later");
    loopwork_tree_ends(loopwork_tree_red, "CHECKS RED: size\n");
    CHECK_EQ_U64(test, loopwork_tree_stage.counts.bases, 0);
    loopwork_tree_stop("");
    loopwork_tree_stage.memory_is_short = true;
    loopwork_tree_rounds(1);
    CHECK_EQ_U64(test, loopwork_tree_stage.counts.bases, 0);
    loopwork_tree_stage.memory_is_short = false;
    loopwork_tree_rounds(1);
    CHECK_EQ_U64(test, loopwork_tree_stage.counts.bases, 1);
}

static void no_answer_is_no_failure(ctest_t *test) {
    CHECK(test, loopwork_tree_works());
    loopwork_tree_ends("exited:Exited (70) 2 seconds ago", "check-box: the tree of the checks cannot be made: the base\n");
    CHECK_EQ_I64(test, loopwork_tree_state(), LOOPBOOK_ASIDE);
    CHECK_EQ_U64(test, loopwork_tree_count("asks.log", "the last words: check-box: the tree of the checks cannot be made: the base; see"), 1);
    for (uint32_t index = 0; index < loopwork_tree_work.book.results; index++) CHECK(test, !loopwork_tree_work.book.bad[index]);
}

static void a_check_ends_when_the_disk_falls_below_its_floor(ctest_t *test) {
    CHECK(test, loopwork_tree_works());
    loopwork_tree_stage.disk_gb = 0;
    loopwork_tree_rounds(1);
    CHECK_EQ_I64(test, loopwork_tree_state(), LOOPBOOK_WORKS);
    loopwork_tree_stage.disk_gb = -1;
    loopwork_tree_rounds(1);
    CHECK_EQ_I64(test, loopwork_tree_state(), LOOPBOOK_ASIDE);
    CHECK(test, loopstage_did(&loopwork_tree_stage, "run patch\nended loop-check-20\nrm /work/check-20\ngone loop-check-20\n"));
    CHECK_EQ_U64(test, loopwork_tree_count("asks.log", "PERSON #7 run 20: the disk fell below its floor, so the checks were ended without an answer; see"), 1);
    CHECK_EQ_U64(test, loopwork_tree_count("asks.log", "READ"), 0);
    CHECK_EQ_U64(test, loopbook_find(&loopwork_tree_work.book, LOOPSTAGE_ISSUE)->nos, 0);
}

static void the_base_ends_too_when_the_disk_is_short(ctest_t *test) {
    CHECK(test, loopwork_tree_works());
    loopwork_tree_ends(loopwork_tree_red, "CHECKS RED: size\n");
    CHECK_EQ_U64(test, loopwork_tree_stage.counts.bases, 1);
    loopwork_tree_stage.disk_gb = -1;
    loopwork_tree_rounds(1);
    CHECK_EQ_I64(test, loopwork_tree_state(), LOOPBOOK_ASIDE);
    CHECK(test, loopstage_did(&loopwork_tree_stage, "ended loop-base-20\nrm /work/base-20\ngone loop-base-20\n"));
    CHECK_EQ_U64(test, loopbook_find(&loopwork_tree_work.book, LOOPSTAGE_ISSUE)->nos, 0);
}

static void a_check_needs_room_above_the_floor(ctest_t *test) {
    CHECK(test, loopwork_tree_begin());
    loopwork_tree_stage.disk_gb = LOOPWORK_TREE_LITTLE_GB;
    loopwork_tree_rounds(LOOPWORK_TREE_ROUNDS);
    CHECK_EQ_U64(test, loopwork_tree_stage.counts.starts, 1);
    CHECK_EQ_U64(test, loopwork_tree_stage.counts.checks, 0);
    loopwork_tree_stage.disk_gb++;
    loopwork_tree_rounds(1);
    CHECK_EQ_U64(test, loopwork_tree_stage.counts.checks, 1);
}

static void switched_off_docker_is_not_asked(ctest_t *test) {
    CHECK(test, loopwork_tree_works());
    CHECK(test, loopwork_tree_stage.lists > 0);
    loopwork_tree_work.conf.check_image.len = 0;
    loopwork_tree_stage.lists = 0;
    loopwork_tree_rounds(LOOPWORK_TREE_ROUNDS);
    CHECK_EQ_U64(test, loopwork_tree_stage.lists, 0);
}

CTEST_SUITE("loopwork_tree", {"a_check_starts_in_a_new_tree", a_check_starts_in_a_new_tree},
            {"the_box_goes_after_its_tree", the_box_goes_after_its_tree},
            {"a_tree_without_the_right_to_write_is_opened", a_tree_without_the_right_to_write_is_opened},
            {"a_tree_that_stays_is_said_until_it_is_gone", a_tree_that_stays_is_said_until_it_is_gone},
            {"boxes_that_cannot_be_listed_start_none", boxes_that_cannot_be_listed_start_none},
            {"the_base_does_not_begin_while_the_loop_is_stopped", the_base_does_not_begin_while_the_loop_is_stopped},
            {"no_answer_is_no_failure", no_answer_is_no_failure},
            {"a_check_ends_when_the_disk_falls_below_its_floor", a_check_ends_when_the_disk_falls_below_its_floor},
            {"the_base_ends_too_when_the_disk_is_short", the_base_ends_too_when_the_disk_is_short},
            {"a_check_needs_room_above_the_floor", a_check_needs_room_above_the_floor},
            {"switched_off_docker_is_not_asked", switched_off_docker_is_not_asked})
