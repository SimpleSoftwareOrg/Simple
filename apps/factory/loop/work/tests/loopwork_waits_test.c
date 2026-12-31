#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum { LOOPWORK_WAITS_ROUND_MS = 1000, LOOPWORK_WAITS_MANY = 40, LOOPWORK_WAITS_QUIET = 20, LOOPWORK_WAITS_TRIES = 12 };
enum { LOOPWORK_WAITS_ALL_MS = 600000, LOOPWORK_WAITS_SOME_MS = 120000, LOOPWORK_WAITS_LISTED = 5, LOOPWORK_WAITS_MINUTE_MS = 60000 };

static const char loopwork_waits_body[] = "`tools/x.py`\\n## Done when\\n- [ ] it works\\n";
static const char loopwork_waits_free[] = "`tools/free.py`\\n## Done when\\n- [ ] it works\\n";
static const char loopwork_waits_own[] = "[{\"number\":1020,\"isDraft\":false,\"body\":\"\",\"files\":[{\"path\":\"tools/x.py\"}]}]";
static const char loopwork_waits_empty[] = "[{\"number\":1020,\"isDraft\":false,\"body\":\"\",\"files\":[]}]";
static const char loopwork_waits_other[] = "[{\"number\":500,\"isDraft\":false,\"body\":\"\",\"files\":[{\"path\":\"tools/x.py\"}]}]";
static const char loopwork_waits_changed[] = "[{\"number\":500,\"isDraft\":false,\"body\":\"\",\"files\":[{\"path\":\"tools/y.py\"}]}]";
static loopwork loopwork_waits_work;
static loopstage loopwork_waits_stage;

static bool loopwork_waits_open(void) {
    loopwork *work = &loopwork_waits_work;
    memset(work->wait, 0, sizeof work->wait);
    memset(work->looked_ms, 0, sizeof work->looked_ms);
    return loopwork_open(work, &loopwork_waits_stage.world) && loopwork_read_settings(work) && loopwork_read_journal(work, true);
}

static void loopwork_waits_rounds(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) {
        loopwork_waits_stage.now += LOOPWORK_WAITS_ROUND_MS;
        loopwork_round(&loopwork_waits_work);
    }
}

static loopbook_state loopwork_waits_state(int64_t issue) {
    const loopbook_ticket *ticket = loopbook_find(&loopwork_waits_work.book, issue);
    return ticket != NULL ? ticket->state : LOOPBOOK_NEW;
}

static bool loopwork_waits_until(loopbook_state state) {
    for (uint32_t round = 0; round < LOOPWORK_WAITS_TRIES && loopwork_waits_state(LOOPSTAGE_ISSUE) != state; round++) loopwork_waits_rounds(1);
    return loopwork_waits_state(LOOPSTAGE_ISSUE) == state;
}

static bool loopwork_waits_says(const char *words) {
    static char text[LOOPSTAGE_NOTE];
    const ports_kfs_t home = simfs_port(&loopwork_waits_stage.home.files);
    size_t length = 0;
    if (home.ops->read_all(home.ctx, core_str_from_cstr("alive.json"), (ports_room_t){text, sizeof text}, &length) != PORTS_KFS_OK) return false;
    return core_str_find((core_str_t){text, length}, core_str_from_cstr(words)) != CORE_NPOS;
}

static void loopwork_waits_list(uint32_t count) {
    static char text[LOOPSTAGE_NOTE];
    core_buf_t into;
    (void)core_buf_init(&into, text, sizeof text);
    for (uint32_t index = 0; index < count; index++) {
        looptext_put(&into, index == 0 ? "[" : ", ");
        looptext_put(&into, "{\"issue\": ");
        core_buf_put_u64(&into, LOOPSTAGE_ISSUE + index);
        looptext_put(&into, ", \"why\": \"a\"}");
    }
    looptext_put(&into, "]");
    loopstage_put(&loopwork_waits_stage, "tickets.json", core_buf_cstr(&into));
}

static bool loopwork_waits_begin(uint32_t count) {
    loopstage_init(&loopwork_waits_stage);
    loopstage_take_two(&loopwork_waits_stage);
    loopwork_waits_list(count);
    loopwork_waits_stage.places = 2;
    loopwork_waits_stage.issue_body = loopwork_waits_body;
    loopwork_waits_stage.never_ends = true;
    return loopwork_waits_open();
}

