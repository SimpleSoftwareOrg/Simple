#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum { LOOPWORK_CHECK_ROUNDS = 6, LOOPWORK_CHECK_ROUND_MS = 1000, LOOPWORK_CHECK_REFUSALS = 3, LOOPWORK_CHECK_LONG = 5000 };

static const char loopwork_check_settings[] = "\"check_image\":\"box@sha256:1\",\"check_tools\":\"/tools/one\",\"check_minutes\":7";
static const char loopwork_check_red[] =
    "3 files differ from base\nscenarios: exit 0 | 681 of 681\nsize dock: exit 1 | over\n    gz_bytes 6667 of 6656\nCHECKS RED: size dock\n";
static loopwork loopwork_check_work;
static loopstage loopwork_check_stage;

static loopbook_state loopwork_check_state(void) {
    const loopbook_ticket *ticket = loopbook_find(&loopwork_check_work.book, LOOPSTAGE_ISSUE);
    return ticket != NULL ? ticket->state : LOOPBOOK_NEW;
}

static bool loopwork_check_open(void) {
    loopwork *work = &loopwork_check_work;
    memset(work->wait, 0, sizeof work->wait);
    memset(work->looked_ms, 0, sizeof work->looked_ms);
    return loopwork_open(work, &loopwork_check_stage.world) && loopwork_read_settings(work) && loopwork_read_journal(work, true);
}

static void loopwork_check_rounds(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) {
        loopwork_check_stage.now += LOOPWORK_CHECK_ROUND_MS;
        loopwork_round(&loopwork_check_work);
    }
}

static bool loopwork_check_begin(void) {
    loopstage_init(&loopwork_check_stage);
    loopstage_add_settings(&loopwork_check_stage, loopwork_check_settings);
    return loopwork_check_open();
}

static loopbook_state loopwork_check_ends(const char *box, const char *said) {
    loopwork_check_stage.check_box = box;
    loopwork_check_stage.check_said = said;
    loopwork_check_stage.places = 0;
    loopwork_check_rounds(1);
    return loopwork_check_state();
}

static bool loopwork_check_has(loopstage_files *files, const char *name, const char *words) {
    static char text[LOOPSTAGE_TEXT];
    const ports_kfs_t port = simfs_port(&files->files);
    size_t length = 0;
    if (port.ops->read_all(port.ctx, core_str_from_cstr(name), text, sizeof text, &length) != PORTS_KFS_OK) return false;
    return looptext_has((core_str_t){text, length}, words);
}

static bool loopwork_check_was_said(const char *words) {
    return looptext_has(core_str_from_cstr(loopwork_check_stage.check_command), words);
}

static bool loopwork_check_base_was_said(const char *words) {
    return looptext_has(core_str_from_cstr(loopwork_check_stage.base_command), words);
}

static void a_reader_is_asked_only_after_green_checks(ctest_t *test) {
    CHECK(test, loopwork_check_begin());
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_I64(test, loopwork_check_state(), LOOPBOOK_WORKS);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 1);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.clears, 0);
    CHECK_EQ_I64(test, loopwork_check_ends("exited:Exited (0) 2 seconds ago", "size dock: exit 0 | 6640 of 6656\nCHECKS GREEN: 1\n"), LOOPBOOK_READING);
    CHECK(test, loopwork_check_has(&loopwork_check_stage.readings[0], "request.json", "size dock: exit 0 | 6640 of 6656"));
    loopwork_check_rounds(1);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.bases, 0);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.drops, 2);
}

static loopbook_state loopwork_check_base_ends(const char *box, const char *said) {
    loopwork_check_stage.base_box = box;
    loopwork_check_stage.base_said = said;
    loopwork_check_rounds(1);
    return loopwork_check_state();
}

