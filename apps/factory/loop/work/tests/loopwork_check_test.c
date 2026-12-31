#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum { LOOPWORK_CHECK_ROUNDS = 6, LOOPWORK_CHECK_ROUND_MS = 1000, LOOPWORK_CHECK_REFUSALS = 3, LOOPWORK_CHECK_LONG = 5000 };

static const char loopwork_check_settings[] = "\"check_image\":\"box@sha256:1\",\"check_tools\":\"/tools/one\",\"gate_mirror\":\"/gates\",\"check_minutes\":7";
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
    if (port.ops->read_all(port.ctx, core_str_from_cstr(name), (ports_room_t){text, sizeof text}, &length) != PORTS_KFS_OK) return false;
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
    CHECK_EQ_U64(test, loopwork_check_stage.counts.drops, 3);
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
                                        "paused:Up 3 seconds (Paused)"};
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
    static const char *const words[] = {"--network=none\n", "--volume=/gates:/run/gate-mirror:ro\n", "/base-20/repo:/work/repo\n", "/base-20/cache:/cache\n",
                                        ":/run/patch:ro\n", "\ncheck\n420\nbase\nbase\n"};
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
    CHECK(test, loopwork_check_has(&loopwork_check_stage.home, "alive.json", "cannot be thrown away"));
    CHECK(test, strcmp(loopwork_check_stage.check_box, "") != 0);
    loopwork_check_stage.drop_refused = false;
    loopwork_check_rounds(2);
    CHECK_EQ_STR(test, loopwork_check_stage.check_box, "");
    CHECK_EQ_U64(test, loopwork_check_stage.counts.drops, 3);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.clears, 1);
}

static void checks_without_an_end_are_no_green(ctest_t *test) {
    static const char *const boxes[] = {"exited:Exited (0) 1 second ago", "exited:Exited (1) 1 second ago", "exited:Exited (124) 1 second ago",
                                        "exited:Exited (137) 1 second ago", "exited:Exited (137) 1 second ago", "paused:Up 3 seconds (Paused)", "dead:Dead"};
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
                                        "--security-opt=no-new-privileges\n", "--memory=10g\n", "/check-20/repo:/work/repo\n",
                                        "/check-20/cache:/cache\n", "--volume=/gates:/run/gate-mirror:ro\n",
                                        "--volume=/tools/one:/work/repo/gate/toolchains/prefetched:ro\n",
                                        ":/run/mirror:ro\n", ":/run/patch:ro\n", "--label=patch=", "box@sha256:1\n-c\n", "\ncheck\n420\nbase\npatch\n"};
    uint32_t volumes = 0;
    core_str_t rest;
    core_str_t line;
    CHECK(test, loopwork_check_begin());
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) CHECK(test, loopwork_check_was_said(words[index]));
    rest = core_str_from_cstr(loopwork_check_stage.check_command);
    while (looptext_line(&rest, &line)) volumes += looptext_begins(line, "--volume=") ? 1u : 0u;
    CHECK_EQ_U64(test, volumes, 6);
    CHECK(test, !loopwork_check_was_said("/runs"));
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

static void without_the_stored_patch_nothing_is_judged(ctest_t *test) {
    CHECK(test, loopwork_check_begin());
    loopwork_check_stage.patch_is_lost = true;
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_I64(test, loopwork_check_state(), LOOPBOOK_WORKS);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 0);
}

static void a_part_of_the_settings_is_refused(ctest_t *test) {
    static const char *const parts[] = {"\"check_image\":\"box\"", "\"check_image\":\"box\",\"check_tools\":\"/tools\"",
                                        "\"check_tools\":\"/tools\",\"gate_mirror\":\"/gates\""};
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) {
        loopstage_init(&loopwork_check_stage);
        loopstage_add_settings(&loopwork_check_stage, parts[index]);
        CHECK(test, !loopwork_check_open());
    }
}