static uint32_t loopwork_waits_questions(uint32_t rounds) {
    const uint32_t before = loopwork_waits_stage.counts.questions;
    loopwork_waits_rounds(rounds);
    return loopwork_waits_stage.counts.questions - before;
}

static bool loopwork_waits_run_waits(uint32_t count) {
    if (!loopwork_waits_begin(count)) return false;
    loopwork_waits_rounds(2);
    return loopwork_waits_stage.counts.starts == 1 && loopwork_waits_says("#8: the run of #7 has to do with tools/x.py");
}

static void the_next_ticket_starts_in_the_round_after_the_run_is_gone(ctest_t *test) {
    CHECK(test, loopwork_waits_run_waits(2));
    CHECK_EQ_U64(test, loopwork_waits_questions(LOOPWORK_WAITS_QUIET), 0);
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.starts, 1);
    loopwork_waits_stage.run[0].state = LOOPSTAGE_GONE;
    loopwork_waits_rounds(1);
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE), LOOPBOOK_ASIDE);
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_WORKS);
}

static void a_run_that_became_a_patch_is_looked_at_again(ctest_t *test) {
    CHECK(test, loopwork_waits_run_waits(2));
    loopwork_waits_stage.run[0].state = LOOPSTAGE_READY;
    CHECK(test, loopwork_waits_until(LOOPBOOK_READING));
    CHECK(test, loopwork_waits_says("#8: the patch of #7 has to do with tools/x.py"));
    CHECK_EQ_U64(test, loopwork_waits_questions(LOOPWORK_WAITS_QUIET), 0);
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.starts, 1);
}

static void a_changed_text_is_read_when_the_run_became_a_patch(ctest_t *test) {
    CHECK(test, loopwork_waits_run_waits(2));
    loopwork_waits_stage.issue_body = loopwork_waits_free;
    loopwork_waits_stage.run[0].state = LOOPSTAGE_READY;
    CHECK(test, loopwork_waits_until(LOOPBOOK_READING));
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_WORKS);
}

static bool loopwork_waits_pull(const char *pulls) {
    if (!loopwork_waits_run_waits(2)) return false;
    loopwork_waits_stage.run[0].state = LOOPSTAGE_READY;
    loopwork_waits_stage.queue_waits = true;
    if (!loopwork_waits_until(LOOPBOOK_READING)) return false;
    loopstage_say(&loopwork_waits_stage, LOOPSTAGE_FIRST_RUN, loopbook_find(&loopwork_waits_work.book, LOOPSTAGE_ISSUE)->digest, "yes");
    loopwork_waits_stage.pulls = pulls;
    return loopwork_waits_until(LOOPBOOK_PULL);
}

static void the_pull_request_of_a_neighbour_takes_the_place_of_its_patch(ctest_t *test) {
    CHECK(test, loopwork_waits_pull(loopwork_waits_own));
    CHECK(test, loopwork_waits_says("#8: pull request #1020 changes tools/x.py"));
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.starts, 1);
    loopwork_waits_rounds(LOOPWORK_WAITS_TRIES);
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.starts, 1);
    loopwork_waits_stage.queue_waits = false;
    loopwork_waits_stage.pulls = NULL;
    CHECK(test, loopwork_waits_until(LOOPBOOK_DONE));
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_WORKS);
}

static void a_pull_request_that_is_not_listed_yet_still_counts(ctest_t *test) {
    static const char *const lists[] = {"[]", loopwork_waits_empty};
    for (size_t index = 0; index < sizeof lists / sizeof lists[0]; index++) {
        uint32_t before;
        CHECK(test, loopwork_waits_pull(lists[index]));
        before = loopwork_waits_stage.counts.pull_lists;
        CHECK_EQ_U64(test, before, 4);
        loopwork_waits_rounds(LOOPWORK_WAITS_QUIET);
        CHECK_EQ_U64(test, loopwork_waits_stage.counts.pull_lists, before);
        CHECK_EQ_U64(test, loopwork_waits_stage.counts.starts, 1);
        CHECK(test, loopwork_waits_says("#8: the patch of #7 has to do with tools/x.py"));
    }
}

