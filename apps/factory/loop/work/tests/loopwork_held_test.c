#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/status/loopstatus.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum { LOOPWORK_HELD_ROUNDS = 40, LOOPWORK_HELD_FEW = 5, LOOPWORK_HELD_ROUND_MS = 1000, LOOPWORK_HELD_LONG_MS = 1800000, LOOPWORK_HELD_PULL = 1020 };

typedef struct loopwork_held_row {
    loopbook_state state;
    const char *settings;
    void (*before)(loopstage *stage);
    void (*meanwhile)(loopstage *stage);
    bool (*goes_on)(void);
} loopwork_held_row;

static const char loopwork_held_deploys[] = "\"deploy\":\"deploy.yml\"";
static const char loopwork_held_checks[] =
    "\"check_image\":\"box@sha256:1\",\"check_tools\":\"/tools/one\",\"gate_mirror\":\"/gates\",\"check_minutes\":7";
static const char loopwork_held_log[] = "ci green\tstep\t2026-05-01T12:00:00.1234567Z 3 is not 4\n";
static const char loopwork_held_hold[] = "{\"what\": \"word\", \"for\": 7, \"word\": \"hold\"}\n";
static const char loopwork_held_free[] = "{\"what\": \"word\", \"for\": 7, \"word\": \"free\"}\n";
static loopwork loopwork_held_work;
static loopstage loopwork_held_stage;

static const loopbook_ticket *loopwork_held_ticket(void) {
    static loopbook_ticket none;
    const loopbook_ticket *ticket = loopbook_find(&loopwork_held_work.book, LOOPSTAGE_ISSUE);
    return ticket != NULL ? ticket : &none;
}

static bool loopwork_held_open(void) {
    loopwork *work = &loopwork_held_work;
    memset(work->wait, 0, sizeof work->wait);
    memset(work->looked_ms, 0, sizeof work->looked_ms);
    return loopwork_open(work, &loopwork_held_stage.world) && loopwork_read_settings(work) && loopwork_read_journal(work, true);
}

static void loopwork_held_rounds(uint32_t rounds, int64_t milliseconds) {
    for (uint32_t round = 0; round < rounds; round++) {
        loopwork_held_stage.now += milliseconds;
        loopwork_round(&loopwork_held_work);
    }
}

static void loopwork_held_few(void) {
    loopwork_held_rounds(LOOPWORK_HELD_FEW, LOOPWORK_HELD_ROUND_MS);
}

static void loopwork_held_long(void) {
    loopwork_held_rounds(LOOPWORK_HELD_FEW, LOOPWORK_HELD_LONG_MS);
}

static void loopwork_held_says(const char *word) {
    const loopbook_ticket *ticket = loopwork_held_ticket();
    if (ticket->digest[0] != '\0') loopstage_say(&loopwork_held_stage, ticket->run, ticket->digest, word);
}

static bool loopwork_held_until(loopbook_state state, const char *answer) {
    for (uint32_t round = 0; round < LOOPWORK_HELD_ROUNDS && loopwork_held_ticket()->state != state; round++) {
        if (loopwork_held_ticket()->state == LOOPBOOK_READING) loopwork_held_says(answer);
        loopwork_held_rounds(1, LOOPWORK_HELD_ROUND_MS);
    }
    return loopwork_held_ticket()->state == state;
}

static bool loopwork_held_has(const char *file, const char *words) {
    static char text[LOOPSTAGE_TEXT];
    const ports_kfs_t home = simfs_port(&loopwork_held_stage.home.files);
    size_t length = 0;
    if (home.ops->read_all(home.ctx, core_str_from_cstr(file), (ports_room_t){text, sizeof text}, &length) != PORTS_KFS_OK) return false;
    return looptext_has((core_str_t){text, length}, words);
}

static void loopwork_held_order(const char *order) {
    loopstage_put(&loopwork_held_stage, "orders", order);
}