static void one_check_works_at_a_time(ctest_t *test) {
    CHECK(test, loopwork_check_begin());
    loopwork_check_stage.strange_box = "exited 20\nrunning 20\n";
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 0);
    CHECK(test, loopwork_check_has(&loopwork_check_stage.home, "alive.json", "finished runs that wait for their checks: 1"));
    loopwork_check_stage.strange_box = "exited 20\n";
    loopwork_check_rounds(1);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 1);
    loopwork_check_stage.strange_box = "running 20\n";
    (void)loopwork_check_ends("exited:Exited (1) 2 seconds ago", loopwork_check_red);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.bases, 0);
    loopwork_check_stage.strange_box = NULL;
    loopwork_check_rounds(1);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.bases, 1);
    CHECK(test, !loopwork_check_has(&loopwork_check_stage.home, "alive.json", "wait for their checks"));
}

static void no_check_starts_while_the_loop_is_stopped_or_memory_is_short(ctest_t *test) {
    const ports_kfs_t home = simfs_port(&loopwork_check_stage.home.files);
    CHECK(test, loopwork_check_begin());
    loopwork_check_stage.never_ends = true;
    loopwork_check_rounds(1);
    CHECK(test, home.ops->replace(home.ctx, core_str_from_cstr("STOP"), (ports_bytes_t){"later", strlen("later")}, 0600) == PORTS_KFS_OK);
    loopwork_check_stage.never_ends = false;
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 0);
    CHECK(test, home.ops->replace(home.ctx, core_str_from_cstr("STOP"), (ports_bytes_t){"starts: later", strlen("starts: later")}, 0600) == PORTS_KFS_OK);
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 0);
    CHECK(test, home.ops->remove(home.ctx, core_str_from_cstr("STOP")) == PORTS_KFS_OK);
    loopwork_check_stage.memory_is_short = true;
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_I64(test, loopwork_check_state(), LOOPBOOK_WORKS);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 0);
    loopwork_check_stage.memory_is_short = false;
    loopwork_check_rounds(1);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 1);
}

static void a_stop_of_the_runs_ends_the_check_too(ctest_t *test) {
    const ports_kfs_t home = simfs_port(&loopwork_check_stage.home.files);
    CHECK(test, loopwork_check_begin());
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 1);
    CHECK(test, home.ops->replace(home.ctx, core_str_from_cstr("STOP"), (ports_bytes_t){"runs", strlen("runs")}, 0600) == PORTS_KFS_OK);
    loopwork_check_rounds(2);
    CHECK_EQ_STR(test, loopwork_check_stage.check_box, "");
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 1);
}

static void old_boxes_are_thrown_away(ctest_t *test) {
    CHECK(test, loopwork_check_begin());
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_I64(test, loopwork_check_ends("exited:Exited (0) 2 seconds ago", "CHECKS GREEN: 1\n"), LOOPBOOK_READING);
    loopwork_check_rounds(1);
    CHECK_EQ_STR(test, loopwork_check_stage.check_box, "");
}

static void a_box_with_another_label_is_not_ours(ctest_t *test) {
    static const char *const labels[] = {"--label=loop=", "--label=base=", "--label=patch="};
    for (size_t index = 0; index < sizeof labels / sizeof labels[0]; index++) {
        char *label = NULL;
        CHECK(test, loopwork_check_begin());
        loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
        CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 1);
        label = strstr(loopwork_check_stage.check_command, labels[index]);
        CHECK(test, label != NULL);
        if (label != NULL) label[strlen(labels[index])] = '!';
        CHECK_EQ_I64(test, loopwork_check_ends("exited:Exited (0) 2 seconds ago", "CHECKS GREEN: 1\n"), LOOPBOOK_WORKS);
        CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 2);
    }
}

static void what_a_person_published_needs_no_check(ctest_t *test) {
    CHECK(test, loopwork_check_begin());
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_I64(test, loopwork_check_ends("exited:Exited (1) 2 seconds ago", loopwork_check_red), LOOPBOOK_WORKS);
    loopwork_check_stage.run[0].state = LOOPSTAGE_PUBLISHED;
    looptext_fit(loopwork_check_work.box.said, sizeof loopwork_check_work.box.said, core_str_from_cstr("CHECKS RED: of another ticket"));
    CHECK_EQ_I64(test, loopwork_check_ends("exited:Exited (137) 1 second ago", ""), LOOPBOOK_READING);
    CHECK(test, loopwork_check_has(&loopwork_check_stage.readings[0], "request.json", "\"digest\""));
    CHECK(test, !loopwork_check_has(&loopwork_check_stage.readings[0], "request.json", "CHECKS RED"));
    CHECK(test, !loopwork_check_has(&loopwork_check_stage.home, "asks.log", "did not come to an end"));
}

