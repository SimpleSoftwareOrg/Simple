#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum {
    LOOPWORK_CLEAR_ROUNDS = 40,
    LOOPWORK_CLEAR_ROUND_MS = 1000,
    LOOPWORK_CLEAR_LONG = 1000000,
    LOOPWORK_CLEAR_SECOND_RUN = 30,
    LOOPWORK_CLEAR_LITTLE_GB = 10
};

static const char loopwork_clear_order[] = "[{\"issue\": 7, \"why\": \"test\"}, {\"issue\": 8, \"why\": \"test\"}]";
static loopwork loopwork_clear_work;
static loopstage loopwork_clear_stage;

static bool loopwork_clear_open(void) {
    loopwork *work = &loopwork_clear_work;
    memset(work, 0, sizeof *work);
    loopwork_clear_stage.clearing = 0;
    return loopwork_open(work, &loopwork_clear_stage.world) && loopwork_read_settings(work) && loopwork_read_journal(work, true);
}

static void loopwork_clear_rounds(uint32_t rounds) {
    for (uint32_t round = 0; round < rounds; round++) {
        loopwork_clear_stage.now += LOOPWORK_CLEAR_ROUND_MS;
        loopwork_round(&loopwork_clear_work);
    }
}

static loopbook_state loopwork_clear_state(int64_t issue) {
    const loopbook_ticket *ticket = loopbook_find(&loopwork_clear_work.book, issue);
    return ticket != NULL ? ticket->state : LOOPBOOK_NEW;
}

static bool loopwork_clear_until(int64_t issue, loopbook_state state) {
    for (uint32_t round = 0; round < LOOPWORK_CLEAR_ROUNDS && loopwork_clear_state(issue) != state; round++) loopwork_clear_rounds(1);
    return loopwork_clear_state(issue) == state;
}

static void loopwork_clear_say(int64_t issue, const char *word) {
    const loopbook_ticket *ticket = loopbook_find(&loopwork_clear_work.book, issue);
    if (ticket != NULL) loopstage_say(&loopwork_clear_stage, ticket->run, ticket->digest, word);
}

static uint32_t loopwork_clear_count(const char *name, const char *words) {
    static char text[LOOPSTAGE_TEXT];
    const ports_kfs_t port = simfs_port(&loopwork_clear_stage.home.files);
    size_t length = 0;
    uint32_t count = 0;
    core_str_t rest;
    core_str_t head;
    if (port.ops->read_all(port.ctx, core_str_from_cstr(name), (ports_room_t){text, sizeof text}, &length) != PORTS_KFS_OK) return 0;
    rest = (core_str_t){text, length};
    while (core_str_split_once(rest, core_str_from_cstr(words), &head, &rest)) count++;
    return count;
}

static bool loopwork_clear_begin(uint32_t clears_for) {
    loopstage_init(&loopwork_clear_stage);
    loopstage_put(&loopwork_clear_stage, "tickets.json", loopwork_clear_order);
    loopwork_clear_stage.clears_for = clears_for;
    return loopwork_clear_open() && loopwork_clear_until(LOOPSTAGE_ISSUE, LOOPBOOK_READING);
}

static bool loopwork_clear_goes(void) {
    loopwork_clear_rounds(1);
    return loopwork_clear_stage.clearing == LOOPSTAGE_FIRST_RUN && loopwork_clear_work.clean.clearing == LOOPSTAGE_FIRST_RUN;
}

static void all_else_goes_on_beside_a_long_clearing(ctest_t *test) {
    CHECK(test, loopwork_clear_begin(LOOPWORK_CLEAR_LONG));
    CHECK(test, loopwork_clear_goes());
    CHECK_EQ_U64(test, loopwork_clear_count("alive.json", "clears the build output of run 20"), 1);
    CHECK(test, loopwork_clear_until(LOOPSTAGE_ISSUE + 1, LOOPBOOK_READING));
    CHECK_EQ_U64(test, loopwork_clear_stage.counts.starts, 2);
    loopwork_clear_say(LOOPSTAGE_ISSUE + 1, "yes");
    CHECK(test, loopwork_clear_until(LOOPSTAGE_ISSUE + 1, LOOPBOOK_DONE));
    CHECK_EQ_I64(test, loopwork_clear_stage.clearing, LOOPSTAGE_FIRST_RUN);
    CHECK(test, loopwork_clear_stage.run[1].merged);
    CHECK_EQ_U64(test, loopwork_clear_stage.counts.clears, 0);
    CHECK_EQ_U64(test, loopwork_clear_count("journal.jsonl", "\"tidied\""), 0);
    loopwork_clear_stage.clear_until = 0;
    loopwork_clear_stage.clears_for = 0;
    loopwork_clear_rounds(2);
    CHECK_EQ_U64(test, loopwork_clear_count("journal.jsonl", "\"tidied\",\"run\":20,"), 1);
    CHECK_EQ_U64(test, loopwork_clear_count("journal.jsonl", "\"tidied\""), 2);
    CHECK_EQ_U64(test, loopwork_clear_stage.counts.clashes, 0);
}

