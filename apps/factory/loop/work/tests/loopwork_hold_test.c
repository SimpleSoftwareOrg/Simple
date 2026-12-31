#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum { LOOPWORK_HOLD_ROUNDS = 40, LOOPWORK_HOLD_ROUND_MS = 1000, LOOPWORK_HOLD_QUARTER_MS = 900000, LOOPWORK_HOLD_FEW = 4 };
enum { LOOPWORK_HOLD_PAUSE = 20, LOOPWORK_HOLD_PAUSES = 6 };

static loopwork loopwork_hold_work;
static loopstage loopwork_hold_stage;

static bool loopwork_hold_open(void) {
    loopwork *work = &loopwork_hold_work;
    memset(work->wait, 0, sizeof work->wait);
    memset(work->looked_ms, 0, sizeof work->looked_ms);
    return loopwork_open(work, &loopwork_hold_stage.world) && loopwork_read_settings(work) && loopwork_read_journal(work, true);
}

static const loopbook_ticket *loopwork_hold_ticket(void) {
    static loopbook_ticket none;
    const loopbook_ticket *ticket = loopbook_find(&loopwork_hold_work.book, LOOPSTAGE_ISSUE);
    return ticket != NULL ? ticket : &none;
}

static void loopwork_hold_rounds(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) {
        loopwork_hold_stage.now += LOOPWORK_HOLD_ROUND_MS;
        loopwork_round(&loopwork_hold_work);
    }
}

static bool loopwork_hold_until(loopbook_state state) {
    for (uint32_t round = 0; round < LOOPWORK_HOLD_ROUNDS && loopwork_hold_ticket()->state != state; round++) loopwork_hold_rounds(1);
    return loopwork_hold_ticket()->state == state;
}

static bool loopwork_hold_press(void) {
    if (!loopwork_hold_open() || !loopwork_hold_until(LOOPBOOK_READING)) return false;
    loopstage_say(&loopwork_hold_stage, loopwork_hold_ticket()->run, loopwork_hold_ticket()->digest, "yes");
    return loopwork_hold_until(LOOPBOOK_PRESSED);
}

static void loopwork_hold_is_not_queued(ctest_t *test) {
    loopwork_hold_rounds(4);
    CHECK_EQ_I64(test, loopwork_hold_ticket()->state, LOOPBOOK_PULL);
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.queues, 0);
}

static void loopwork_hold_is_queued(ctest_t *test) {
    CHECK(test, loopwork_hold_until(LOOPBOOK_DONE));
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.queues, 1);
}

static void a_green_pull_request_waits_for_a_good_deploy(ctest_t *test) {
    loopstage_init(&loopwork_hold_stage);
    loopstage_add_settings(&loopwork_hold_stage, "\"deploy\":\"deploy.yml\"");
    CHECK(test, loopwork_hold_press());
    loopwork_hold_stage.deploy = "failure";
    loopwork_hold_is_not_queued(test);
    loopwork_hold_stage.deploy = "success";
    loopwork_hold_is_queued(test);
}

static void a_green_pull_request_waits_for_the_end_of_a_quiet_time(ctest_t *test) {
    loopstage_init(&loopwork_hold_stage);
    loopstage_add_settings(&loopwork_hold_stage, "\"quiet\":[[\"2026-05-01T13:00\",\"2026-05-01T14:00\"]]");
    CHECK(test, loopwork_hold_press());
    loopwork_hold_stage.local = "2026-05-01T13:00";
    loopwork_hold_is_not_queued(test);
    loopwork_hold_stage.local = "2026-05-01T13:59";
    loopwork_hold_is_not_queued(test);
    loopwork_hold_stage.local = "2026-05-01T14:00";
    loopwork_hold_is_queued(test);
}