static void a_base_that_checked_nothing_proves_nothing(ctest_t *test) {
    CHECK(test, loopwork_check_begin());
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    (void)loopwork_check_ends("exited:Exited (1) 2 seconds ago", loopwork_check_red);
    CHECK_EQ_I64(test, loopwork_check_base_ends("exited:Exited (0) 1 second ago", "CHECKS GREEN: 0\n"), LOOPBOOK_ASIDE);
    CHECK_EQ_U64(test, loopbook_find(&loopwork_check_work.book, LOOPSTAGE_ISSUE)->nos, 0);
}

static void a_loop_that_begins_again_finds_its_box(ctest_t *test) {
    CHECK(test, loopwork_check_begin());
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK(test, loopwork_check_open());
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 1);
    CHECK_EQ_I64(test, loopwork_check_state(), LOOPBOOK_WORKS);
}

static bool loopwork_check_of_project(const char *settings, int64_t project) {
    loopstage_init(&loopwork_check_stage);
    if (settings != NULL) loopstage_add_settings(&loopwork_check_stage, settings);
    loopwork_check_stage.run[0] = (loopstage_run){.run = LOOPSTAGE_FIRST_RUN, .issue = LOOPSTAGE_ISSUE, .state = LOOPSTAGE_READY, .project = project};
    loopwork_check_stage.runs = 1;
    loopwork_check_stage.places = 0;
    return loopwork_check_open();
}

static void a_run_of_another_project_is_not_checked(ctest_t *test) {
    CHECK(test, loopwork_check_of_project(loopwork_check_settings, 2));
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 0);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.agains, 0);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.discards, 0);
    CHECK_EQ_I64(test, loopwork_check_stage.run[0].state, LOOPSTAGE_READY);
    CHECK(test, loopwork_check_state() != LOOPBOOK_WORKS && loopwork_check_state() != LOOPBOOK_READING);
    CHECK(test, loopwork_check_of_project(loopwork_check_settings, 0));
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 1);
}

static void a_project_without_these_settings_asks_the_reader(ctest_t *test) {
    CHECK(test, loopwork_check_of_project("\"project\":2", 2));
    loopwork_check_rounds(LOOPWORK_CHECK_ROUNDS);
    CHECK_EQ_U64(test, loopwork_check_stage.counts.checks, 0);
    CHECK_EQ_I64(test, loopwork_check_state(), LOOPBOOK_READING);
}

CTEST_SUITE("loopwork_check", {"a_run_of_another_project_is_not_checked", a_run_of_another_project_is_not_checked},
            {"a_project_without_these_settings_asks_the_reader", a_project_without_these_settings_asks_the_reader},
            {"without_the_stored_patch_nothing_is_judged", without_the_stored_patch_nothing_is_judged},
            {"one_check_works_at_a_time", one_check_works_at_a_time},
            {"no_check_starts_while_the_loop_is_stopped_or_memory_is_short", no_check_starts_while_the_loop_is_stopped_or_memory_is_short},
            {"a_stop_of_the_runs_ends_the_check_too", a_stop_of_the_runs_ends_the_check_too},
            {"old_boxes_are_thrown_away", old_boxes_are_thrown_away},
            {"a_box_with_another_label_is_not_ours", a_box_with_another_label_is_not_ours},
            {"what_a_person_published_needs_no_check", what_a_person_published_needs_no_check},
            {"a_base_that_checked_nothing_proves_nothing", a_base_that_checked_nothing_proves_nothing},
            {"a_part_of_the_settings_is_refused", a_part_of_the_settings_is_refused},
            {"a_reader_is_asked_only_after_green_checks", a_reader_is_asked_only_after_green_checks},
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