static bool loopwork_held_reach(const loopwork_held_row *row) {
    loopstage_init(&loopwork_held_stage);
    if (row->settings != NULL) loopstage_add_settings(&loopwork_held_stage, row->settings);
    if (row->before != NULL) row->before(&loopwork_held_stage);
    return loopwork_held_open() && loopwork_held_until(row->state, row->state == LOOPBOOK_NO ? "no" : "yes");
}

static bool loopwork_held_did_the_same(const loopstage_counts *before) {
    const loopstage_counts *now = &loopwork_held_stage.counts;
    return now->starts == before->starts && now->agains == before->agains && now->publishes == before->publishes && now->queues == before->queues
           && now->leaves == before->leaves && now->reruns == before->reruns && now->closes == before->closes && now->marks == before->marks
           && now->checks == before->checks && now->discards == before->discards;
}

static void loopwork_held_runs_on(loopstage *stage) {
    stage->never_ends = true;
}

static void loopwork_held_run_ends(loopstage *stage) {
    stage->never_ends = false;
}

static void loopwork_held_deploy_fails(loopstage *stage) {
    stage->deploy = "failure";
}

static void loopwork_held_deploy_is_good(loopstage *stage) {
    stage->deploy = "success";
}

static void loopwork_held_reader_says_yes(loopstage *stage) {
    (void)stage;
    loopwork_held_says("yes");
}

static void loopwork_held_no_place(loopstage *stage) {
    stage->again_refused = "busy: another run is at work";
}

static void loopwork_held_a_place(loopstage *stage) {
    stage->again_refused = NULL;
}

static void loopwork_held_publish_is_lost(loopstage *stage) {
    stage->loses_publish = true;
}

static void loopwork_held_publish_works(loopstage *stage) {
    stage->loses_publish = false;
}

static void loopwork_held_is_red(loopstage *stage) {
    stage->red = true;
    stage->reds = 1;
    stage->log = loopwork_held_log;
}

static void loopwork_held_conflicts(loopstage *stage) {
    stage->conflicts = true;
}

static void loopwork_held_queue_waits(loopstage *stage) {
    stage->queue_waits = true;
}

static void loopwork_held_falls_out(loopstage *stage) {
    stage->run[0].queued = false;
}

static void loopwork_held_agent_fails(loopstage *stage) {
    stage->end_state = "agent failed";
}

static bool loopwork_held_is_done(void) {
    return loopwork_held_until(LOOPBOOK_DONE, "yes") && loopwork_held_stage.counts.publishes == 1 && loopwork_held_stage.counts.starts == 1;
}

static bool loopwork_held_is_read(void) {
    return loopwork_held_until(LOOPBOOK_READING, "yes") && loopwork_held_stage.counts.starts == 1;
}

static bool loopwork_held_is_checked(void) {
    loopwork_held_few();
    return loopwork_held_stage.counts.checks == 1;
}

static bool loopwork_held_is_tried_again(void) {
    loopwork_held_long();
    return loopwork_held_stage.counts.starts == 2;
}

static bool loopwork_held_starts_failed_jobs(void) {
    loopwork_held_few();
    return loopwork_held_stage.counts.reruns == 1;
}

static bool loopwork_held_is_closed(void) {
    loopwork_held_few();
    return loopwork_held_stage.counts.leaves == 1;
}

static bool loopwork_held_is_queued_again(void) {
    loopwork_held_few();
    return loopwork_held_stage.counts.queues == 2;
}