static void a_no_is_handed_on_beside_a_clearing(ctest_t *test) {
    CHECK(test, loopwork_clear_begin(LOOPWORK_CLEAR_LONG));
    CHECK(test, loopwork_clear_goes());
    loopwork_clear_say(LOOPSTAGE_ISSUE, "no");
    CHECK(test, loopwork_clear_until(LOOPSTAGE_ISSUE, LOOPBOOK_WORKS));
    CHECK_EQ_U64(test, loopwork_clear_stage.counts.agains, 1);
    CHECK_EQ_I64(test, loopwork_clear_stage.clearing, LOOPSTAGE_FIRST_RUN);
}

static void a_run_is_not_thrown_away_during_its_clearing(ctest_t *test) {
    CHECK(test, loopwork_clear_begin(LOOPWORK_CLEAR_LONG));
    CHECK(test, loopwork_clear_goes());
    loopwork_clear_say(LOOPSTAGE_ISSUE, "no");
    CHECK(test, loopwork_clear_until(LOOPSTAGE_ISSUE, LOOPBOOK_WORKS));
    loopwork_clear_stage.disk_gb = LOOPWORK_CLEAR_LITTLE_GB;
    loopwork_clear_rounds(3);
    CHECK_EQ_U64(test, loopwork_clear_stage.counts.discards, 0);
    loopwork_clear_stage.clear_until = 0;
    loopwork_clear_rounds(3);
    CHECK_EQ_I64(test, loopwork_clear_stage.discarded, LOOPSTAGE_FIRST_RUN);
    CHECK_EQ_U64(test, loopwork_clear_stage.counts.clashes, 0);
}

static void a_yes_ends_the_clearing_before_the_press(ctest_t *test) {
    CHECK(test, loopwork_clear_begin(LOOPWORK_CLEAR_LONG));
    CHECK(test, loopwork_clear_goes());
    loopwork_clear_say(LOOPSTAGE_ISSUE, "yes");
    CHECK(test, loopwork_clear_until(LOOPSTAGE_ISSUE, LOOPBOOK_PULL));
    CHECK_EQ_U64(test, loopwork_clear_stage.counts.left, 1);
    CHECK_EQ_U64(test, loopwork_clear_stage.counts.clashes, 0);
    CHECK(test, loopwork_clear_stage.run[0].tree);
    CHECK_EQ_U64(test, loopwork_clear_count("asks.log", "CLEAN"), 0);
}

static void a_loop_ended_in_the_middle_clears_the_rest_once(ctest_t *test) {
    CHECK(test, loopwork_clear_begin(LOOPWORK_CLEAR_LONG));
    CHECK(test, loopwork_clear_goes());
    loopwork_clear_stage.clears_for = 0;
    CHECK(test, loopwork_clear_open());
    CHECK_EQ_I64(test, loopwork_clear_work.clean.clearing, 0);
    loopwork_clear_rounds(1);
    CHECK(test, !loopwork_clear_stage.run[0].tree);
    CHECK(test, loopwork_clear_open());
    loopwork_clear_rounds(3);
    CHECK_EQ_U64(test, loopwork_clear_count("journal.jsonl", "\"tidied\",\"run\":20,"), 1);
    CHECK_EQ_U64(test, loopwork_clear_count("journal.jsonl", "\"tidied\""), loopwork_clear_stage.counts.clears);
}