static void a_patch_with_a_yes_waits_to_be_published(ctest_t *test) {
    loopstage_init(&loopwork_hold_stage);
    loopstage_add_settings(&loopwork_hold_stage, "\"deploy\":\"deploy.yml\"");
    loopwork_hold_stage.deploy = "failure";
    CHECK(test, loopwork_hold_open() && loopwork_hold_until(LOOPBOOK_READING));
    loopstage_say(&loopwork_hold_stage, loopwork_hold_ticket()->run, loopwork_hold_ticket()->digest, "yes");
    loopwork_hold_rounds(LOOPWORK_HOLD_FEW);
    CHECK_EQ_I64(test, loopwork_hold_ticket()->state, LOOPBOOK_YES);
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.publishes, 0);
    loopwork_hold_stage.deploy = "success";
    loopwork_hold_is_queued(test);
}

static void a_deploy_that_cannot_be_asked_is_not_a_good_one(ctest_t *test) {
    loopstage_init(&loopwork_hold_stage);
    loopstage_add_settings(&loopwork_hold_stage, "\"deploy\":\"deploy.yml\"");
    CHECK(test, loopwork_hold_press());
    loopwork_hold_stage.deploy_breaks = true;
    loopwork_hold_is_not_queued(test);
    loopwork_hold_stage.deploy_breaks = false;
    loopwork_hold_is_queued(test);
}

static void an_old_run_is_not_the_one_just_asked_for(ctest_t *test) {
    static const char asked[] =
        "{\"at\": 1777636000, \"what\": \"labelled\", \"issue\": 7, \"on\": true}\n"
        "{\"at\": 1777636000, \"what\": \"asked\", \"issue\": 7}\n";
    static const int64_t old[] = {4, 5};
    for (size_t index = 0; index < sizeof old / sizeof old[0]; index++) {
        loopstage_init(&loopwork_hold_stage);
        loopwork_hold_stage.marked = true;
        loopwork_hold_stage.run[0] = (loopstage_run){.run = old[index], .issue = LOOPSTAGE_ISSUE, .state = LOOPSTAGE_READY};
        loopwork_hold_stage.runs = 1;
        loopstage_put(&loopwork_hold_stage, "journal.jsonl", asked);
        CHECK(test, loopwork_hold_open());
        CHECK_EQ_I64(test, loopwork_hold_ticket()->state, LOOPBOOK_ASKED);
        CHECK(test, loopwork_hold_until(LOOPBOOK_WORKS));
        CHECK_EQ_I64(test, loopwork_hold_ticket()->run, loopwork_hold_stage.run[1].run);
        CHECK_EQ_U64(test, loopwork_hold_stage.counts.starts, 1);
    }
}

static void a_pressed_run_keeps_its_build_output(ctest_t *test) {
    const ports_kfs_t home = simfs_port(&loopwork_hold_stage.home.files);
    loopstage_init(&loopwork_hold_stage);
    loopwork_hold_stage.mounted = true;
    loopwork_hold_stage.loses_publish = true;
    CHECK(test, loopwork_hold_press());
    loopstage_put(&loopwork_hold_stage, "STOP", "a pause");
    loopwork_hold_stage.mounted = false;
    loopwork_hold_rounds(4);
    CHECK_EQ_I64(test, loopwork_hold_ticket()->state, LOOPBOOK_PRESSED);
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.clears, 0);
    CHECK(test, loopwork_hold_stage.run[0].tree);
    loopwork_hold_stage.loses_publish = false;
    CHECK_EQ_I64(test, home.ops->remove(home.ctx, core_str_from_cstr("STOP")), PORTS_KFS_OK);
    CHECK(test, loopwork_hold_until(LOOPBOOK_DONE));
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.clears, 1);
}

static void the_guard_gets_the_list_of_the_base(ctest_t *test) {
    loopstage_init(&loopwork_hold_stage);
    CHECK(test, loopwork_hold_open());
    CHECK(test, loopwork_hold_until(LOOPBOOK_READING));
    CHECK_EQ_STR(test, loopwork_hold_stage.guard_list, "base");
}

static void a_base_without_a_list_gets_the_one_of_the_settings(ctest_t *test) {
    loopstage_init(&loopwork_hold_stage);
    loopwork_hold_stage.base_has_no_list = true;
    CHECK(test, loopwork_hold_open());
    CHECK(test, loopwork_hold_until(LOOPBOOK_READING));
    CHECK_EQ_STR(test, loopwork_hold_stage.guard_list, "gate judge");
}