static void red_checks_go_back_when_the_base_is_green(ctest_t *test) {
    CHECK(test, loopwork_check_begin());
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_I64(test, loopwork_check_ends("exited:Exited (1) 2 seconds ago", loopwork_check_red), LOOPBOOK_WORKS);
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_I64(test, loopwork_check_state(), LOOPBOOK_WORKS);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.bases, 1);
    CHECK_EQ_I64(test, loopwork_check_base_ends("exited:Exited (0) 1 second ago", "all: exit 0 | 9 of 9\nCHECKS GREEN: 1\n"), LOOPBOOK_NO);
    CHECK(test, loopwork_check_has(&loopwork_check_stage.home, "journal.jsonl", "gz_bytes 6667 of 6656\\u000aCHECKS RED: size dock"));
    CHECK(test, !loopwork_check_has(&loopwork_check_stage.home, "journal.jsonl", "681 of 681"));
    CHECK(test, !loopwork_check_has(&loopwork_check_stage.home, "asks.log", "READ"));
    CHECK_EQ_U64(test, loopbook_find(&loopwork_check_work.book, LOOPSTAGE_ISSUE)->nos, 1);
}

static void a_base_that_is_not_green_goes_to_a_person(ctest_t *test) {
    static const char *const boxes[] = {"exited:Exited (1) 1 second ago", "exited:Exited (0) 1 second ago", "exited:Exited (124) 1 second ago",
                                        "created:Created"};
    static const char *const said[] = {"CHECKS RED: the runner does not build\n", "", "", ""};
    for (size_t index = 0; index < sizeof boxes / sizeof boxes[0]; index++) {
        CHECK(test, loopwork_check_begin());
        loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
        (void)loopwork_check_ends("exited:Exited (1) 2 seconds ago", loopwork_check_red);
        CHECK_EQ_I64(test, loopwork_check_base_ends(boxes[index], said[index]), LOOPBOOK_ASIDE);
        CHECK(test, loopwork_check_has(&loopwork_check_stage.home, "asks.log", "PERSON"));
        CHECK_EQ_U64(test, loopbook_find(&loopwork_check_work.book, LOOPSTAGE_ISSUE)->nos, 0);
    }
}

static void the_base_stands_alone_in_its_box(ctest_t *test) {
    static const char *const words[] = {"--network=none\n", "--volume=/runs/20:/run/clone:ro\n", "/base-20/repo:/work/repo\n", "/base-20/cache:/cache\n",
                                        "\ncheck\n420\nbase\n"};
    CHECK(test, loopwork_check_begin());
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    (void)loopwork_check_ends("exited:Exited (1) 2 seconds ago", loopwork_check_red);
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) CHECK(test, loopwork_check_base_was_said(words[index]));
}

static void a_long_red_line_is_cut_and_the_names_stay(ctest_t *test) {
    static char said[LOOPWORK_CHECK_LONG + 64];
    memset(said, 'x', LOOPWORK_CHECK_LONG);
    memcpy(said + LOOPWORK_CHECK_LONG, "\nCHECKS RED: size dock\n", sizeof "\nCHECKS RED: size dock\n");
    CHECK(test, loopwork_check_begin());
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    (void)loopwork_check_ends("exited:Exited (1) 2 seconds ago", said);
    CHECK_EQ_I64(test, loopwork_check_base_ends("exited:Exited (0) 1 second ago", "CHECKS GREEN: 1\n"), LOOPBOOK_NO);
    CHECK(test, loopwork_check_has(&loopwork_check_stage.home, "journal.jsonl", "xxx\\u000aCHECKS RED: size dock"));
}

static void a_box_is_thrown_away_also_while_it_works(ctest_t *test) {
    CHECK(test, loopwork_check_begin());
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    (void)loopwork_check_ends("exited:Exited (137) 1 second ago", "");
    loopwork_check_stage.check_box = "running:Up 3 seconds";
    loopwork_check_stage.drop_refused = true;
    loopwork_check_rounds(2);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.clears, 0);
    CHECK(test, !loopwork_check_has(&loopwork_check_stage.home, "journal.jsonl", "tidied"));
    loopwork_check_stage.drop_refused = false;
    loopwork_check_rounds(2);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.drops, 2);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.clears, 1);
}

static void checks_without_an_end_are_no_green(ctest_t *test) {
    static const char *const boxes[] = {"exited:Exited (0) 1 second ago", "exited:Exited (1) 1 second ago", "exited:Exited (124) 1 second ago",
                                        "exited:Exited (137) 1 second ago", "exited:Exited (137) 1 second ago", "created:Created", "dead:Dead"};
    static const char *const said[] = {"", "CHECKS GREEN: 3\nmore\n", "CHECKS GREEN: 3\n", "CHECKS GREEN: 3\n",
                                       "CHECKS RED: size\n", "", "CHECKS GREEN: 3\n"};
    for (size_t index = 0; index < sizeof boxes / sizeof boxes[0]; index++) {
        CHECK(test, loopwork_check_begin());
        loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
        CHECK_EQ_I64(test, loopwork_check_ends(boxes[index], said[index]), LOOPBOOK_ASIDE);
        CHECK(test, loopwork_check_has(&loopwork_check_stage.home, "asks.log", "PERSON"));
        CHECK(test, !loopwork_check_has(&loopwork_check_stage.home, "asks.log", "READ"));
    }
}

