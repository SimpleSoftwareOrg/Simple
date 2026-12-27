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
    LOOPWORK_BOX_HANGS = 22
};

static const char loopwork_box_settings[] = "\"check_image\":\"box@sha256:1\",\"check_tools\":\"/tools/one\",\"check_minutes\":7";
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
    if (port.ops->read_all(port.ctx, core_str_from_cstr(name), text, sizeof text, &length) != PORTS_KFS_OK) return false;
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
    loopwork_box_stage.base_box = "exited:Exited (0) 1 second ago";
    loopwork_box_stage.base_said = "CHECKS GREEN: 1\n";
    CHECK_EQ_I64(test, loopwork_box_ends("exited:Exited (1) 2 seconds ago", loopwork_box_long("    the true reason\nCHECKS RED: size dock\n")), LOOPBOOK_NO);
    CHECK(test, loopwork_box_has(&loopwork_box_stage.home, "journal.jsonl", "    the true reason\\u000aCHECKS RED: size dock"));
    CHECK(test, loopwork_box_has(&loopwork_box_stage.home, "journal.jsonl", "CHECKS RED: the first name"));
    CHECK(test, !loopwork_box_has(&loopwork_box_stage.home, "journal.jsonl", "line 0 of"));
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

static void a_box_has_its_whole_name_its_time_and_the_script_of_the_base(ctest_t *test) {
    const char *command = loopwork_box_stage.check_command;
    CHECK(test, loopwork_box_begin());
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    CHECK(test, looptext_has(core_str_from_cstr(loopwork_box_stage.look_command), "\n--filter=name=^loop-check-20$\n"));
    CHECK(test, looptext_has(core_str_from_cstr(command), "exec timeout -k 30 \"$1\" bash .github/factory/check.sh"));
    CHECK(test, looptext_has(core_str_from_cstr(command), "\ncheck\n420\nbase\n"));
    CHECK(test, looptext_has(core_str_from_cstr(command), "--memory-swap=10g\n") && looptext_has(core_str_from_cstr(command), "--pids-limit=2048\n"));
    CHECK_EQ_STR(test, loopwork_box_stage.laid_check, "base:.github/factory/check.sh");
}

static void one_setting_alone_or_no_time_switches_nothing_on(ctest_t *test) {
    static const char *const settings[] = {"\"check_image\":\"box@sha256:1\"", "\"check_tools\":\"/tools/one\""};
    for (size_t index = 0; index < sizeof settings / sizeof settings[0]; index++) {
        loopstage_init(&loopwork_box_stage);
        loopstage_add_settings(&loopwork_box_stage, settings[index]);
        CHECK(test, loopwork_box_open());
        loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
        CHECK_EQ_I64(test, loopwork_box_state(), LOOPBOOK_READING);
        CHECK_EQ_U64(test, loopwork_box_stage.counts.checks, 0);
    }
    loopstage_init(&loopwork_box_stage);
    loopstage_add_settings(&loopwork_box_stage, "\"check_image\":\"box@sha256:1\",\"check_tools\":\"/tools/one\",\"check_minutes\":0");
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

static void a_run_in_its_check_waits_for_its_reading(ctest_t *test) {
    CHECK(test, loopwork_box_begin());
    loopwork_box_rounds(LOOPWORK_BOX_ROUNDS);
    loopstage_put(&loopwork_box_stage, "tickets.json", "[{\"issue\": 7, \"why\": \"test\"}, {\"issue\": 8, \"why\": \"test\"}]");
    loopwork_box_work.conf.unread_at_once = 1;
    loopwork_box_rounds(1);
    CHECK_EQ_I64(test, loopwork_box_state(), LOOPBOOK_WORKS);
    CHECK_EQ_U64(test, loopwork_box_stage.counts.starts, 1);
}

CTEST_SUITE("loopwork_box", {"the_end_and_the_names_of_the_red_checks_are_kept", the_end_and_the_names_of_the_red_checks_are_kept},
            {"a_person_is_told_the_true_last_words_and_what_to_do", a_person_is_told_the_true_last_words_and_what_to_do},
            {"no_answer_of_docker_or_git_asks_no_reader", no_answer_of_docker_or_git_asks_no_reader},
            {"a_box_has_its_whole_name_its_time_and_the_script_of_the_base", a_box_has_its_whole_name_its_time_and_the_script_of_the_base},
            {"one_setting_alone_or_no_time_switches_nothing_on", one_setting_alone_or_no_time_switches_nothing_on},
            {"a_box_without_an_end_is_said", a_box_without_an_end_is_said},
            {"a_box_that_vanishes_again_and_again_is_said", a_box_that_vanishes_again_and_again_is_said},
            {"a_run_in_its_check_waits_for_its_reading", a_run_in_its_check_waits_for_its_reading})