static bool loopwork_hold_says(const char *words) {
    static char text[LOOPSTAGE_NOTE];
    const ports_kfs_t home = simfs_port(&loopwork_hold_stage.home.files);
    size_t length = 0;
    if (home.ops->read_all(home.ctx, core_str_from_cstr("alive.json"), (ports_room_t){text, sizeof text}, &length) != PORTS_KFS_OK) return false;
    return core_str_find((core_str_t){text, length}, core_str_from_cstr(words)) != CORE_NPOS;
}

static void loopwork_hold_two(const char *body, bool never_ends) {
    loopstage_init(&loopwork_hold_stage);
    loopstage_take_two(&loopwork_hold_stage);
    loopwork_hold_stage.issue_body = body;
    loopwork_hold_stage.never_ends = never_ends;
}

static void a_ticket_waits_for_a_run_that_names_its_file(ctest_t *test) {
    loopwork_hold_two("`tools/x.py`\\n## Done when\\n- [ ] it works\\n", true);
    CHECK(test, loopwork_hold_open());
    loopwork_hold_rounds(LOOPWORK_HOLD_FEW);
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.starts, 1);
    CHECK(test, loopwork_hold_says("#8: the run of #7 has to do with tools/x.py"));
}

static void a_ticket_waits_for_a_patch_that_touches_its_file(ctest_t *test) {
    static const char *const bodies[] = {"`tools/x.py`\\n## Done when\\n- [ ] it works\\n", "`tools/old.py`\\n## Done when\\n- [ ] it works\\n"};
    static const char *const words[] = {"#8: the patch of #7 has to do with tools/x.py", "#8: the patch of #7 has to do with tools/old.py"};
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        loopwork_hold_two("## Done when\\n- [ ] it works\\n", false);
        loopwork_hold_stage.places = 1;
        CHECK(test, loopwork_hold_open() && loopwork_hold_until(LOOPBOOK_WORKS));
        loopwork_hold_stage.places = 0;
        CHECK(test, loopwork_hold_until(LOOPBOOK_READING));
        loopwork_hold_stage.places = 1;
        loopwork_hold_stage.issue_body = bodies[index];
        loopwork_hold_rounds(LOOPWORK_HOLD_FEW);
        CHECK_EQ_U64(test, loopwork_hold_stage.counts.starts, 1);
        CHECK(test, loopwork_hold_says(words[index]));
    }
}

static void a_ticket_that_shares_no_file_starts(ctest_t *test) {
    loopwork_hold_two("`docs/x.md`\\n## Done when\\n- [ ] it works\\n", true);
    CHECK(test, loopwork_hold_open());
    loopwork_hold_rounds(LOOPWORK_HOLD_FEW);
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.starts, 2);
}

static void a_ticket_asked_for_does_not_wait_for_itself(ctest_t *test) {
    static const char asked[] =
        "{\"at\": 1777636000, \"what\": \"labelled\", \"issue\": 7, \"on\": true}\n"
        "{\"at\": 1777636000, \"what\": \"asked\", \"issue\": 7}\n";
    loopstage_init(&loopwork_hold_stage);
    loopwork_hold_stage.issue_body = "`tools/x.py`\\n## Done when\\n- [ ] it works\\n";
    loopwork_hold_stage.marked = true;
    loopstage_put(&loopwork_hold_stage, "journal.jsonl", asked);
    CHECK(test, loopwork_hold_open());
    loopwork_hold_rounds(LOOPWORK_HOLD_FEW);
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.starts, 1);
}

static void loopwork_hold_stop(const char *words) {
    const ports_kfs_t home = simfs_port(&loopwork_hold_stage.home.files);
    if (words != NULL) loopstage_put(&loopwork_hold_stage, "STOP", words);
    else (void)home.ops->remove(home.ctx, core_str_from_cstr("STOP"));
}

static void no_new_runs_lets_open_pull_requests_go_on(ctest_t *test) {
    loopstage_init(&loopwork_hold_stage);
    CHECK(test, loopwork_hold_press());
    loopwork_hold_stop("starts: a release");
    loopwork_hold_is_queued(test);
}

