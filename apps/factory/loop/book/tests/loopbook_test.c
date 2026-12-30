#include "apps/factory/loop/book/loopbook.h"
#include "apps/factory/loop/book/looppick.h"
#include "ctest/ctest.h"

enum { LOOPBOOK_TEST_WHY = 256, LOOPBOOK_TEST_NOW = 1000000 };

static loopbook loopbook_test_book;
static loopconf loopbook_test_conf;
static loopconf_order loopbook_test_order;
static loopread_rows loopbook_test_rows;
static looppick_list loopbook_test_list;
static looppick_verdicts loopbook_test_verdicts;
static loopgithub_pull loopbook_test_pull;
static loopevent loopbook_test_event;
static char loopbook_test_why[LOOPBOOK_TEST_WHY];

static loopevent *loopbook_test_say(loopevent_what what, int64_t issue) {
    loopbook_test_event = (loopevent){.what = what, .when = LOOPBOOK_TEST_NOW};
    loopbook_test_event.number[LOOPEVENT_ISSUE] = issue;
    return &loopbook_test_event;
}

static void loopbook_test_fold(void) {
    (void)loopbook_fold(&loopbook_test_book, &loopbook_test_event);
}

static void loopbook_test_plain(loopevent_what what, int64_t issue) {
    (void)loopbook_test_say(what, issue);
    loopbook_test_fold();
}

static void loopbook_test_started(int64_t issue, int64_t run) {
    loopbook_test_say(LOOPEVENT_STARTED, issue)->number[LOOPEVENT_RUN] = run;
    loopbook_test_fold();
}

static void loopbook_test_ended(const char *kind, const char *then, bool bad) {
    loopevent *event = loopbook_test_say(LOOPEVENT_ENDED, 7);
    event->number[LOOPEVENT_RUN] = 20;
    event->text[LOOPEVENT_KIND] = core_str_from_cstr(kind);
    event->text[LOOPEVENT_THEN] = core_str_from_cstr(then);
    event->flag[LOOPEVENT_BAD] = loopevent_flag_of(bad);
    loopbook_test_fold();
}

static void loopbook_test_word(int64_t issue, const char *word) {
    loopevent *event = loopbook_test_say(LOOPEVENT_WORD, 0);
    event->number[LOOPEVENT_FOR] = issue;
    event->text[LOOPEVENT_WORD_TEXT] = core_str_from_cstr(word);
    loopbook_test_fold();
}

static looppick_view loopbook_test_view(void) {
    loopbook_empty(&loopbook_test_book);
    loopbook_test_conf = (loopconf){0};
    loopbook_test_conf.number[LOOPCONF_RUNS_AT_ONCE] = 1;
    loopbook_test_conf.number[LOOPCONF_STARTS_A_DAY] = 2;
    loopbook_test_conf.number[LOOPCONF_OPEN_AT_ONCE] = 1;
    loopbook_test_conf.unread_at_once = 1;
    loopbook_test_rows.count = 0;
    loopbook_test_order.count = 3;
    for (int64_t index = 0; index < 3; index++) loopbook_test_order.ticket[index].issue = 7 + index;
    return (looppick_view){.conf = &loopbook_test_conf, .order = &loopbook_test_order, .rows = &loopbook_test_rows, .now = LOOPBOOK_TEST_NOW};
}

static const char *loopbook_test_start(const looppick_view *view) {
    core_buf_t why;
    (void)core_buf_init(&why, loopbook_test_why, sizeof loopbook_test_why);
    (void)looppick_may_start(view, &loopbook_test_book, &why);
    return loopbook_test_why;
}

static void patches_that_wait_for_a_reading_have_their_own_limit(ctest_t *test) {
    enum { UNREAD = 2, OPEN = 3 };
    const looppick_view view = loopbook_test_view();
    loopbook_test_conf.number[LOOPCONF_STARTS_A_DAY] = OPEN + 1;
    loopbook_test_conf.number[LOOPCONF_OPEN_AT_ONCE] = OPEN;
    loopbook_test_conf.unread_at_once = UNREAD;
    loopbook_test_plain(LOOPEVENT_ASKED_READING, 7);
    CHECK_EQ_STR(test, loopbook_test_start(&view), "");
    loopbook_test_plain(LOOPEVENT_ASKED_READING, 8);
    CHECK_EQ_STR(test, loopbook_test_start(&view), "2 patches wait for their reading");
    loopbook_test_plain(LOOPEVENT_YES, 7);
    CHECK_EQ_STR(test, loopbook_test_start(&view), "");
    loopbook_test_plain(LOOPEVENT_QUEUED, 9);
    CHECK_EQ_STR(test, loopbook_test_start(&view), "3 finished pieces wait to be read or to land");
}

