#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum { LOOPWORK_WAITS_ROUND_MS = 1000, LOOPWORK_WAITS_MANY = 40, LOOPWORK_WAITS_QUIET = 20, LOOPWORK_WAITS_TRIES = 12 };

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
    if (home.ops->read_all(home.ctx, core_str_from_cstr("alive.json"), text, sizeof text, &length) != PORTS_KFS_OK) return false;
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
            {"a_refused_start_keeps_its_own_time", a_refused_start_keeps_its_own_time})