static void a_box_that_cannot_start_is_tried_again(ctest_t *test) {
    CHECK(test, loopwork_check_begin());
    loopwork_check_stage.check_refused = true;
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_I64(test, loopwork_check_state(), LOOPBOOK_WORKS);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 0);
    loopwork_check_stage.check_refused = false;
    loopwork_check_rounds(LOOPWORK_CHECK_REFUSALS);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 1);
}

static void the_box_has_no_network_no_login_and_the_script_of_the_base(ctest_t *test) {
    static const char *const words[] = {"--network=none\n", "--user=1000:1000\n", "--read-only\n", "--cap-drop=ALL\n",
                                        "--security-opt=no-new-privileges\n", "--memory=10g\n", "--volume=/runs/20:/work/repo\n",
                                        "--volume=/runs/../cache/20:/cache\n", "--volume=/tools/one:/work/repo/gate/toolchains/prefetched:ro\n",
                                        "check-20.sh:/work/repo/.github/factory/check.sh:ro\n", "box@sha256:1\n-c\n", "\ncheck\n420\nbase\n"};
    uint32_t volumes = 0;
    core_str_t rest;
    core_str_t line;
    CHECK(test, loopwork_check_begin());
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) CHECK(test, loopwork_check_was_said(words[index]));
    rest = core_str_from_cstr(loopwork_check_stage.check_command);
    while (looptext_line(&rest, &line)) volumes += looptext_begins(line, "--volume=") ? 1u : 0u;
    CHECK_EQ_U64(test, volumes, 4);
    CHECK(test, !loopwork_check_was_said("login") && !loopwork_check_was_said("--privileged"));
}

static void without_the_script_or_the_settings_a_reader_is_asked_at_once(ctest_t *test) {
    CHECK(test, loopwork_check_begin());
    loopwork_check_stage.base_has_no_check = true;
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_I64(test, loopwork_check_state(), LOOPBOOK_READING);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 0);
    loopstage_init(&loopwork_check_stage);
    CHECK(test, loopwork_check_open());
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_I64(test, loopwork_check_state(), LOOPBOOK_READING);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks + loopwork_check_stage.counts.drops, 0);
}

static void a_loop_that_begins_again_finds_its_box(ctest_t *test) {
    CHECK(test, loopwork_check_begin());
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK(test, loopwork_check_open());
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 1);
    CHECK_EQ_I64(test, loopwork_check_state(), LOOPBOOK_WORKS);
}

CTEST_SUITE("loopwork_check", {"a_reader_is_asked_only_after_green_checks", a_reader_is_asked_only_after_green_checks},
            {"red_checks_go_back_when_the_base_is_green", red_checks_go_back_when_the_base_is_green},
            {"a_base_that_is_not_green_goes_to_a_person", a_base_that_is_not_green_goes_to_a_person},
            {"the_base_stands_alone_in_its_box", the_base_stands_alone_in_its_box},
            {"a_long_red_line_is_cut_and_the_names_stay", a_long_red_line_is_cut_and_the_names_stay},
            {"a_box_is_thrown_away_also_while_it_works", a_box_is_thrown_away_also_while_it_works},
            {"checks_without_an_end_are_no_green", checks_without_an_end_are_no_green},
            {"a_box_that_cannot_start_is_tried_again", a_box_that_cannot_start_is_tried_again},
            {"the_box_has_no_network_no_login_and_the_script_of_the_base", the_box_has_no_network_no_login_and_the_script_of_the_base},
            {"without_the_script_or_the_settings_a_reader_is_asked_at_once", without_the_script_or_the_settings_a_reader_is_asked_at_once},
            {"a_loop_that_begins_again_finds_its_box", a_loop_that_begins_again_finds_its_box})