static void failures_count_together(ctest_t *test) {
    const loopbook_ticket *ticket;
    (void)loopbook_test_view();
    loopbook_test_ended("failed", "again", true);
    loopbook_test_ended("network", "again", false);
    ticket = loopbook_find(&loopbook_test_book, 7);
    CHECK(test, ticket != NULL);
    CHECK_EQ_I64(test, ticket->state, LOOPBOOK_AGAIN);
    CHECK_EQ_U64(test, loopbook_so_far(ticket, LOOPRULES_EMPTY), 1);
    CHECK_EQ_U64(test, loopbook_so_far(ticket, LOOPRULES_NETWORK), 1);
    loopbook_test_ended("lost", "again", false);
    CHECK_EQ_U64(test, loopbook_so_far(ticket, LOOPRULES_NETWORK), 0);
    loopbook_test_ended("silent", "again", false);
    CHECK_EQ_U64(test, loopbook_so_far(ticket, LOOPRULES_FAILED), 1);
    CHECK_EQ_U64(test, loopbook_so_far(ticket, LOOPRULES_SILENT), 1);
    CHECK(test, loopbook_has_seen(&loopbook_test_book, 20) && !loopbook_has_seen(&loopbook_test_book, 21));
}

static void all_endings_together_have_an_end(ctest_t *test) {
    static const char *const kinds[] = {"network", "lost"};
    const loopbook_ticket *ticket;
    (void)loopbook_test_view();
    for (uint32_t turn = 0; turn < LOOPBOOK_ENDS; turn++) {
        ticket = loopbook_find(&loopbook_test_book, 7);
        CHECK(test, ticket == NULL || looprules_rule(LOOPRULES_LOST, loopbook_so_far(ticket, LOOPRULES_LOST)).then == LOOPRULES_AGAIN);
        loopbook_test_ended(kinds[turn % 2u], "again", false);
        loopbook_test_ended("limit", "again", false);
    }
    loopbook_test_ended("limit", "again", false);
    ticket = loopbook_find(&loopbook_test_book, 7);
    CHECK_EQ_I64(test, looprules_rule(LOOPRULES_LOST, loopbook_so_far(ticket, LOOPRULES_LOST)).then, LOOPRULES_ASIDE);
    CHECK_EQ_I64(test, looprules_rule(LOOPRULES_NETWORK, loopbook_so_far(ticket, LOOPRULES_NETWORK)).then, LOOPRULES_ASIDE);
    CHECK_EQ_I64(test, looprules_rule(LOOPRULES_CONFLICT, loopbook_so_far(ticket, LOOPRULES_CONFLICT)).then, LOOPRULES_ASIDE);
    CHECK(test, loopbook_ended_often(ticket));
    CHECK_EQ_I64(test, looprules_rule(LOOPRULES_LOGIN, loopbook_so_far(ticket, LOOPRULES_LOGIN)).then, LOOPRULES_AGAIN);
    CHECK_EQ_U64(test, loopbook_so_far(ticket, LOOPRULES_LIMIT), LOOPBOOK_ENDS + 1u);
}

static void conflicts_count_whatever_lies_between(ctest_t *test) {
    (void)loopbook_test_view();
    loopbook_test_ended("conflict", "again", false);
    loopbook_test_ended("lost", "again", false);
    CHECK_EQ_U64(test, loopbook_so_far(loopbook_find(&loopbook_test_book, 7), LOOPRULES_CONFLICT), 1);
    CHECK(test, !loopbook_ended_often(loopbook_find(&loopbook_test_book, 7)));
}

