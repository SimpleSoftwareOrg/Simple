#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum {
    LOOPWORK_BOX_ROUNDS = 6,
    LOOPWORK_BOX_ROUND_MS = 1000,
    LOOPWORK_BOX_MINUTE_MS = 60000,
    LOOPWORK_BOX_LINES = 60,
    LOOPWORK_BOX_TEXT = 8192,
    LOOPWORK_BOX_IN_TIME = 23,
    LOOPWORK_BOX_HANGS = 22,
    LOOPWORK_BOX_LATER = 8,
    LOOPWORK_BOX_NAMED = 5,
    LOOPWORK_BOX_WIDE = 380,
    LOOPWORK_BOX_DETAILS = 24,
    LOOPWORK_BOX_LEFT = 12,
    LOOPWORK_BOX_STARTS = 3,
    LOOPWORK_BOX_START_SECONDS = 300,
    LOOPWORK_BOX_LESS_SECONDS = 210,
    LOOPWORK_BOX_LEAST_SECONDS = 60
};

static const char loopwork_box_settings[] = "\"check_image\":\"box@sha256:1\",\"check_tools\":\"/tools/one\",\"gate_mirror\":\"/gates\",\"check_minutes\":7";
static loopwork loopwork_box_work;
static loopstage loopwork_box_stage;

static loopbook_state loopwork_box_state(void) {
    const loopbook_ticket *ticket = loopbook_find(&loopwork_box_work.book, LOOPSTAGE_ISSUE);
    return ticket != NULL ? ticket->state : LOOPBOOK_NEW;
}

static bool loopwork_box_open(void) {
    loopwork *work = &loopwork_box_work;
    memset(work->wait, 0, sizeof work->wait);
    memset(work->looked_ms, 0, sizeof work->looked_ms);
    return loopwork_open(work, &loopwork_box_stage.world) && loopwork_read_settings(work) && loopwork_read_journal(work, true);
}

static void loopwork_box_rounds(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) {
        loopwork_box_stage.now += LOOPWORK_BOX_ROUND_MS;
        loopwork_round(&loopwork_box_work);
    }
}

static bool loopwork_box_begin(void) {
    loopstage_init(&loopwork_box_stage);
    loopstage_add_settings(&loopwork_box_stage, loopwork_box_settings);
    return loopwork_box_open();
}

static loopbook_state loopwork_box_ends(const char *box, const char *said) {
    loopwork_box_stage.check_box = box;
    loopwork_box_stage.check_said = said;
    loopwork_box_stage.places = 0;
    loopwork_box_rounds(1);
    return loopwork_box_state();
}

static bool loopwork_box_has(loopstage_files *files, const char *name, const char *words) {
    static char text[LOOPSTAGE_TEXT];
    const ports_kfs_t port = simfs_port(&files->files);
    size_t length = 0;
    if (port.ops->read_all(port.ctx, core_str_from_cstr(name), (ports_room_t){text, sizeof text}, &length) != PORTS_KFS_OK) return false;
    return looptext_has((core_str_t){text, length}, words);
}

static void loopwork_box_minutes(uint32_t minutes) {
    for (uint32_t minute = 0; minute < minutes; minute++) {
        loopwork_box_stage.now += LOOPWORK_BOX_MINUTE_MS;
        loopwork_round(&loopwork_box_work);
    }
}

static const char *loopwork_box_long(const char *end) {
    static char text[LOOPWORK_BOX_TEXT];
    core_buf_t into;
    (void)core_buf_init(&into, text, sizeof text);
    looptext_put(&into, "size first: exit 1 | over\nCHECKS RED: the first name\n");
    for (uint32_t line = 0; line < LOOPWORK_BOX_LINES; line++) {
        looptext_put(&into, "    line ");
        core_buf_put_u64(&into, line);
        looptext_put(&into, " of a long answer that says very little about what is wrong with the change\n");
    }
    looptext_put(&into, end);
    return core_buf_cstr(&into);
}