static void a_pull_request_of_others_is_compared_when_the_list_is_read(ctest_t *test) {
    static const char *const lists[] = {"[]", loopwork_waits_changed};
    for (size_t index = 0; index < sizeof lists / sizeof lists[0]; index++) {
        CHECK(test, loopwork_waits_begin(2));
        loopwork_waits_stage.pulls = loopwork_waits_other;
        loopwork_waits_rounds(1);
        CHECK(test, loopwork_waits_says("#7: pull request #500 changes tools/x.py"));
        loopwork_waits_list(3);
        CHECK_EQ_U64(test, loopwork_waits_questions(1), 2);
        CHECK_EQ_U64(test, loopwork_waits_questions(LOOPWORK_WAITS_QUIET), 0);
        CHECK_EQ_U64(test, loopwork_waits_stage.counts.starts, 0);
        loopwork_waits_stage.pulls = lists[index];
        loopwork_waits_stage.issue_body = loopwork_waits_free;
        loopwork_waits_list(4);
        loopwork_waits_rounds(1);
        CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 3), LOOPBOOK_WORKS);
        loopwork_waits_stage.issue_body = "`docs/x.md`\\n## Done when\\n- [ ] it works\\n";
        loopwork_waits_stage.marked = false;
        loopwork_waits_rounds(1);
        CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE), LOOPBOOK_WORKS);
    }
}

static void forty_waiting_tickets_ask_once_when_something_changed(ctest_t *test) {
    uint32_t looks;
    uint32_t lists;
    CHECK(test, loopwork_waits_run_waits(LOOPWORK_WAITS_MANY + 1));
    CHECK_EQ_U64(test, loopwork_waits_questions(LOOPWORK_WAITS_QUIET), 0);
    loopwork_waits_stage.run[0].state = LOOPSTAGE_GONE;
    loopwork_waits_rounds(1);
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_WORKS);
    looks = loopwork_waits_stage.counts.looks;
    lists = loopwork_waits_stage.counts.pull_lists;
    loopwork_waits_rounds(1);
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.looks - looks, LOOPWORK_WAITS_MANY);
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.pull_lists - lists, 1);
    CHECK(test, loopwork_waits_says("#9: the run of #8 has to do with tools/x.py"));
    CHECK_EQ_U64(test, loopwork_waits_questions(LOOPWORK_WAITS_QUIET), 0);
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.starts, 2);
}

static void a_loop_that_begins_again_waits_and_starts_the_same(ctest_t *test) {
    CHECK(test, loopwork_waits_run_waits(2));
    CHECK(test, loopwork_waits_open());
    loopwork_waits_rounds(1);
    CHECK(test, loopwork_waits_says("#8: the run of #7 has to do with tools/x.py"));
    CHECK_EQ_U64(test, loopwork_waits_questions(LOOPWORK_WAITS_QUIET), 0);
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.starts, 1);
    loopwork_waits_stage.run[0].state = LOOPSTAGE_GONE;
    loopwork_waits_rounds(1);
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_WORKS);
}

static void a_ticket_that_must_come_first_is_asked_after_its_time_only(ctest_t *test) {
    CHECK(test, loopwork_waits_run_waits(2));
    loopwork_waits_stage.issue_body = "`tools/free.py`\\n**Order.** After #5.\\n## Done when\\n- [ ] it works\\n";
    loopwork_waits_stage.run[0].state = LOOPSTAGE_READY;
    CHECK(test, loopwork_waits_until(LOOPBOOK_READING));
    CHECK(test, loopwork_waits_says("#8: it comes after #5"));
    loopwork_waits_stage.run[0].state = LOOPSTAGE_GONE;
    loopwork_waits_rounds(2);
    CHECK_EQ_U64(test, loopwork_waits_questions(LOOPWORK_WAITS_QUIET), 0);
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.starts, 1);
}

static void a_new_run_of_the_neighbour_is_looked_at_again(ctest_t *test) {
    CHECK(test, loopwork_waits_run_waits(2));
    loopwork_waits_stage.end_state = "agent failed";
    loopwork_waits_stage.run[0].state = LOOPSTAGE_ENDED;
    loopwork_waits_stage.issue_body = loopwork_waits_free;
    for (uint32_t round = 0; round < LOOPWORK_WAITS_TRIES && loopwork_waits_stage.counts.starts == 1; round++) loopwork_waits_rounds(1);
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.starts, 2);
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE), LOOPBOOK_WORKS);
    loopwork_waits_stage.issue_body = "`docs/x.md`\\n## Done when\\n- [ ] it works\\n";
    loopwork_waits_rounds(1);
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_WORKS);
}