static void steps_count_whatever_lies_between(ctest_t *test) {
    (void)loopbook_test_view();
    loopbook_test_ended("steps", "no", false);
    loopbook_test_ended("limit", "again", false);
    CHECK_EQ_U64(test, loopbook_so_far(loopbook_find(&loopbook_test_book, 7), LOOPRULES_STEPS), 1);
    loopbook_test_plain(LOOPEVENT_RETRY, 7);
    CHECK_EQ_U64(test, loopbook_so_far(loopbook_find(&loopbook_test_book, 7), LOOPRULES_STEPS), 0);
}

static void only_a_red_check_leaves_a_pull_request(ctest_t *test) {
    static const loopevent_what last[] = {LOOPEVENT_NO, LOOPEVENT_RED};
    for (size_t row = 0; row < sizeof last / sizeof last[0]; row++) {
        const loopbook_ticket *ticket;
        (void)loopbook_test_view();
        loopbook_test_started(7, 20);
        loopbook_test_say(LOOPEVENT_RED, 7)->number[LOOPEVENT_PULL_NUMBER] = 1020;
        loopbook_test_fold();
        loopbook_test_plain(last[row], 7);
        loopbook_test_started(7, 30);
        ticket = loopbook_find(&loopbook_test_book, 7);
        CHECK_EQ_I64(test, ticket->leaves, row == 1 ? 1020 : 0);
        CHECK_EQ_I64(test, ticket->pull, 0);
    }
}

static void four_of_six_are_too_many(ctest_t *test) {
    (void)loopbook_test_view();
    for (uint32_t index = 0; index < 3; index++) loopbook_test_ended("failed", "again", true);
    CHECK(test, !loopbook_too_many_bad(&loopbook_test_book));
    for (uint32_t index = 0; index < 3; index++) loopbook_test_plain(LOOPEVENT_YES, 7);
    loopbook_test_ended("failed", "again", true);
    CHECK(test, !loopbook_too_many_bad(&loopbook_test_book));
    for (uint32_t index = 0; index < 3; index++) loopbook_test_ended("failed", "again", true);
    CHECK(test, loopbook_too_many_bad(&loopbook_test_book));
    loopbook_test_plain(LOOPEVENT_GO, 0);
    CHECK(test, !loopbook_too_many_bad(&loopbook_test_book));
}

static void a_retry_forgets_all_but_the_mark(ctest_t *test) {
    const loopbook_ticket *ticket;
    (void)loopbook_test_view();
    loopbook_test_started(7, 20);
    loopbook_test_say(LOOPEVENT_LABELLED, 7)->flag[LOOPEVENT_ON] = LOOPEVENT_TRUE;
    loopbook_test_fold();
    loopbook_test_ended("failed", "aside", true);
    loopbook_test_plain(LOOPEVENT_RETRY, 7);
    ticket = loopbook_find(&loopbook_test_book, 7);
    CHECK(test, ticket != NULL && ticket->ours && ticket->state == LOOPBOOK_NEW);
    CHECK(test, ticket->run == 0 && ticket->failures == 0 && ticket->tries == 0 && ticket->readers == 1);
}

static void a_start_has_its_limits(ctest_t *test) {
    looppick_view view = loopbook_test_view();
    CHECK_EQ_STR(test, loopbook_test_start(&view), "");
    view.hold = core_str_from_cstr("stop");
    CHECK_EQ_STR(test, loopbook_test_start(&view), "on hold: stop");
    view.hold = (core_str_t){NULL, 0};
    loopbook_test_conf.number[LOOPCONF_DISK_FLOOR] = 5;
    CHECK_EQ_STR(test, loopbook_test_start(&view), "only 0 GB free on the disk");
    view.disk_gb = 5;
    loopbook_test_started(7, 20);
    loopbook_test_rows.count = 1;
    loopbook_test_rows.row[0] = (loopread_row){.run = 20, .issue = 7};
    CHECK_EQ_STR(test, loopbook_test_start(&view), "1 patches wait for their reading");
    loopbook_test_conf.unread_at_once = 2;
    CHECK_EQ_STR(test, loopbook_test_start(&view), "1 finished pieces wait to be read or to land");
    loopbook_test_conf.number[LOOPCONF_OPEN_AT_ONCE] = 2;
    CHECK_EQ_STR(test, loopbook_test_start(&view), "");
    loopbook_test_conf.number[LOOPCONF_OPEN_AT_ONCE] = 1;
    loopbook_test_plain(LOOPEVENT_PULL, 7);
    CHECK_EQ_STR(test, loopbook_test_start(&view), "1 finished pieces wait to be read or to land");
    loopbook_test_started(7, 30);
    loopbook_test_rows.row[0] = (loopread_row){.run = 30, .issue = 7};
    CHECK_EQ_STR(test, loopbook_test_start(&view), "the budget of 2 runs in 24 hours is used");
    loopbook_test_rows.row[0].works = true;
    CHECK_EQ_STR(test, loopbook_test_start(&view), "all places are taken: 1");
    loopbook_test_say(LOOPEVENT_REST, 0)->number[LOOPEVENT_UNTIL] = LOOPBOOK_TEST_NOW + 61;
    loopbook_test_fold();
    CHECK_EQ_STR(test, loopbook_test_start(&view), "rests for 2 min");
}