static void the_end_and_the_names_of_the_red_checks_are_kept(ctest_t *test) {
    CHECK(test, loopwork_box_begin());
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_I64(test, loopwork_box_ends("exited:Exited (1) 2 seconds ago", loopwork_box_long("    the true reason\nCHECKS RED: size dock\n")), LOOPBOOK_WORKS);
    loopwork_box_stage.base_box = "exited:Exited (0) 1 second ago";
    loopwork_box_stage.base_said = "CHECKS GREEN: 1\n";
    loopwork_box_rounds(1);
    CHECK_EQ_I64(test, loopwork_box_state(), LOOPBOOK_NO);
    CHECK(test, loopwork_box_has(&loopwork_box_stage.home, "journal.jsonl", "    the true reason\\u000aCHECKS RED: size dock"));
    CHECK(test, loopwork_box_has(&loopwork_box_stage.home, "journal.jsonl", "CHECKS RED: the first name"));
    CHECK(test, !loopwork_box_has(&loopwork_box_stage.home, "journal.jsonl", "line 0 of"));
}

static loopbook_state loopwork_box_red(const char *said) {
    (void)loopwork_box_ends("exited:Exited (1) 2 seconds ago", said);
    loopwork_box_stage.base_box = "exited:Exited (0) 1 second ago";
    loopwork_box_stage.base_said = "CHECKS GREEN: 1\n";
    loopwork_box_rounds(1);
    return loopwork_box_state();
}

static void a_zero_byte_hides_nothing(ctest_t *test) {
    CHECK(test, loopwork_box_begin());
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_I64(test, loopwork_box_red("size: exit 1 | a\001b\nCHECKS RED: size\n"), LOOPBOOK_NO);
    CHECK(test, loopwork_box_has(&loopwork_box_stage.home, "journal.jsonl", "a b\\u000aCHECKS RED: size"));
}

static void the_last_line_has_its_room(ctest_t *test) {
    static char said[LOOPWORK_BOX_TEXT];
    core_buf_t into;
    (void)core_buf_init(&into, said, sizeof said);
    for (uint32_t line = 0; line < LOOPWORK_BOX_NAMED; line++) {
        looptext_put(&into, "CHECKS RED: ");
        for (uint32_t place = 0; place < LOOPWORK_BOX_WIDE; place++) core_buf_put_char(&into, 'x');
        core_buf_put_char(&into, '\n');
    }
    looptext_put(&into, "CHECKS RED: the true end and nothing else, in a line that is not short either, so that it finds no room by itself\n");
    CHECK(test, loopwork_box_begin());
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_I64(test, loopwork_box_red(core_buf_cstr(&into)), LOOPBOOK_NO);
    CHECK(test, loopwork_box_has(&loopwork_box_stage.home, "journal.jsonl", "CHECKS RED: the true end"));
}

static bool loopwork_box_noted(const char *words) {
    return loopwork_box_has(&loopwork_box_stage.home, "journal.jsonl", words);
}

static void loopwork_box_put_red(core_buf_t *into, const char *name, uint32_t details) {
    looptext_put(into, name);
    looptext_put(into, ": exit 1 | the last word\n    FAIL ");
    looptext_put(into, name);
    looptext_put(into, " (first)\n");
    for (uint32_t line = 0; line < details; line++) {
        looptext_put(into, "      ");
        looptext_put(into, name);
        looptext_put(into, " has a detail that is as long as the details of a scenario usually are, number ");
        core_buf_put_u64(into, line);
        core_buf_put_char(into, '\n');
    }
}

static const char *loopwork_box_reds(uint32_t first, uint32_t second, uint32_t third) {
    static char text[LOOPWORK_BOX_TEXT];
    core_buf_t into;
    (void)core_buf_init(&into, text, sizeof text);
    loopwork_box_put_red(&into, "scenarios", first);
    looptext_put(&into, "sizes: exit 0 | all fit\n");
    loopwork_box_put_red(&into, "relations", second);
    loopwork_box_put_red(&into, "size core", third);
    looptext_put(&into, "CHECKS RED: scenarios, relations, size core\n");
    return core_buf_cstr(&into);
}