static void a_refused_start_keeps_its_own_time(ctest_t *test) {
    CHECK(test, loopwork_waits_run_waits(2));
    loopwork_waits_work.conf.number[LOOPCONF_PAUSE] = LOOPWORK_WAITS_QUIET;
    loopwork_waits_stage.refuses = true;
    loopwork_waits_stage.run[0].state = LOOPSTAGE_GONE;
    loopwork_waits_rounds(1);
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.asks, 2);
    loopwork_waits_rounds(LOOPWORK_WAITS_QUIET);
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.asks, 2);
}

static bool loopwork_waits_read(void) {
    loopwork_waits_stage.run[0].state = LOOPSTAGE_READY;
    return loopwork_waits_until(LOOPBOOK_READING);
}

static bool loopwork_waits_no(void) {
    if (!loopwork_waits_read()) return false;
    loopstage_say(&loopwork_waits_stage, LOOPSTAGE_FIRST_RUN, loopbook_find(&loopwork_waits_work.book, LOOPSTAGE_ISSUE)->digest, "no");
    return loopwork_waits_until(LOOPBOOK_NO);
}

static void a_no_holds_the_next_ticket_until_the_first_is_gone(ctest_t *test) {
    CHECK(test, loopwork_waits_run_waits(2));
    loopwork_waits_stage.again_refused = "busy: a run is at work";
    CHECK(test, loopwork_waits_no());
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_NEW);
    loopwork_waits_rounds(LOOPWORK_WAITS_TRIES);
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE), LOOPBOOK_NO);
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_NEW);
    loopwork_waits_stage.again_refused = NULL;
    CHECK(test, loopwork_waits_until(LOOPBOOK_WORKS));
    loopwork_waits_rounds(LOOPWORK_WAITS_TRIES);
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_NEW);
    loopwork_waits_stage.run[1].state = LOOPSTAGE_GONE;
    loopwork_waits_rounds(1);
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE), LOOPBOOK_ASIDE);
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_WORKS);
}

static void a_no_holds_what_its_patch_touched_until_the_next_try(ctest_t *test) {
    CHECK(test, loopwork_waits_run_waits(2));
    loopwork_waits_stage.first_body = loopwork_waits_free;
    loopwork_waits_stage.again_refused = "busy: a run is at work";
    CHECK(test, loopwork_waits_no());
    loopwork_waits_stage.now += LOOPWORK_WAITS_ALL_MS;
    loopwork_waits_rounds(LOOPWORK_WAITS_TRIES);
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_NEW);
    CHECK(test, loopwork_waits_says("#8: the patch of #7 has to do with tools/x.py"));
    loopwork_waits_stage.again_refused = NULL;
    CHECK(test, loopwork_waits_until(LOOPBOOK_WORKS));
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_WORKS);
}

static void a_run_out_of_steps_holds_the_next_ticket(ctest_t *test) {
    CHECK(test, loopwork_waits_run_waits(2));
    loopwork_waits_stage.again_refused = "busy: a run is at work";
    loopwork_waits_stage.end_state =
        "ready\nnot finished: the agent was stopped\nstep limit: 150\noutcome: stopped before the end\ncause: the limit of 150 steps was reached";
    loopwork_waits_stage.run[0].state = LOOPSTAGE_ENDED;
    CHECK(test, loopwork_waits_until(LOOPBOOK_NO));
    loopwork_waits_rounds(LOOPWORK_WAITS_TRIES);
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_NEW);
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.starts, 1);
}

static void an_own_pull_request_that_leaves_the_list_still_counts(ctest_t *test) {
    static const char *const lists[] = {"[]", loopwork_waits_empty};
    for (size_t index = 0; index < sizeof lists / sizeof lists[0]; index++) {
        CHECK(test, loopwork_waits_pull(loopwork_waits_own));
        CHECK(test, loopwork_waits_says("#8: pull request #1020 changes tools/x.py"));
        loopwork_waits_stage.pulls = lists[index];
        loopwork_waits_list(3);
        loopwork_waits_rounds(LOOPWORK_WAITS_TRIES);
        CHECK_EQ_U64(test, loopwork_waits_stage.counts.starts, 1);
        CHECK(test, loopwork_waits_says("#9: the patch of #7 has to do with tools/x.py"));
    }
}