static void begun_goes_before_a_word_before_the_list(ctest_t *test) {
    const looppick_view view = loopbook_test_view();
    loopbook_test_word(9, "first");
    looppick_next(&view, &loopbook_test_book, &loopbook_test_list);
    CHECK_EQ_U64(test, loopbook_test_list.count, 3);
    CHECK_EQ_I64(test, loopbook_test_list.issue[0], 9);
    loopbook_test_plain(LOOPEVENT_ASKED, 8);
    loopbook_test_word(7, "later");
    looppick_next(&view, &loopbook_test_book, &loopbook_test_list);
    CHECK_EQ_U64(test, loopbook_test_list.count, 2);
    CHECK_EQ_I64(test, loopbook_test_list.issue[0], 8);
    CHECK_EQ_I64(test, loopbook_test_list.issue[1], 9);
    loopbook_test_word(7, "free");
    looppick_next(&view, &loopbook_test_book, &loopbook_test_list);
    CHECK_EQ_U64(test, loopbook_test_list.count, 3);
}

static void a_held_ticket_takes_no_place(ctest_t *test) {
    static const loopevent_what whats[] = {LOOPEVENT_ASKED_READING, LOOPEVENT_YES, LOOPEVENT_PRESSED, LOOPEVENT_PULL, LOOPEVENT_QUEUED};
    for (size_t index = 0; index < sizeof whats / sizeof whats[0]; index++) {
        const looppick_view view = loopbook_test_view();
        loopbook_test_plain(whats[index], 7);
        CHECK(test, loopbook_test_start(&view)[0] != '\0');
        loopbook_test_word(7, "hold");
        loopbook_test_word(7, "hold");
        CHECK_EQ_STR(test, loopbook_test_start(&view), "");
        CHECK_EQ_I64(test, loopbook_late(&loopbook_test_book, LOOPBOOK_TEST_NOW * 2, 1), 0);
        loopbook_test_word(7, "free");
        CHECK(test, loopbook_test_start(&view)[0] != '\0');
    }
}

static void a_held_run_takes_its_place_until_the_list_is_read_again(ctest_t *test) {
    const looppick_view view = loopbook_test_view();
    loopbook_test_rows.count = 1;
    loopbook_test_rows.row[0] = (loopread_row){.run = 10, .issue = 9};
    loopbook_test_started(7, 20);
    loopbook_test_word(7, "hold");
    CHECK_EQ_STR(test, loopbook_test_start(&view), "all places are taken: 1");
    loopbook_test_rows.row[0].run = 30;
    CHECK_EQ_STR(test, loopbook_test_start(&view), "");
}

static const char *loopbook_test_reader = "ben";

static looppick_answer loopbook_test_answer(uint32_t count, const char *digest, const char *word) {
    const loopbook_ticket *ticket = loopbook_find(&loopbook_test_book, 7);
    loopbook_test_verdicts.count = count;
    loopbook_test_verdicts.verdict[0] = (looppick_verdict){.digest = core_str_from_cstr("aa"), .word = core_str_from_cstr("yes")};
    loopbook_test_verdicts.verdict[0].reader = core_str_from_cstr("anna");
    loopbook_test_verdicts.verdict[1] = (looppick_verdict){.digest = core_str_from_cstr(digest), .word = core_str_from_cstr(word)};
    loopbook_test_verdicts.verdict[1].reader = core_str_from_cstr(loopbook_test_reader);
    return looppick_verdict_step(ticket, &loopbook_test_verdicts);
}