static const loopwork_held_row loopwork_held_table[] = {
    {LOOPBOOK_NEW, NULL, NULL, NULL, loopwork_held_is_done},
    {LOOPBOOK_WORKS, NULL, loopwork_held_runs_on, loopwork_held_run_ends, loopwork_held_is_read},
    {LOOPBOOK_WORKS, loopwork_held_checks, loopwork_held_runs_on, loopwork_held_run_ends, loopwork_held_is_checked},
    {LOOPBOOK_READING, NULL, NULL, loopwork_held_reader_says_yes, loopwork_held_is_done},
    {LOOPBOOK_YES, loopwork_held_deploys, loopwork_held_deploy_fails, loopwork_held_deploy_is_good, loopwork_held_is_done},
    {LOOPBOOK_NO, NULL, loopwork_held_no_place, loopwork_held_a_place, loopwork_held_is_tried_again},
    {LOOPBOOK_AGAIN, NULL, loopwork_held_agent_fails, NULL, loopwork_held_is_tried_again},
    {LOOPBOOK_PRESSED, NULL, loopwork_held_publish_is_lost, loopwork_held_publish_works, loopwork_held_is_done},
    {LOOPBOOK_PULL, NULL, loopwork_held_is_red, NULL, loopwork_held_starts_failed_jobs},
    {LOOPBOOK_PULL, NULL, loopwork_held_conflicts, NULL, loopwork_held_is_closed},
    {LOOPBOOK_PULL, NULL, NULL, NULL, loopwork_held_is_done},
    {LOOPBOOK_QUEUED, NULL, loopwork_held_queue_waits, loopwork_held_falls_out, loopwork_held_is_queued_again},
};

static bool loopwork_held_nothing_is_done(const loopwork_held_row *row) {
    const loopstage_counts before = loopwork_held_stage.counts;
    loopwork_held_order(loopwork_held_hold);
    loopwork_held_few();
    if (row->meanwhile != NULL) row->meanwhile(&loopwork_held_stage);
    loopwork_held_long();
    loopwork_held_order(loopwork_held_hold);
    if (!loopwork_held_open()) return false;
    loopwork_held_long();
    return loopwork_held_did_the_same(&before) && loopwork_held_ticket()->state == row->state && !loopwork_held_has("asks.log", "HANG")
           && !loopwork_held_has("alive.json", "late: ");
}

static void a_held_ticket_stands_still_in_every_state(ctest_t *test) {
    for (size_t row = 0; row < sizeof loopwork_held_table / sizeof loopwork_held_table[0]; row++) {
        CHECK_EQ_I64(test, loopwork_held_reach(&loopwork_held_table[row]) ? 0 : (int64_t)row + 1, 0);
        CHECK_EQ_I64(test, loopwork_held_nothing_is_done(&loopwork_held_table[row]) ? 0 : (int64_t)row + 1, 0);
    }
}

static void a_freed_ticket_goes_on_where_it_stood(ctest_t *test) {
    for (size_t row = 0; row < sizeof loopwork_held_table / sizeof loopwork_held_table[0]; row++) {
        CHECK_EQ_I64(test, loopwork_held_reach(&loopwork_held_table[row]) ? 0 : (int64_t)row + 1, 0);
        CHECK_EQ_I64(test, loopwork_held_nothing_is_done(&loopwork_held_table[row]) ? 0 : (int64_t)row + 1, 0);
        loopwork_held_order(loopwork_held_free);
        CHECK_EQ_I64(test, loopwork_held_table[row].goes_on() ? 0 : (int64_t)row + 1, 0);
    }
}

static void a_merge_is_noticed_in_every_state(ctest_t *test) {
    for (size_t row = 1; row < sizeof loopwork_held_table / sizeof loopwork_held_table[0]; row++) {
        loopstage_counts before;
        CHECK(test, loopwork_held_reach(&loopwork_held_table[row]));
        before = loopwork_held_stage.counts;
        loopwork_held_order(loopwork_held_hold);
        loopwork_held_few();
        loopwork_held_stage.run[0].state = LOOPSTAGE_PUBLISHED;
        loopwork_held_stage.run[0].merged = true;
        loopwork_held_few();
        CHECK_EQ_I64(test, loopwork_held_ticket()->state == LOOPBOOK_DONE ? 0 : (int64_t)row + 1, 0);
        CHECK_EQ_I64(test, loopwork_held_ticket()->pull, LOOPWORK_HELD_PULL);
        CHECK_EQ_U64(test, loopwork_held_stage.counts.starts, before.starts);
        CHECK_EQ_U64(test, loopwork_held_stage.counts.publishes, before.publishes);
        CHECK_EQ_U64(test, loopwork_held_work.book.words, 0);
        CHECK(test, loopwork_held_has("asks.log", "DONE #7 with pull request #1020"));
    }
}