static void loopwork_box_all_reds_are_named(ctest_t *test, const char *said) {
    static const char *const words[] = {
        "scenarios: exit 1 | the last word\\u000a    FAIL scenarios (first)",
        "relations: exit 1 | the last word\\u000a    FAIL relations",
        "size core: exit 1 | the last word\\u000a    FAIL size core",
        "CHECKS RED: scenarios, relations, size core",
    };
    CHECK(test, loopwork_box_begin());
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_I64(test, loopwork_box_red(said), LOOPBOOK_NO);
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) CHECK(test, loopwork_box_noted(words[index]));
    CHECK(test, !loopwork_box_noted("all fit"));
}

static void a_long_check_does_not_push_the_others_out(ctest_t *test) {
    loopwork_box_all_reds_are_named(test, loopwork_box_reds(LOOPWORK_BOX_DETAILS, 0, 0));
    loopwork_box_all_reds_are_named(test, loopwork_box_reds(0, LOOPWORK_BOX_DETAILS, 0));
    loopwork_box_all_reds_are_named(test, loopwork_box_reds(0, 0, LOOPWORK_BOX_DETAILS));
    loopwork_box_all_reds_are_named(test, loopwork_box_reds(LOOPWORK_BOX_DETAILS, LOOPWORK_BOX_DETAILS, LOOPWORK_BOX_DETAILS));
}

static void what_a_short_check_leaves_goes_to_the_next(ctest_t *test) {
    loopwork_box_all_reds_are_named(test, loopwork_box_reds(0, 0, LOOPWORK_BOX_LEFT));
    CHECK(test, loopwork_box_noted("size core has a detail that is as long as the details of a scenario usually are, number 0"));
    loopwork_box_all_reds_are_named(test, loopwork_box_reds(1, 1, 1));
    CHECK(test, loopwork_box_noted("scenarios has a detail that is as long as the details of a scenario usually are, number 0"));
}

static void a_name_is_said_once_when_the_room_is_short(ctest_t *test) {
    static char said[LOOPWORK_BOX_TEXT];
    core_buf_t into;
    (void)core_buf_init(&into, said, sizeof said);
    looptext_put(&into, "scenarios: exit 1 | red\n");
    for (uint32_t line = 0; line < LOOPWORK_BOX_LINES; line++) looptext_put(&into, "    FAIL scenarios/demo/one.jsonl (3 checks)\n");
    looptext_put(&into, "      the golden differs\nCHECKS RED: scenarios\n");
    CHECK(test, loopwork_box_begin());
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_I64(test, loopwork_box_red(said), LOOPBOOK_NO);
    CHECK(test, loopwork_box_has(&loopwork_box_stage.home, "journal.jsonl", "red\\u000a    FAIL scenarios/demo/one.jsonl (3 checks)\\u000a"));
    CHECK(test, loopwork_box_has(&loopwork_box_stage.home, "journal.jsonl", "      the golden differs\\u000aCHECKS RED: scenarios"));
}

static void a_second_run_has_its_own_time(ctest_t *test) {
    CHECK(test, loopwork_box_begin());
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    loopwork_box_minutes(LOOPWORK_BOX_IN_TIME - 2);
    CHECK_EQ_I64(test, loopwork_box_red("CHECKS RED: size\n"), LOOPBOOK_NO);
    loopwork_box_stage.places = 1;
    loopwork_box_minutes(LOOPWORK_BOX_IN_TIME - 2);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.starts, 2);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.checks, 2);
    CHECK(test, !loopwork_box_has(&loopwork_box_stage.home, "alive.json", "do not come to an end"));
    loopwork_box_minutes(LOOPWORK_BOX_LATER);
    CHECK(test, loopwork_box_has(&loopwork_box_stage.home, "alive.json", "do not come to an end"));
}