static void no_new_runs_asks_a_red_check_again(ctest_t *test) {
    static const char *const words[] = {"a release", "starts: a release"};
    for (uint32_t row = 0; row < sizeof words / sizeof words[0]; row++) {
        loopstage_init(&loopwork_hold_stage);
        loopwork_hold_stage.red = true;
        CHECK(test, loopwork_hold_press());
        loopwork_hold_stop(words[row]);
        loopwork_hold_is_not_queued(test);
        CHECK_EQ_U64(test, loopwork_hold_ticket()->reruns, row);
    }
}

static void no_new_runs_asks_nothing_of_the_factory(ctest_t *test) {
    loopstage_init(&loopwork_hold_stage);
    loopwork_hold_stop("starts: a release");
    CHECK(test, loopwork_hold_open());
    loopwork_hold_rounds(LOOPWORK_HOLD_FEW);
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.starts, 0);
    loopwork_hold_stop(NULL);
    CHECK(test, loopwork_hold_until(LOOPBOOK_READING));
    loopwork_hold_stop("starts: a release");
    loopstage_say(&loopwork_hold_stage, loopwork_hold_ticket()->run, loopwork_hold_ticket()->digest, "yes");
    loopwork_hold_rounds(LOOPWORK_HOLD_FEW);
    CHECK_EQ_I64(test, loopwork_hold_ticket()->state, LOOPBOOK_YES);
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.publishes, 0);
    loopwork_hold_stop(NULL);
    loopwork_hold_is_queued(test);
}

static void a_no_waits_while_no_new_runs_are_wished(ctest_t *test) {
    loopstage_init(&loopwork_hold_stage);
    CHECK(test, loopwork_hold_open() && loopwork_hold_until(LOOPBOOK_READING));
    loopwork_hold_stop("starts: a release");
    loopstage_say(&loopwork_hold_stage, loopwork_hold_ticket()->run, loopwork_hold_ticket()->digest, "no");
    loopwork_hold_rounds(LOOPWORK_HOLD_FEW);
    CHECK_EQ_I64(test, loopwork_hold_ticket()->state, LOOPBOOK_NO);
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.starts, 1);
    loopwork_hold_stop(NULL);
    loopwork_hold_rounds(LOOPWORK_HOLD_FEW);
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.starts, 2);
}

static void no_new_runs_closes_a_conflict_and_its_new_run_waits(ctest_t *test) {
    static const char *const words[] = {"a release", "starts: a release"};
    for (uint32_t row = 0; row < sizeof words / sizeof words[0]; row++) {
        loopstage_init(&loopwork_hold_stage);
        loopwork_hold_stage.conflicts = true;
        CHECK(test, loopwork_hold_press());
        loopwork_hold_stop(words[row]);
        loopwork_hold_rounds(LOOPWORK_HOLD_FEW);
        CHECK_EQ_U64(test, loopwork_hold_ticket()->conflicts, row);
        CHECK_EQ_U64(test, loopwork_hold_stage.counts.starts, 1);
        loopwork_hold_stop(NULL);
        CHECK(test, loopwork_hold_until(LOOPBOOK_READING));
        CHECK_EQ_U64(test, loopwork_hold_stage.counts.starts, 2);
    }
}

static void after_a_halt_nothing_is_queued(ctest_t *test) {
    loopwork *work = &loopwork_hold_work;
    loopstage_init(&loopwork_hold_stage);
    CHECK(test, loopwork_hold_press());
    looptext_fit(work->book.halt, sizeof work->book.halt, core_str_from_cstr("four of the last six"));
    loopwork_hold_stop("starts: a release");
    loopwork_hold_is_not_queued(test);
    work->book.halt[0] = '\0';
    loopwork_hold_is_queued(test);
}