static bool loopwork_held_between(void) {
    loopstage_init(&loopwork_held_stage);
    loopwork_held_is_red(&loopwork_held_stage);
    if (!loopwork_held_open() || !loopwork_held_until(LOOPBOOK_PULL, "yes")) return false;
    loopwork_held_rounds(2, LOOPWORK_HELD_LONG_MS);
    if (loopwork_held_ticket()->state != LOOPBOOK_NO) return false;
    loopwork_held_stage.never_ends = true;
    if (!loopwork_held_until(LOOPBOOK_WORKS, "yes")) return false;
    loopwork_held_order(loopwork_held_hold);
    loopwork_held_long();
    return loopwork_held_ticket()->leaves == LOOPWORK_HELD_PULL && loopwork_held_stage.counts.leaves == 0;
}

static void an_old_pull_request_stays_open_while_its_ticket_is_held(ctest_t *test) {
    CHECK(test, loopwork_held_between());
    loopwork_held_order(loopwork_held_free);
    CHECK(test, loopwork_held_is_closed());
    CHECK(test, loopwork_held_between());
    loopwork_held_stage.run[0].merged = true;
    loopwork_held_few();
    CHECK_EQ_I64(test, loopwork_held_ticket()->state, LOOPBOOK_DONE);
    CHECK_EQ_I64(test, loopwork_held_ticket()->pull, LOOPWORK_HELD_PULL);
    CHECK_EQ_I64(test, loopwork_held_stage.run[1].state, LOOPSTAGE_RUNNING);
    CHECK(test, loopwork_held_has("asks.log", "HAND #7 pull request #1020: it was merged while a new run did the same change again; "
                                              "the loop leaves issue #7 as it is and does not stop run 30\n"));
    CHECK_EQ_U64(test, loopwork_held_stage.counts.leaves, 0);
}

static void an_old_run_stays_while_its_ticket_is_held(ctest_t *test) {
    const loopwork_held_row row = {.state = LOOPBOOK_NO};
    CHECK(test, loopwork_held_reach(&row));
    loopwork_held_stage.never_ends = true;
    CHECK(test, loopwork_held_until(LOOPBOOK_WORKS, "yes"));
    loopwork_held_order(loopwork_held_hold);
    loopwork_held_few();
    loopwork_held_rounds(2 * LOOPWORK_HELD_FEW, 2 * LOOPWORK_HELD_LONG_MS);
    CHECK_EQ_U64(test, loopwork_held_stage.counts.discards, 0);
    loopwork_held_order(loopwork_held_free);
    loopwork_held_few();
    CHECK_EQ_U64(test, loopwork_held_stage.counts.discards, 1);
    CHECK_EQ_I64(test, loopwork_held_stage.discarded, LOOPSTAGE_FIRST_RUN);
}

static void a_changed_head_goes_aside_when_the_ticket_is_freed(ctest_t *test) {
    const loopwork_held_row row = {.state = LOOPBOOK_PULL, .settings = loopwork_held_deploys};
    CHECK(test, loopwork_held_reach(&row));
    loopwork_held_stage.deploy = "failure";
    loopwork_held_few();
    loopwork_held_order(loopwork_held_hold);
    loopwork_held_few();
    loopwork_held_stage.run[0].moved = true;
    loopwork_held_stage.deploy = "success";
    loopwork_held_few();
    CHECK_EQ_I64(test, loopwork_held_ticket()->state, LOOPBOOK_PULL);
    loopwork_held_order(loopwork_held_free);
    loopwork_held_few();
    CHECK_EQ_I64(test, loopwork_held_ticket()->state, LOOPBOOK_ASIDE);
    CHECK_EQ_STR(test, loopwork_held_ticket()->why, "somebody changed the branch");
    CHECK_EQ_U64(test, loopwork_held_stage.counts.queues, 0);
}