static void a_person_is_told_the_true_last_words_and_what_to_do(ctest_t *test) {
    CHECK(test, loopwork_box_begin());
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_I64(test, loopwork_box_ends("exited:Exited (124) 1 second ago", loopwork_box_long("the real end\n")), LOOPBOOK_ASIDE);
    CHECK(test, loopwork_box_has(&loopwork_box_stage.home, "asks.log", "the last words: the real end; "));
    CHECK(test, loopwork_box_has(&loopwork_box_stage.home, "asks.log", "then `retry 7`"));
}

static void no_answer_of_docker_or_git_asks_no_reader(ctest_t *test) {
    CHECK(test, loopwork_box_begin());
    loopwork_box_stage.entry_code = 128;
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_I64(test, loopwork_box_state(), LOOPBOOK_WORKS);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.checks, 0);
    loopwork_box_stage.entry_code = 0;
    loopwork_box_stage.look_code = 1;
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_I64(test, loopwork_box_state(), LOOPBOOK_WORKS);
    CHECK(test, loopwork_box_has(&loopwork_box_stage.home, "alive.json", "the box of the checks cannot be looked at"));
    loopwork_box_stage.look_code = 0;
    loopwork_box_rounds(2);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.checks, 1);
    CHECK(test, !loopwork_box_has(&loopwork_box_stage.home, "asks.log", "READ"));
}

static void a_box_has_its_whole_name_and_its_time(ctest_t *test) {
    const char *command = loopwork_box_stage.check_command;
    CHECK(test, loopwork_box_begin());
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK(test, looptext_has(core_str_from_cstr(loopwork_box_stage.look_command), "\n--filter=name=^loop-check-20$\n"));
    CHECK(test, looptext_has(core_str_from_cstr(command), "\ncheck\n420\nbase\npatch\n"));
    CHECK(test, looptext_has(core_str_from_cstr(command), "--memory-swap=10g\n") && looptext_has(core_str_from_cstr(command), "--pids-limit=2048\n"));
}

static void no_time_for_the_checks_is_refused(ctest_t *test) {
    loopstage_init(&loopwork_box_stage);
    loopstage_add_settings(&loopwork_box_stage, "\"check_image\":\"box\",\"check_tools\":\"/tools/one\",\"gate_mirror\":\"/gates\",\"check_minutes\":0");
    CHECK(test, !loopwork_box_open());
}

static void a_box_without_an_end_is_said(ctest_t *test) {
    CHECK(test, loopwork_box_begin());
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    loopwork_box_minutes(LOOPWORK_BOX_IN_TIME);
    CHECK(test, !loopwork_box_has(&loopwork_box_stage.home, "alive.json", "do not come to an end"));
    loopwork_box_minutes(LOOPWORK_BOX_HANGS);
    CHECK(test, loopwork_box_has(&loopwork_box_stage.home, "asks.log", "HANG #7: the checks before the reading do not come to an end"));
    CHECK_EQ_U64(test, loopwork_box_stage.counts.checks, 1);
    CHECK_EQ_I64(test, loopwork_box_state(), LOOPBOOK_WORKS);
}

static void a_loop_that_begins_again_counts_the_time_anew(ctest_t *test) {
    CHECK(test, loopwork_box_begin());
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    loopwork_box_minutes(LOOPWORK_BOX_IN_TIME);
    CHECK(test, loopwork_box_open());
    loopwork_box_minutes(LOOPWORK_BOX_IN_TIME);
    CHECK(test, !loopwork_box_has(&loopwork_box_stage.home, "alive.json", "do not come to an end"));
}

static void a_box_that_vanishes_again_and_again_is_said(ctest_t *test) {
    CHECK(test, loopwork_box_begin());
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    for (uint32_t minute = 0; minute < LOOPWORK_BOX_IN_TIME + LOOPWORK_BOX_HANGS; minute++) {
        loopwork_box_stage.check_box = "";
        loopwork_box_minutes(1);
    }
    CHECK(test, loopwork_box_has(&loopwork_box_stage.home, "asks.log", "HANG #7: the checks before the reading do not come to an end"));
    CHECK_EQ_I64(test, loopwork_box_state(), LOOPBOOK_WORKS);
}