static void a_yes_counts_for_one_digest_and_all_readers(ctest_t *test) {
    loopevent *event;
    (void)loopbook_test_view();
    event = loopbook_test_say(LOOPEVENT_ASKED_READING, 7);
    event->text[LOOPEVENT_DIGEST] = core_str_from_cstr("aa");
    event->number[LOOPEVENT_READERS] = 2;
    loopbook_test_fold();
    CHECK_EQ_I64(test, loopbook_test_answer(1, "", ""), LOOPPICK_WAIT);
    CHECK_EQ_I64(test, loopbook_test_answer(2, "aa", "yes"), LOOPPICK_YES);
    CHECK_EQ_I64(test, loopbook_test_answer(2, "ab", "yes"), LOOPPICK_OTHER);
    CHECK_EQ_I64(test, loopbook_test_answer(2, "aa", "no"), LOOPPICK_NO);
    CHECK_EQ_I64(test, loopbook_test_answer(0, "", ""), LOOPPICK_WAIT);
}

static void two_readers_have_two_names(ctest_t *test) {
    static const char *const wrong[] = {"anna", "", "-", "Ben", "a name", "a23456789012345678901234567890123456789012"};
    loopevent *event;
    (void)loopbook_test_view();
    event = loopbook_test_say(LOOPEVENT_ASKED_READING, 7);
    event->text[LOOPEVENT_DIGEST] = core_str_from_cstr("aa");
    event->number[LOOPEVENT_READERS] = 2;
    loopbook_test_fold();
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        loopbook_test_reader = wrong[index];
        CHECK_EQ_I64(test, loopbook_test_answer(2, "aa", "yes"), LOOPPICK_WAIT);
        CHECK_EQ_I64(test, loopbook_test_answer(2, "aa", "no"), LOOPPICK_NO);
    }
    loopbook_test_reader = "ben";
    CHECK_EQ_I64(test, loopbook_test_answer(2, "aa", "yes"), LOOPPICK_YES);
}

static looppick_step loopbook_test_step(const char *tree, bool red) {
    const loopbook_ticket *ticket = loopbook_find(&loopbook_test_book, 7);
    loopbook_test_pull = (loopgithub_pull){.state = core_str_from_cstr("OPEN"), .head = core_str_from_cstr("hh"), .parents = 1};
    loopbook_test_pull.tree = core_str_from_cstr(tree);
    loopbook_test_pull.parent[0] = core_str_from_cstr("bb");
    loopbook_test_pull.red = red;
    loopbook_test_pull.green = !red;
    return looppick_pull_step(ticket, &loopbook_test_pull, 1, LOOPBOOK_TEST_NOW);
}

static void a_changed_branch_is_left_alone(ctest_t *test) {
    loopevent *event;
    (void)loopbook_test_view();
    event = loopbook_test_say(LOOPEVENT_PULL, 7);
    event->number[LOOPEVENT_PULL_NUMBER] = 3;
    event->text[LOOPEVENT_TREE] = core_str_from_cstr("tt");
    event->text[LOOPEVENT_BASE] = core_str_from_cstr("bb");
    event->text[LOOPEVENT_HEAD] = core_str_from_cstr("hh");
    loopbook_test_fold();
    CHECK_EQ_I64(test, loopbook_test_step("tt", false), LOOPPICK_QUEUE);
    CHECK_EQ_I64(test, loopbook_test_step("other", false), LOOPPICK_MOVED);
    CHECK_EQ_I64(test, loopbook_test_step("tt", true), LOOPPICK_RERUN);
    loopbook_test_plain(LOOPEVENT_RERUN, 7);
    CHECK_EQ_I64(test, loopbook_test_step("tt", true), LOOPPICK_STAY);
}