static void after_a_halt_the_factory_is_asked_for_nothing(ctest_t *test) {
    static const char *const words[] = {"yes", "no"};
    loopwork *work = &loopwork_hold_work;
    for (uint32_t row = 0; row < sizeof words / sizeof words[0]; row++) {
        loopstage_init(&loopwork_hold_stage);
        CHECK(test, loopwork_hold_open() && loopwork_hold_until(LOOPBOOK_READING));
        looptext_fit(work->book.halt, sizeof work->book.halt, core_str_from_cstr("four of the last six"));
        loopstage_say(&loopwork_hold_stage, loopwork_hold_ticket()->run, loopwork_hold_ticket()->digest, words[row]);
        loopwork_hold_rounds(LOOPWORK_HOLD_FEW);
        CHECK_EQ_I64(test, loopwork_hold_ticket()->state, row == 0 ? LOOPBOOK_YES : LOOPBOOK_NO);
        CHECK_EQ_U64(test, loopwork_hold_stage.counts.publishes, 0);
        CHECK_EQ_U64(test, loopwork_hold_stage.counts.starts, 1);
    }
}

static bool loopwork_hold_asks(const char *words) {
    static char text[LOOPSTAGE_TEXT];
    const ports_kfs_t home = simfs_port(&loopwork_hold_stage.home.files);
    size_t length = 0;
    if (home.ops->read_all(home.ctx, core_str_from_cstr("asks.log"), (ports_room_t){text, sizeof text}, &length) != PORTS_KFS_OK) return false;
    return looptext_has((core_str_t){text, length}, words);
}

static void what_github_refuses_for_good_is_for_a_person(ctest_t *test) {
    static const char *const said[][2] = {{"rerun", "HAND #7 pull request #1020: its failed jobs cannot be started again: gh run"},
                                          {"close", "HAND #7 pull request #1020: it conflicts with main and cannot be closed: gh pr"}};
    for (size_t row = 0; row < sizeof said / sizeof said[0]; row++) {
        loopstage_init(&loopwork_hold_stage);
        loopwork_hold_stage.refused = said[row][0];
        loopwork_hold_stage.red = row == 0;
        loopwork_hold_stage.conflicts = row == 1;
        CHECK(test, loopwork_hold_press() && loopwork_hold_until(LOOPBOOK_PULL));
        loopwork_hold_rounds(LOOPWORK_HOLD_ROUNDS);
        CHECK_EQ_I64(test, loopwork_hold_ticket()->state, LOOPBOOK_PULL);
        loopwork_hold_stage.now += LOOPWORK_HOLD_QUARTER_MS;
        loopwork_hold_rounds(1);
        CHECK_EQ_I64(test, loopwork_hold_ticket()->state, LOOPBOOK_ASIDE);
        CHECK(test, loopwork_hold_asks(said[row][1]));
        CHECK_EQ_U64(test, loopwork_hold_work.book.results, row == 0 ? 2 : 1);
    }
}

static bool loopwork_hold_full(void) {
    static const char tickets[] = "[{\"issue\": 7, \"why\": \"a\"}, {\"issue\": 8, \"why\": \"b\"}, {\"issue\": 9, \"why\": \"c\"}]";
    loopwork_hold_two("## Done when\\n- [ ] it works\\n", true);
    loopstage_put(&loopwork_hold_stage, "tickets.json", tickets);
    loopwork_hold_stage.places = 1;
    loopwork_hold_stage.run[0] = (loopstage_run){.run = 6, .issue = 5, .project = 2, .state = LOOPSTAGE_RUNNING, .tree = true};
    loopwork_hold_stage.runs = 1;
    if (!loopwork_hold_open()) return false;
    loopwork_hold_work.conf.number[LOOPCONF_PAUSE] = LOOPWORK_HOLD_PAUSE;
    loopwork_hold_rounds(LOOPWORK_HOLD_ROUNDS);
    return true;
}

static void a_full_factory_is_asked_for_one_ticket_only(ctest_t *test) {
    CHECK(test, loopwork_hold_full());
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.asks, 1);
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.marks, 2);
    CHECK(test, !loopwork_hold_stage.marked);
    CHECK(test, !loopwork_hold_ticket()->ours);
    CHECK(test, loopwork_hold_says("the factory has 0 free places"));
    loopwork_hold_rounds(LOOPWORK_HOLD_PAUSE * LOOPWORK_HOLD_PAUSES - LOOPWORK_HOLD_ROUNDS);
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.asks, 1);
    loopwork_hold_rounds(1);
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.asks, 2);
    CHECK(test, loopbook_find(&loopwork_hold_work.book, 8) == NULL);
}