static void an_unlisted_pull_request_is_asked_for_after_ten_minutes(ctest_t *test) {
    uint32_t lists;
    CHECK(test, loopwork_waits_pull("[]"));
    lists = loopwork_waits_stage.counts.pull_lists;
    loopwork_waits_stage.pulls = "[{\"number\":1020,\"isDraft\":false,\"body\":\"\",\"files\":[{\"path\":\"tools/y.py\"}]}]";
    loopwork_waits_rounds(LOOPWORK_WAITS_QUIET);
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.pull_lists, lists);
    loopwork_waits_stage.now += LOOPWORK_WAITS_ALL_MS;
    loopwork_waits_rounds(1);
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.pull_lists, lists + 1);
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_WORKS);
}

static uint32_t loopwork_waits_after(const char *pulls, uint32_t tickets) {
    loopwork_waits_stage.pulls = pulls;
    loopwork_waits_list(tickets);
    loopwork_waits_rounds(1);
    return loopwork_waits_questions(1);
}

typedef struct loopwork_waits_row {
    const char *before;
    const char *after;
    bool looked;
} loopwork_waits_row;

static void what_counts_as_a_change_of_a_pull_request(ctest_t *test) {
    static const loopwork_waits_row rows[] = {
        {"false,\"body\":\"a\",\"files\":[{\"path\":\"tools/x.py\"}]", "false,\"body\":\"b\",\"files\":[{\"path\":\"tools/x.py\"}]", true},
        {"false,\"body\":\"Part of #7, #8\",\"files\":[{\"path\":\"tools/x.py\"}]",
         "true,\"body\":\"Part of #7, #8\",\"files\":[{\"path\":\"tools/x.py\"}]", true},
        {"false,\"body\":\"\",\"files\":[{\"path\":\"tools/x.py\"},{\"path\":\"a/b.c\"}]",
         "false,\"body\":\"\",\"files\":[{\"path\":\"tools/x.py\"},{\"path\":\"a/c.c\"}]", true},
        {"false,\"body\":\"\",\"files\":[{\"path\":\"tools/x.py\"},{\"path\":\"a/b.c\"}]",
         "false,\"body\":\"\",\"files\":[{\"path\":\"a/b.c\"},{\"path\":\"tools/x.py\"}]", false},
        {"false,\"body\":\"\",\"files\":[{\"path\":\"tools/x.py\"}]", "false,\"body\":\"\",\"files\":[]", false},
    };
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        static char text[2][LOOPSTAGE_NOTE];
        const char *const said[] = {rows[index].before, rows[index].after};
        for (size_t side = 0; side < 2; side++) {
            core_buf_t into;
            (void)core_buf_init(&into, text[side], sizeof text[side]);
            looptext_put(&into, "[{\"number\":500,\"isDraft\":");
            looptext_put(&into, said[side]);
            looptext_put(&into, "}]");
        }
        CHECK(test, loopwork_waits_begin(2));
        loopwork_waits_stage.pulls = text[0];
        loopwork_waits_rounds(1);
        CHECK(test, loopwork_waits_says("#7: pull request #500 "));
        CHECK_EQ_I64(test, loopwork_waits_after(text[1], 3) > 0, rows[index].looked);
    }
}

static void a_pull_request_missing_from_a_full_list_still_counts(ctest_t *test) {
    static char text[LOOPSTAGE_TEXT];
    for (uint32_t count = LOOPISSUE_PULLS - 1; count <= LOOPISSUE_PULLS; count++) {
        core_buf_t into;
        (void)core_buf_init(&into, text, sizeof text);
        for (uint32_t index = 0; index < count; index++) {
            looptext_put(&into, index == 0 ? "[" : ",");
            looptext_put(&into, "{\"number\":");
            core_buf_put_u64(&into, 600 + index);
            looptext_put(&into, ",\"isDraft\":false,\"body\":\"\",\"files\":[]}");
        }
        looptext_put(&into, "]");
        CHECK(test, loopwork_waits_begin(2));
        loopwork_waits_stage.pulls = loopwork_waits_other;
        loopwork_waits_rounds(1);
        CHECK_EQ_I64(test, loopwork_waits_after(text, 3) == 0, count == LOOPISSUE_PULLS);
    }
}