static void a_started_run_is_found_while_its_ticket_is_held(ctest_t *test) {
    static const char asked[] =
        "{\"at\": 1777636000, \"what\": \"labelled\", \"issue\": 7, \"on\": true}\n"
        "{\"at\": 1777636000, \"what\": \"asked\", \"issue\": 7}\n"
        "{\"at\": 1777636000, \"what\": \"word\", \"for\": 7, \"word\": \"hold\"}\n";
    loopstage_init(&loopwork_held_stage);
    loopwork_held_stage.marked = true;
    loopstage_put(&loopwork_held_stage, "journal.jsonl", asked);
    CHECK(test, loopwork_held_open());
    loopwork_held_few();
    CHECK_EQ_I64(test, loopwork_held_ticket()->state, LOOPBOOK_ASKED);
    loopwork_held_stage.run[0] = (loopstage_run){.run = LOOPSTAGE_FIRST_RUN, .issue = LOOPSTAGE_ISSUE, .state = LOOPSTAGE_READY};
    loopwork_held_stage.runs = 1;
    loopwork_held_long();
    CHECK_EQ_I64(test, loopwork_held_ticket()->state, LOOPBOOK_WORKS);
    loopwork_held_order(loopwork_held_free);
    CHECK(test, loopwork_held_until(LOOPBOOK_DONE, "yes"));
    CHECK_EQ_U64(test, loopwork_held_stage.counts.starts, 0);
}

static void a_hold_said_during_a_round_counts_in_it(ctest_t *test) {
    const loopwork_held_row row = {.state = LOOPBOOK_PULL, .before = loopwork_held_conflicts};
    CHECK(test, loopwork_held_reach(&row));
    loopwork_held_stage.order_in_round = loopwork_held_hold;
    loopwork_held_few();
    CHECK_EQ_I64(test, loopwork_held_ticket()->state, LOOPBOOK_PULL);
    CHECK_EQ_U64(test, loopwork_held_stage.counts.leaves, 0);
}

static void a_held_ticket_gives_its_place_to_the_next(ctest_t *test) {
    const loopwork_held_row row = {.state = LOOPBOOK_READING, .settings = "\"unread_at_once\":1"};
    CHECK(test, loopwork_held_reach(&row));
    loopstage_put(&loopwork_held_stage, "tickets.json", "[{\"issue\": 7, \"why\": \"test\"}, {\"issue\": 8, \"why\": \"test\"}]");
    loopwork_held_few();
    CHECK_EQ_U64(test, loopwork_held_stage.counts.starts, 1);
    loopwork_held_order(loopwork_held_hold);
    loopwork_held_few();
    CHECK_EQ_U64(test, loopwork_held_stage.counts.starts, 2);
    CHECK_EQ_I64(test, loopwork_held_stage.run[1].issue, 8);
    CHECK_EQ_I64(test, loopwork_held_ticket()->state, LOOPBOOK_READING);
}

static void only_free_ends_a_hold(ctest_t *test) {
    static const char *const words[] = {"{\"what\": \"word\", \"for\": 7, \"word\": \"first\"}\n", "{\"what\": \"word\", \"for\": 7, \"word\": \"later\"}\n",
                                        "{\"what\": \"go\"}\n", "{\"what\": \"retry\", \"issue\": 7}\n"};
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        loopstage_init(&loopwork_held_stage);
        CHECK(test, loopwork_held_open());
        loopwork_held_order(loopwork_held_hold);
        loopwork_held_few();
        loopwork_held_order(words[index]);
        loopwork_held_few();
        CHECK_EQ_U64(test, loopwork_held_stage.counts.starts, 0);
        loopwork_held_order(loopwork_held_free);
        CHECK(test, loopwork_held_is_done());
    }
}