static void the_first_ticket_starts_when_a_run_of_others_ends(ctest_t *test) {
    CHECK(test, loopwork_hold_full());
    loopwork_hold_stage.run[0].state = LOOPSTAGE_READY;
    loopwork_hold_rounds(1);
    CHECK_EQ_U64(test, loopwork_hold_stage.counts.asks, 2);
    CHECK_EQ_I64(test, loopwork_hold_ticket()->state, LOOPBOOK_WORKS);
    CHECK(test, loopwork_hold_stage.marked);
}

static void only_the_one_word_ends_the_runs_at_work(ctest_t *test) {
    loopstage_init(&loopwork_hold_stage);
    loopwork_hold_stage.never_ends = true;
    CHECK(test, loopwork_hold_open() && loopwork_hold_until(LOOPBOOK_WORKS));
    loopwork_hold_stop("runs go on, nothing else does");
    loopwork_hold_rounds(LOOPWORK_HOLD_FEW);
    CHECK_EQ_I64(test, loopwork_hold_stage.run[0].state, LOOPSTAGE_RUNNING);
    loopwork_hold_stop("runs");
    loopwork_hold_rounds(1);
    CHECK_EQ_I64(test, loopwork_hold_stage.run[0].state, LOOPSTAGE_GONE);
}

CTEST_SUITE("loopwork_hold", {"a_green_pull_request_waits_for_a_good_deploy", a_green_pull_request_waits_for_a_good_deploy},
            {"a_green_pull_request_waits_for_the_end_of_a_quiet_time", a_green_pull_request_waits_for_the_end_of_a_quiet_time},
            {"a_patch_with_a_yes_waits_to_be_published", a_patch_with_a_yes_waits_to_be_published},
            {"a_deploy_that_cannot_be_asked_is_not_a_good_one", a_deploy_that_cannot_be_asked_is_not_a_good_one},
            {"an_old_run_is_not_the_one_just_asked_for", an_old_run_is_not_the_one_just_asked_for},
            {"a_pressed_run_keeps_its_build_output", a_pressed_run_keeps_its_build_output},
            {"the_guard_gets_the_list_of_the_base", the_guard_gets_the_list_of_the_base},
            {"a_base_without_a_list_gets_the_one_of_the_settings", a_base_without_a_list_gets_the_one_of_the_settings},
            {"a_ticket_waits_for_a_run_that_names_its_file", a_ticket_waits_for_a_run_that_names_its_file},
            {"a_ticket_waits_for_a_patch_that_touches_its_file", a_ticket_waits_for_a_patch_that_touches_its_file},
            {"a_ticket_that_shares_no_file_starts", a_ticket_that_shares_no_file_starts},
            {"a_ticket_asked_for_does_not_wait_for_itself", a_ticket_asked_for_does_not_wait_for_itself},
            {"no_new_runs_lets_open_pull_requests_go_on", no_new_runs_lets_open_pull_requests_go_on},
            {"no_new_runs_asks_a_red_check_again", no_new_runs_asks_a_red_check_again},
            {"no_new_runs_asks_nothing_of_the_factory", no_new_runs_asks_nothing_of_the_factory},
            {"a_no_waits_while_no_new_runs_are_wished", a_no_waits_while_no_new_runs_are_wished},
            {"no_new_runs_closes_a_conflict_and_its_new_run_waits", no_new_runs_closes_a_conflict_and_its_new_run_waits},
            {"after_a_halt_nothing_is_queued", after_a_halt_nothing_is_queued},
            {"what_github_refuses_for_good_is_for_a_person", what_github_refuses_for_good_is_for_a_person},
            {"after_a_halt_the_factory_is_asked_for_nothing", after_a_halt_the_factory_is_asked_for_nothing},
            {"a_full_factory_is_asked_for_one_ticket_only", a_full_factory_is_asked_for_one_ticket_only},
            {"the_first_ticket_starts_when_a_run_of_others_ends", the_first_ticket_starts_when_a_run_of_others_ends},
            {"only_the_one_word_ends_the_runs_at_work", only_the_one_word_ends_the_runs_at_work})