static void a_restless_pull_request_is_looked_at_every_two_minutes(ctest_t *test) {
    static const char again[] = "[{\"number\":500,\"isDraft\":false,\"body\":\"c\",\"files\":[{\"path\":\"tools/x.py\"}]}]";
    static const char other[] = "[{\"number\":500,\"isDraft\":false,\"body\":\"d\",\"files\":[{\"path\":\"tools/x.py\"}]}]";
    CHECK(test, loopwork_waits_begin(1));
    loopwork_waits_stage.pulls = loopwork_waits_other;
    loopwork_waits_rounds(1);
    CHECK_EQ_U64(test, loopwork_waits_after(again, 2), 2);
    CHECK_EQ_U64(test, loopwork_waits_after(other, 3), 2);
    CHECK_EQ_U64(test, loopwork_waits_after(again, 4), 2);
    loopwork_waits_stage.now += LOOPWORK_WAITS_SOME_MS;
    CHECK_EQ_U64(test, loopwork_waits_after(other, LOOPWORK_WAITS_LISTED), 4);
    loopwork_waits_stage.now += LOOPWORK_WAITS_SOME_MS / 2;
    CHECK_EQ_U64(test, loopwork_waits_after("[]", LOOPWORK_WAITS_LISTED + 1) > 0, 1);
}

static void a_no_holds_a_new_ticket_by_its_text(ctest_t *test) {
    CHECK(test, loopwork_waits_begin(1));
    loopwork_waits_stage.issue_body = "`tools/y.py`\\n## Done when\\n- [ ] it works\\n";
    loopwork_waits_stage.again_refused = "busy: a run is at work";
    loopwork_waits_rounds(2);
    CHECK(test, loopwork_waits_no());
    loopwork_waits_list(2);
    loopwork_waits_rounds(LOOPWORK_WAITS_TRIES);
    CHECK(test, loopwork_waits_says("#8: the run of #7 has to do with tools/y.py"));
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.starts, 1);
}

static void a_no_itself_ends_no_wait(ctest_t *test) {
    uint32_t lists;
    CHECK(test, loopwork_waits_run_waits(2));
    lists = loopwork_waits_stage.counts.pull_lists;
    loopwork_waits_stage.first_body = loopwork_waits_free;
    loopwork_waits_stage.again_refused = "busy: a run is at work";
    loopwork_waits_stage.end_state =
        "ready\nnot finished: the agent was stopped\nstep limit: 150\noutcome: stopped before the end\ncause: the limit of 150 steps was reached";
    loopwork_waits_stage.run[0].state = LOOPSTAGE_ENDED;
    CHECK(test, loopwork_waits_until(LOOPBOOK_NO));
    loopwork_waits_rounds(LOOPWORK_WAITS_TRIES);
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.pull_lists, lists);
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_NEW);
    loopwork_waits_stage.again_refused = NULL;
    CHECK(test, loopwork_waits_until(LOOPBOOK_WORKS));
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_WORKS);
}

static void loopwork_waits_unknown(ctest_t *test) {
    const uint32_t lists = loopwork_waits_stage.counts.pull_lists;
    loopwork_waits_stage.now += LOOPWORK_WAITS_ALL_MS;
    loopwork_waits_rounds(1);
    CHECK(test, loopwork_waits_says("the files are not known of #7"));
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_NEW);
    CHECK_EQ_U64(test, loopwork_waits_questions(LOOPWORK_WAITS_QUIET), 0);
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.pull_lists, lists + 1);
    loopwork_waits_stage.now += LOOPWORK_WAITS_MINUTE_MS;
    loopwork_waits_rounds(1);
    CHECK_EQ_U64(test, loopwork_waits_stage.counts.pull_lists, lists + 2);
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_NEW);
    loopwork_waits_stage.now += LOOPWORK_WAITS_MINUTE_MS;
}