static void status_names_the_held_ticket_and_its_state(ctest_t *test) {
    const loopwork_held_row row = {.state = LOOPBOOK_PULL, .before = loopwork_held_is_red};
    CHECK(test, loopwork_held_reach(&row));
    loopwork_held_order("{\"what\": \"word\", \"for\": 7, \"word\": \"hold\"}\n{\"what\": \"word\", \"for\": 8, \"word\": \"hold\"}\n");
    loopwork_held_few();
    loopwork_held_stage.said[0] = '\0';
    CHECK(test, loopwork_held_open() && loopwork_status(&loopwork_held_work));
    CHECK(test, strstr(loopwork_held_stage.said, "held, a person said so: #7 (pull) #8 (new)\n") != NULL);
    CHECK(test, strstr(loopwork_held_stage.said, "#7 pull run 20 try 1 held pull=1020") != NULL);
    CHECK(test, strstr(loopwork_held_stage.said, "not now, a person said so: none\n") != NULL);
}

static void a_journal_without_a_hold_reads_as_before(ctest_t *test) {
    static const char lines[] =
        "{\"at\": 1777636000, \"what\": \"word\", \"for\": 8, \"word\": \"first\"}\n"
        "{\"at\": 1777636000, \"what\": \"word\", \"for\": 8, \"word\": \"free\"}\n"
        "{\"at\": 1777636000, \"what\": \"word\", \"for\": 7, \"word\": \"later\"}\n"
        "{\"at\": 1777636000, \"what\": \"a line of another program\", \"for\": 7}\n";
    loopstage_init(&loopwork_held_stage);
    loopstage_put(&loopwork_held_stage, "journal.jsonl", lines);
    CHECK(test, loopwork_held_open() && loopwork_status(&loopwork_held_work));
    CHECK(test, strstr(loopwork_held_stage.said, "waits #") == NULL);
    CHECK(test, strstr(loopwork_held_stage.said, "not now, a person said so: #7\n") != NULL);
    CHECK(test, strstr(loopwork_held_stage.said, "held, a person said so: none\n") != NULL);
    loopwork_held_few();
    CHECK_EQ_U64(test, loopwork_held_stage.counts.starts, 0);
    loopwork_held_order("{\"what\": \"word\", \"for\": 7, \"word\": \"first\"}\n");
    loopwork_held_few();
    CHECK_EQ_U64(test, loopwork_held_stage.counts.starts, 1);
}

CTEST_SUITE("loopwork_held", {"a_held_ticket_stands_still_in_every_state", a_held_ticket_stands_still_in_every_state},
            {"a_freed_ticket_goes_on_where_it_stood", a_freed_ticket_goes_on_where_it_stood},
            {"a_merge_is_noticed_in_every_state", a_merge_is_noticed_in_every_state},
            {"an_old_pull_request_stays_open_while_its_ticket_is_held", an_old_pull_request_stays_open_while_its_ticket_is_held},
            {"an_old_run_stays_while_its_ticket_is_held", an_old_run_stays_while_its_ticket_is_held},
            {"a_changed_head_goes_aside_when_the_ticket_is_freed", a_changed_head_goes_aside_when_the_ticket_is_freed},
            {"a_started_run_is_found_while_its_ticket_is_held", a_started_run_is_found_while_its_ticket_is_held},
            {"a_hold_said_during_a_round_counts_in_it", a_hold_said_during_a_round_counts_in_it},
            {"a_held_ticket_gives_its_place_to_the_next", a_held_ticket_gives_its_place_to_the_next},
            {"only_free_ends_a_hold", only_free_ends_a_hold},
            {"status_names_the_held_ticket_and_its_state", status_names_the_held_ticket_and_its_state},
            {"a_journal_without_a_hold_reads_as_before", a_journal_without_a_hold_reads_as_before})