static void a_quiet_time_or_a_red_deploy_holds_the_landing(ctest_t *test) {
    core_buf_t why;
    const core_str_t noon = core_str_from_cstr("2026-05-01T12:00");
    (void)core_buf_init(&why, loopbook_test_why, sizeof loopbook_test_why);
    loopbook_test_conf = (loopconf){0};
    CHECK(test, looppick_may_land(&loopbook_test_conf, noon, (core_str_t){NULL, 0}, &why));
    loopbook_test_conf.deploy = core_str_from_cstr("deploy.yml");
    CHECK(test, looppick_may_land(&loopbook_test_conf, noon, core_str_from_cstr("success"), &why));
    CHECK(test, !looppick_may_land(&loopbook_test_conf, noon, core_str_from_cstr("failure"), &why));
    CHECK(test, !looppick_may_land(&loopbook_test_conf, noon, (core_str_t){NULL, 0}, &why));
    loopbook_test_conf.quiet[0] = (loopconf_time){noon, core_str_from_cstr("2026-05-01T13:00")};
    loopbook_test_conf.quiet_count = 1;
    CHECK(test, !looppick_may_land(&loopbook_test_conf, noon, core_str_from_cstr("success"), &why));
    CHECK(test, looppick_may_land(&loopbook_test_conf, core_str_from_cstr("2026-05-01T13:00"), core_str_from_cstr("success"), &why));
}

static void a_word_first_needs_no_place_on_the_list(ctest_t *test) {
    const looppick_view view = loopbook_test_view();
    loopbook_test_word(55, "first");
    loopbook_test_word(56, "later");
    looppick_next(&view, &loopbook_test_book, &loopbook_test_list);
    CHECK_EQ_U64(test, loopbook_test_list.count, 4);
    CHECK_EQ_I64(test, loopbook_test_list.issue[0], 55);
    CHECK_EQ_I64(test, loopbook_test_list.issue[1], 7);
    loopbook_test_word(9, "first");
    looppick_next(&view, &loopbook_test_book, &loopbook_test_list);
    CHECK_EQ_U64(test, loopbook_test_list.count, 4);
    CHECK_EQ_I64(test, loopbook_test_list.issue[0], 9);
    CHECK_EQ_I64(test, loopbook_test_list.issue[1], 55);
    loopbook_test_word(55, "free");
    looppick_next(&view, &loopbook_test_book, &loopbook_test_list);
    CHECK_EQ_U64(test, loopbook_test_list.count, 3);
}

static void only_trees_of_own_runs_are_kept_until_tidied(ctest_t *test) {
    loopevent *event;
    (void)loopbook_test_view();
    loopbook_test_started(7, 20);
    event = loopbook_test_say(LOOPEVENT_STARTED, 8);
    event->number[LOOPEVENT_RUN] = 30;
    event->flag[LOOPEVENT_FOUND] = LOOPEVENT_TRUE;
    loopbook_test_fold();
    CHECK_EQ_U64(test, loopbook_test_book.trees, 1);
    CHECK_EQ_I64(test, loopbook_test_book.tree[0], 20);
    for (int64_t run = 1; run <= LOOPBOOK_TREES; run++) loopbook_test_started(7, 100 + run);
    CHECK_EQ_U64(test, loopbook_test_book.trees, LOOPBOOK_TREES);
    CHECK_EQ_I64(test, loopbook_test_book.tree[0], 101);
    event = loopbook_test_say(LOOPEVENT_TIDIED, 0);
    event->number[LOOPEVENT_RUN] = 101;
    loopbook_test_fold();
    CHECK_EQ_U64(test, loopbook_test_book.trees, LOOPBOOK_TREES - 1);
    CHECK_EQ_I64(test, loopbook_test_book.tree[0], 102);
}

static void a_refused_start_goes_back_to_the_state_before(ctest_t *test) {
    (void)loopbook_test_view();
    loopbook_test_started(7, 20);
    loopbook_test_ended("restarted", "again", false);
    (void)loopbook_test_say(LOOPEVENT_ASKED, 7);
    loopbook_test_fold();
    (void)loopbook_test_say(LOOPEVENT_REFUSED, 7);
    loopbook_test_fold();
    CHECK_EQ_I64(test, loopbook_find(&loopbook_test_book, 7)->state, LOOPBOOK_AGAIN);
    (void)loopbook_test_say(LOOPEVENT_ASKED, 8);
    loopbook_test_fold();
    (void)loopbook_test_say(LOOPEVENT_REFUSED, 8);
    loopbook_test_fold();
    CHECK_EQ_I64(test, loopbook_find(&loopbook_test_book, 8)->state, LOOPBOOK_NEW);
}