static void a_patch_that_is_not_there_keeps_the_wait(ctest_t *test) {
    const ports_kfs_t files = simfs_port(&loopwork_waits_stage.readings[0].files);
    static const char other[] = "diff --git a/tools/y.py b/tools/y.py\n";
    CHECK(test, loopwork_waits_run_waits(2) && loopwork_waits_read());
    CHECK_EQ_I64(test, files.ops->remove(files.ctx, core_str_from_cstr("patch")), PORTS_KFS_OK);
    loopwork_waits_unknown(test);
    CHECK_EQ_I64(test, files.ops->replace(files.ctx, core_str_from_cstr("patch"), (ports_bytes_t){other, strlen(other)}, 0600), PORTS_KFS_OK);
    loopwork_waits_rounds(1);
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_WORKS);
}

static void a_run_whose_ticket_cannot_be_read_keeps_the_wait(ctest_t *test) {
    CHECK(test, loopwork_waits_run_waits(2));
    loopwork_waits_stage.lost_issue = "7";
    loopwork_waits_unknown(test);
    loopwork_waits_stage.lost_issue = NULL;
    loopwork_waits_stage.first_body = loopwork_waits_free;
    loopwork_waits_rounds(1);
    CHECK_EQ_I64(test, loopwork_waits_state(LOOPSTAGE_ISSUE + 1), LOOPBOOK_WORKS);
}

CTEST_SUITE("loopwork_waits", {"the_next_ticket_starts_in_the_round_after_the_run_is_gone", the_next_ticket_starts_in_the_round_after_the_run_is_gone},
            {"a_run_that_became_a_patch_is_looked_at_again", a_run_that_became_a_patch_is_looked_at_again},
            {"a_changed_text_is_read_when_the_run_became_a_patch", a_changed_text_is_read_when_the_run_became_a_patch},
            {"the_pull_request_of_a_neighbour_takes_the_place_of_its_patch", the_pull_request_of_a_neighbour_takes_the_place_of_its_patch},
            {"a_pull_request_that_is_not_listed_yet_still_counts", a_pull_request_that_is_not_listed_yet_still_counts},
            {"a_pull_request_of_others_is_compared_when_the_list_is_read", a_pull_request_of_others_is_compared_when_the_list_is_read},
            {"forty_waiting_tickets_ask_once_when_something_changed", forty_waiting_tickets_ask_once_when_something_changed},
            {"a_loop_that_begins_again_waits_and_starts_the_same", a_loop_that_begins_again_waits_and_starts_the_same},
            {"a_ticket_that_must_come_first_is_asked_after_its_time_only", a_ticket_that_must_come_first_is_asked_after_its_time_only},
            {"a_new_run_of_the_neighbour_is_looked_at_again", a_new_run_of_the_neighbour_is_looked_at_again},
            {"a_refused_start_keeps_its_own_time", a_refused_start_keeps_its_own_time},
            {"a_no_holds_the_next_ticket_until_the_first_is_gone", a_no_holds_the_next_ticket_until_the_first_is_gone},
            {"a_no_holds_what_its_patch_touched_until_the_next_try", a_no_holds_what_its_patch_touched_until_the_next_try},
            {"a_run_out_of_steps_holds_the_next_ticket", a_run_out_of_steps_holds_the_next_ticket},
            {"an_own_pull_request_that_leaves_the_list_still_counts", an_own_pull_request_that_leaves_the_list_still_counts},
            {"an_unlisted_pull_request_is_asked_for_after_ten_minutes", an_unlisted_pull_request_is_asked_for_after_ten_minutes},
            {"what_counts_as_a_change_of_a_pull_request", what_counts_as_a_change_of_a_pull_request},
            {"a_pull_request_missing_from_a_full_list_still_counts", a_pull_request_missing_from_a_full_list_still_counts},
            {"a_restless_pull_request_is_looked_at_every_two_minutes", a_restless_pull_request_is_looked_at_every_two_minutes},
            {"a_no_holds_a_new_ticket_by_its_text", a_no_holds_a_new_ticket_by_its_text},
            {"a_no_itself_ends_no_wait", a_no_itself_ends_no_wait},
            {"a_patch_that_is_not_there_keeps_the_wait", a_patch_that_is_not_there_keeps_the_wait},
            {"a_run_whose_ticket_cannot_be_read_keeps_the_wait", a_run_whose_ticket_cannot_be_read_keeps_the_wait})