static void time_in_the_line_before_a_check_does_not_count(ctest_t *test) {
    CHECK(test, loopwork_box_begin());
    loopwork_box_stage.strange_box = "running 20\n";
    loopwork_box_minutes(3 * LOOPWORK_BOX_IN_TIME);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.checks, 0);
    loopwork_box_stage.strange_box = NULL;
    loopwork_box_minutes(LOOPWORK_BOX_IN_TIME);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.checks, 1);
    CHECK(test, !loopwork_box_has(&loopwork_box_stage.home, "alive.json", "do not come to an end"));
    CHECK(test, !loopwork_box_has(&loopwork_box_stage.home, "asks.log", "HANG"));
    loopwork_box_minutes(2);
    CHECK(test, loopwork_box_has(&loopwork_box_stage.home, "alive.json", "do not come to an end"));
}

static void the_base_waits_too_and_its_time_counts(ctest_t *test) {
    CHECK(test, loopwork_box_begin());
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    loopwork_box_stage.strange_box = "running 20\n";
    CHECK_EQ_I64(test, loopwork_box_ends("exited:Exited (1) 2 seconds ago", "CHECKS RED: size\n"), LOOPBOOK_WORKS);
    loopwork_box_minutes(3 * LOOPWORK_BOX_IN_TIME);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.bases, 0);
    loopwork_box_stage.strange_box = NULL;
    loopwork_box_minutes(LOOPWORK_BOX_IN_TIME - 1);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.bases, 1);
    CHECK(test, !loopwork_box_has(&loopwork_box_stage.home, "alive.json", "do not come to an end"));
    loopwork_box_minutes(3);
    CHECK(test, loopwork_box_has(&loopwork_box_stage.home, "alive.json", "do not come to an end"));
}

static void no_check_begins_on_a_full_disk_or_after_a_halt(ctest_t *test) {
    CHECK(test, loopwork_box_begin());
    loopwork_box_stage.never_ends = true;
    loopwork_box_rounds(1);
    loopwork_box_stage.never_ends = false;
    loopwork_box_stage.disk_gb = -1;
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.checks, 0);
    loopwork_box_stage.disk_gb = 100;
    looptext_fit(loopwork_box_work.book.halt, sizeof loopwork_box_work.book.halt, core_str_from_cstr("three in a row"));
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.checks, 0);
    loopwork_box_work.book.halt[0] = '\0';
    loopwork_box_rounds(1);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.checks, 1);
}

static void words_of_one_ticket_do_not_get_into_the_request_of_the_next(ctest_t *test) {
    CHECK(test, loopwork_box_begin());
    loopstage_put(&loopwork_box_stage, "tickets.json", "[{\"issue\": 7, \"why\": \"test\"}, {\"issue\": 8, \"why\": \"test\"}]");
    loopwork_box_work.conf.number[LOOPCONF_RUNS_AT_ONCE] = 2;
    loopwork_box_stage.places = 2;
    loopwork_box_stage.never_ends = true;
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.starts, 2);
    loopwork_box_stage.run[0].state = LOOPSTAGE_READY;
    loopwork_box_rounds(1);
    loopwork_box_stage.run[1].state = LOOPSTAGE_PUBLISHED;
    CHECK_EQ_I64(test, loopwork_box_ends("exited:Exited (0) 2 seconds ago", "CHECKS GREEN: 1\n"), LOOPBOOK_READING);
    CHECK(test, loopwork_box_has(&loopwork_box_stage.readings[0], "request.json", "CHECKS GREEN"));
    CHECK(test, loopwork_box_has(&loopwork_box_stage.readings[1], "request.json", "\"digest\""));
    CHECK(test, !loopwork_box_has(&loopwork_box_stage.readings[1], "request.json", "CHECKS GREEN"));
}