static void a_run_not_yet_on_the_list_takes_its_place(ctest_t *test) {
    const looppick_view view = loopbook_test_view();
    loopbook_test_conf.number[LOOPCONF_OPEN_AT_ONCE] = 2;
    loopbook_test_conf.unread_at_once = 2;
    CHECK_EQ_STR(test, loopbook_test_start(&view), "");
    loopbook_test_started(7, 20);
    CHECK_EQ_STR(test, loopbook_test_start(&view), "all places are taken: 1");
    loopbook_test_rows.count = 1;
    loopbook_test_rows.row[0] = (loopread_row){.run = 20, .issue = 7};
    CHECK_EQ_STR(test, loopbook_test_start(&view), "");
    loopbook_test_conf.number[LOOPCONF_RUNS_AT_ONCE] = 2;
    loopbook_test_conf.unread_at_once = 1;
    CHECK_EQ_STR(test, loopbook_test_start(&view), "1 patches wait for their reading");
    loopbook_test_rows.row[0].works = true;
    CHECK_EQ_STR(test, loopbook_test_start(&view), "");
}

static void only_a_run_that_worked_sets_the_count_of_66_back(ctest_t *test) {
    static const struct {
        loopevent_what what;
        uint32_t left;
    } rows[] = {{LOOPEVENT_ASKED_READING, 0}, {LOOPEVENT_NO, 0}, {LOOPEVENT_ASIDE, 0}, {LOOPEVENT_GO, 0}, {LOOPEVENT_QUEUED, 1}};
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        (void)loopbook_test_view();
        loopbook_test_started(7, 20);
        loopbook_test_ended("machine", "again", false);
        loopbook_test_started(8, 30);
        loopbook_test_plain(rows[index].what, 8);
        CHECK_EQ_U64(test, loopbook_test_book.not_ready, rows[index].left);
    }
    (void)loopbook_test_view();
    loopbook_test_started(8, 10);
    loopbook_test_plain(LOOPEVENT_ASKED_READING, 8);
    loopbook_test_started(7, 20);
    loopbook_test_ended("machine", "again", false);
    loopbook_test_plain(LOOPEVENT_NO, 8);
    loopbook_test_ended("lost", "again", false);
    CHECK_EQ_U64(test, loopbook_test_book.not_ready, 1);
}

CTEST_SUITE("loopbook", {"failures_count_together", failures_count_together}, {"all_endings_together_have_an_end", all_endings_together_have_an_end},
            {"steps_count_whatever_lies_between", steps_count_whatever_lies_between},
            {"conflicts_count_whatever_lies_between", conflicts_count_whatever_lies_between},
            {"four_of_six_are_too_many", four_of_six_are_too_many},
            {"a_retry_forgets_all_but_the_mark", a_retry_forgets_all_but_the_mark}, {"a_start_has_its_limits", a_start_has_its_limits},
            {"only_a_red_check_leaves_a_pull_request", only_a_red_check_leaves_a_pull_request},
            {"begun_goes_before_a_word_before_the_list", begun_goes_before_a_word_before_the_list},
            {"a_held_ticket_takes_no_place", a_held_ticket_takes_no_place},
            {"a_held_run_takes_its_place_until_the_list_is_read_again", a_held_run_takes_its_place_until_the_list_is_read_again},
            {"two_readers_have_two_names", two_readers_have_two_names},
            {"a_yes_counts_for_one_digest_and_all_readers", a_yes_counts_for_one_digest_and_all_readers},
            {"a_changed_branch_is_left_alone", a_changed_branch_is_left_alone},
            {"a_quiet_time_or_a_red_deploy_holds_the_landing", a_quiet_time_or_a_red_deploy_holds_the_landing},
            {"a_word_first_needs_no_place_on_the_list", a_word_first_needs_no_place_on_the_list},
            {"only_trees_of_own_runs_are_kept_until_tidied", only_trees_of_own_runs_are_kept_until_tidied},
            {"a_refused_start_goes_back_to_the_state_before", a_refused_start_goes_back_to_the_state_before},
            {"a_run_not_yet_on_the_list_takes_its_place", a_run_not_yet_on_the_list_takes_its_place},
            {"only_a_run_that_worked_sets_the_count_of_66_back", only_a_run_that_worked_sets_the_count_of_66_back},
            {"patches_that_wait_for_a_reading_have_their_own_limit", patches_that_wait_for_a_reading_have_their_own_limit})