static void a_clearing_that_fails_is_said_once_and_stops_nothing(ctest_t *test) {
    CHECK(test, loopwork_clear_begin(0));
    loopwork_clear_stage.cannot_clear = LOOPSTAGE_FIRST_RUN;
    CHECK(test, loopwork_clear_until(LOOPSTAGE_ISSUE + 1, LOOPBOOK_READING));
    loopwork_clear_say(LOOPSTAGE_ISSUE + 1, "yes");
    CHECK(test, loopwork_clear_until(LOOPSTAGE_ISSUE + 1, LOOPBOOK_DONE));
    loopwork_clear_rounds(2);
    CHECK_EQ_U64(test, loopwork_clear_count("asks.log", "CLEAN run 20: the build output cannot be cleared\n"), 1);
    CHECK_EQ_U64(test, loopwork_clear_count("asks.log", "CLEAN"), 1);
    CHECK_EQ_U64(test, loopwork_clear_count("alive.json", "clean-up: the build output cannot be cleared"), 1);
    CHECK_EQ_U64(test, loopwork_clear_count("journal.jsonl", "\"tidied\",\"run\":30,"), 1);
    loopwork_clear_stage.cannot_clear = 0;
    loopwork_clear_rounds(1);
    CHECK_EQ_U64(test, loopwork_clear_count("journal.jsonl", "\"tidied\",\"run\":20,"), 1);
}

static void one_clearing_goes_at_a_time(ctest_t *test) {
    CHECK(test, loopwork_clear_begin(LOOPWORK_CLEAR_LONG));
    CHECK(test, loopwork_clear_goes());
    CHECK(test, loopwork_clear_until(LOOPSTAGE_ISSUE + 1, LOOPBOOK_READING));
    loopwork_clear_rounds(3);
    CHECK_EQ_U64(test, loopwork_clear_work.book.trees, 2);
    CHECK_EQ_I64(test, loopwork_clear_stage.clearing, LOOPSTAGE_FIRST_RUN);
    loopwork_clear_stage.clear_until = 0;
    loopwork_clear_rounds(1);
    CHECK_EQ_I64(test, loopwork_clear_stage.clearing, LOOPWORK_CLEAR_SECOND_RUN);
    CHECK(test, loopwork_clear_stage.run[1].tree);
    CHECK_EQ_U64(test, loopwork_clear_stage.counts.clashes, 0);
}

static void the_disk_floor_counts_what_is_free_now(ctest_t *test) {
    CHECK(test, loopwork_clear_begin(LOOPWORK_CLEAR_LONG));
    CHECK(test, loopwork_clear_goes());
    loopwork_clear_stage.disk_gb = -1;
    CHECK(test, loopwork_clear_until(LOOPSTAGE_ISSUE + 1, LOOPBOOK_READING));
    loopwork_clear_say(LOOPSTAGE_ISSUE, "no");
    loopwork_clear_rounds(LOOPWORK_CLEAR_ROUNDS);
    CHECK_EQ_U64(test, loopwork_clear_stage.counts.agains, 0);
    CHECK_EQ_I64(test, loopwork_clear_state(LOOPSTAGE_ISSUE), LOOPBOOK_NO);
    loopwork_clear_stage.disk_gb = 100;
    CHECK(test, loopwork_clear_until(LOOPSTAGE_ISSUE, LOOPBOOK_WORKS));
    CHECK_EQ_I64(test, loopwork_clear_stage.clearing, LOOPSTAGE_FIRST_RUN);
}

static void a_run_no_longer_in_the_book_is_left(ctest_t *test) {
    CHECK(test, loopwork_clear_begin(LOOPWORK_CLEAR_LONG));
    CHECK(test, loopwork_clear_goes());
    loopwork_clear_work.book.trees = 0;
    loopwork_clear_rounds(1);
    CHECK_EQ_U64(test, loopwork_clear_stage.counts.left, 1);
    CHECK_EQ_I64(test, loopwork_clear_work.clean.clearing, 0);
}

CTEST_SUITE("loopwork_clear", {"all_else_goes_on_beside_a_long_clearing", all_else_goes_on_beside_a_long_clearing},
            {"a_no_is_handed_on_beside_a_clearing", a_no_is_handed_on_beside_a_clearing},
            {"a_run_is_not_thrown_away_during_its_clearing", a_run_is_not_thrown_away_during_its_clearing},
            {"a_yes_ends_the_clearing_before_the_press", a_yes_ends_the_clearing_before_the_press},
            {"a_loop_ended_in_the_middle_clears_the_rest_once", a_loop_ended_in_the_middle_clears_the_rest_once},
            {"a_clearing_that_fails_is_said_once_and_stops_nothing", a_clearing_that_fails_is_said_once_and_stops_nothing},
            {"one_clearing_goes_at_a_time", one_clearing_goes_at_a_time},
            {"the_disk_floor_counts_what_is_free_now", the_disk_floor_counts_what_is_free_now},
            {"a_run_no_longer_in_the_book_is_left", a_run_no_longer_in_the_book_is_left})