static void a_run_in_its_check_waits_for_its_reading(ctest_t *test) {
    CHECK(test, loopwork_box_begin());
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    loopstage_put(&loopwork_box_stage, "tickets.json", "[{\"issue\": 7, \"why\": \"test\"}, {\"issue\": 8, \"why\": \"test\"}]");
    loopwork_box_work.conf.unread_at_once = 1;
    loopwork_box_rounds(1);
    CHECK_EQ_I64(test, loopwork_box_state(), LOOPBOOK_WORKS);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.starts, 1);
}

static bool loopwork_box_begin_created(uint32_t starts) {
    if (!loopwork_box_begin()) return false;
    loopwork_box_stage.stays_created = starts;
    loopwork_box_rounds(2);
    return loopwork_box_stage.counts.checks == 1;
}

static void a_box_that_was_only_created_is_started_again(ctest_t *test) {
    CHECK(test, loopwork_box_begin_created(2));
    CHECK_EQ_U64(test, loopwork_box_stage.start_seconds, LOOPWORK_BOX_START_SECONDS);
    CHECK(test, looptext_has(core_str_from_cstr(loopwork_box_stage.check_command), "\n--label=start=1\n"));
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.checks, LOOPWORK_BOX_STARTS);
    CHECK(test, looptext_has(core_str_from_cstr(loopwork_box_stage.check_command), "\n--label=start=3\n"));
    CHECK_EQ_I64(test, loopwork_box_state(), LOOPBOOK_WORKS);
    CHECK(test, !loopwork_box_has(&loopwork_box_stage.home, "asks.log", "PERSON"));
    CHECK_EQ_I64(test, loopwork_box_ends("exited:Exited (0) 2 seconds ago", "CHECKS GREEN: 1\n"), LOOPBOOK_READING);
}

static void a_start_after_a_slow_step_has_less_time(ctest_t *test) {
    CHECK(test, loopwork_box_begin());
    loopwork_box_stage.docker_ms = LOOPWORK_BOX_MINUTE_MS;
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_U64(test, loopwork_box_stage.start_seconds, LOOPWORK_BOX_LESS_SECONDS);
    CHECK(test, loopwork_box_begin());
    loopwork_box_stage.docker_ms = 2 * LOOPWORK_BOX_MINUTE_MS;
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_U64(test, loopwork_box_stage.start_seconds, LOOPWORK_BOX_LEAST_SECONDS);
}

static void a_box_that_starts_late_goes_on(ctest_t *test) {
    CHECK(test, loopwork_box_begin_created(1));
    loopwork_box_stage.check_box = "running:Up 1 second";
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.checks, 1);
    CHECK_EQ_I64(test, loopwork_box_state(), LOOPBOOK_WORKS);
    CHECK_EQ_I64(test, loopwork_box_ends("exited:Exited (0) 2 seconds ago", "CHECKS GREEN: 1\n"), LOOPBOOK_READING);
}

static void a_created_box_waits_for_room_too(ctest_t *test) {
    CHECK(test, loopwork_box_begin_created(1));
    loopwork_box_stage.strange_box = "running 20\n";
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    loopwork_box_stage.strange_box = NULL;
    loopwork_box_stage.memory_is_short = true;
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.checks, 1);
    CHECK_EQ_I64(test, loopwork_box_state(), LOOPBOOK_WORKS);
    loopwork_box_stage.memory_is_short = false;
    loopwork_box_rounds(1);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.checks, 2);
}

static void loopwork_box_never_began(ctest_t *test) {
    CHECK_EQ_I64(test, loopwork_box_state(), LOOPBOOK_ASIDE);
    CHECK(test, loopwork_box_has(&loopwork_box_stage.home, "asks.log", "the box of the checks was made three times and never started; see whether"));
    CHECK(test, loopwork_box_has(&loopwork_box_stage.home, "asks.log", "then `retry 7`"));
    CHECK(test, !loopwork_box_has(&loopwork_box_stage.home, "asks.log", "READ"));
}

static void a_box_that_never_starts_goes_to_a_person(ctest_t *test) {
    CHECK(test, loopwork_box_begin_created(LOOPWORK_BOX_ROUNDS));
    CHECK(test, loopwork_box_open());
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.checks, LOOPWORK_BOX_STARTS);
    loopwork_box_never_began(test);
}

static void loopwork_box_begin_base(ctest_t *test, uint32_t starts) {
    CHECK(test, loopwork_box_begin());
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    loopwork_box_stage.stays_created = starts;
    CHECK_EQ_I64(test, loopwork_box_ends("exited:Exited (1) 2 seconds ago", "CHECKS RED: size\n"), LOOPBOOK_WORKS);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.bases, 1);
}

static void a_base_that_was_only_created_is_started_again(ctest_t *test) {
    loopwork_box_begin_base(test, 1);
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.bases, 2);
    CHECK_EQ_I64(test, loopwork_box_state(), LOOPBOOK_WORKS);
    CHECK_EQ_I64(test, loopwork_box_red("CHECKS RED: size\n"), LOOPBOOK_NO);
    loopwork_box_begin_base(test, LOOPWORK_BOX_ROUNDS);
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.bases, LOOPWORK_BOX_STARTS);
    loopwork_box_never_began(test);
}

CTEST_SUITE("loopwork_box", {"the_end_and_the_names_of_the_red_checks_are_kept", the_end_and_the_names_of_the_red_checks_are_kept},
            {"a_zero_byte_hides_nothing", a_zero_byte_hides_nothing},
            {"the_last_line_has_its_room", the_last_line_has_its_room},
            {"a_long_check_does_not_push_the_others_out", a_long_check_does_not_push_the_others_out},
            {"what_a_short_check_leaves_goes_to_the_next", what_a_short_check_leaves_goes_to_the_next},
            {"a_name_is_said_once_when_the_room_is_short", a_name_is_said_once_when_the_room_is_short},
            {"a_second_run_has_its_own_time", a_second_run_has_its_own_time},
            {"a_person_is_told_the_true_last_words_and_what_to_do", a_person_is_told_the_true_last_words_and_what_to_do},
            {"no_answer_of_docker_or_git_asks_no_reader", no_answer_of_docker_or_git_asks_no_reader},
            {"a_box_has_its_whole_name_and_its_time", a_box_has_its_whole_name_and_its_time},
            {"no_time_for_the_checks_is_refused", no_time_for_the_checks_is_refused},
            {"a_box_without_an_end_is_said", a_box_without_an_end_is_said},
            {"a_loop_that_begins_again_counts_the_time_anew", a_loop_that_begins_again_counts_the_time_anew},
            {"a_box_that_vanishes_again_and_again_is_said", a_box_that_vanishes_again_and_again_is_said},
            {"time_in_the_line_before_a_check_does_not_count", time_in_the_line_before_a_check_does_not_count},
            {"the_base_waits_too_and_its_time_counts", the_base_waits_too_and_its_time_counts},
            {"no_check_begins_on_a_full_disk_or_after_a_halt", no_check_begins_on_a_full_disk_or_after_a_halt},
            {"words_of_one_ticket_do_not_get_into_the_request_of_the_next", words_of_one_ticket_do_not_get_into_the_request_of_the_next},
            {"a_run_in_its_check_waits_for_its_reading", a_run_in_its_check_waits_for_its_reading},
            {"a_box_that_was_only_created_is_started_again", a_box_that_was_only_created_is_started_again},
            {"a_start_after_a_slow_step_has_less_time", a_start_after_a_slow_step_has_less_time},
            {"a_box_that_starts_late_goes_on", a_box_that_starts_late_goes_on},
            {"a_created_box_waits_for_room_too", a_created_box_waits_for_room_too},
            {"a_box_that_never_starts_goes_to_a_person", a_box_that_never_starts_goes_to_a_person},
            {"a_base_that_was_only_created_is_started_again", a_base_that_was_only_created_is_started_again})
