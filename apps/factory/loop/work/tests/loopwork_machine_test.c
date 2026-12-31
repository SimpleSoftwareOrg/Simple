#include <string.h>

#include "apps/factory/loop/work/loopwork.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum { LOOPWORK_MACHINE_MINUTE_MS = 60000, LOOPWORK_MACHINE_MOST = 90, LOOPWORK_MACHINE_FEW = 9 };

static loopwork loopwork_machine_work;
static loopstage loopwork_machine_stage;

static const loopbook_ticket *loopwork_machine_ticket(void) {
    static const loopbook_ticket none;
    const loopbook_ticket *ticket = loopbook_find(&loopwork_machine_work.book, LOOPSTAGE_ISSUE);
    return ticket != NULL ? ticket : &none;
}

static bool loopwork_machine_open(void) {
    loopwork *work = &loopwork_machine_work;
    return loopwork_open(work, &loopwork_machine_stage.world) && loopwork_read_settings(work) && loopwork_read_journal(work, true);
}

static const char loopwork_machine_not_ready[] = "agent failed\noutcome: agent failed\ncause: exit code\nexit code: 66\n"
    "tokens: input 0, output 0\npatch: none\nAccording to the agent's output: no last message, 0 commands";

static void loopwork_machine_minutes(uint32_t minutes) {
    for (uint32_t minute = 0; minute < minutes; minute++) {
        loopwork_machine_stage.now += LOOPWORK_MACHINE_MINUTE_MS;
        loopwork_round(&loopwork_machine_work);
    }
}

static void a_machine_that_is_not_ready_costs_no_try_and_stops_the_loop(ctest_t *test) {
    loopstage_init(&loopwork_machine_stage);
    loopwork_machine_stage.end_state = loopwork_machine_not_ready;
    CHECK(test, loopwork_machine_open());
    loopwork_machine_minutes(9);
    CHECK_EQ_U64(test, loopwork_machine_stage.counts.starts, 1);
    loopwork_machine_minutes(90);
    CHECK_EQ_U64(test, loopwork_machine_stage.counts.starts, 3);
    CHECK(test, core_str_find(core_str_from_cstr(loopwork_machine_work.book.halt), core_str_from_cstr("not ready for this project")) != CORE_NPOS);
    CHECK_EQ_I64(test, loopwork_machine_ticket()->state, LOOPBOOK_AGAIN);
    CHECK_EQ_U64(test, loopwork_machine_ticket()->failures + loopwork_machine_ticket()->nos + loopwork_machine_work.book.results, 0);
    loopwork_machine_stage.end_state = NULL;
    loopstage_put(&loopwork_machine_stage, "orders", "{\"what\": \"go\"}\n");
    loopwork_machine_minutes(20);
    CHECK_EQ_I64(test, loopwork_machine_ticket()->state, LOOPBOOK_READING);
    CHECK_EQ_U64(test, loopwork_machine_work.book.not_ready, 0);
}

static const char loopwork_machine_restarted[] = "crashed: the factory was restarted\ncause: none";
static const char loopwork_machine_agent[] = "agent failed\ncause: none\ntokens: input 5, output 0\npatch: none";
static const char loopwork_machine_untold[] =
    "crashed\ncause: exit code\nexit code: 66\ntokens: input 0, output 0\npatch: none\nThe agent's output is being read";

static bool loopwork_machine_begin(const char *end_state) {
    loopstage_init(&loopwork_machine_stage);
    loopwork_machine_stage.end_state = end_state;
    return loopwork_machine_open();
}

static void loopwork_machine_until_machines(uint32_t machines) {
    loopwork_machine_stage.end_state = loopwork_machine_not_ready;
    for (uint32_t minute = 0; minute < LOOPWORK_MACHINE_MOST && loopwork_machine_ticket()->machines < machines; minute++) loopwork_machine_minutes(1);
}

static void loopwork_machine_until_next(const char *end_state) {
    const uint32_t starts = loopwork_machine_stage.counts.starts;
    const int64_t run = loopwork_machine_ticket()->run;
    loopwork_machine_stage.end_state = end_state;
    for (uint32_t minute = 0; minute < LOOPWORK_MACHINE_MOST && loopwork_machine_stage.counts.starts == starts; minute++) loopwork_machine_minutes(1);
    for (uint32_t minute = 0; minute < LOOPWORK_MACHINE_MOST; minute++) {
        if (loopwork_machine_ticket()->state != LOOPBOOK_WORKS && loopwork_machine_ticket()->run != run) return;
        loopwork_machine_minutes(1);
    }
}

static uint32_t loopwork_machine_said(const char *words) {
    static char text[LOOPSTAGE_TEXT];
    const ports_kfs_t home = simfs_port(&loopwork_machine_stage.home.files);
    size_t length = 0;
    uint32_t count = 0;
    if (home.ops->read_all(home.ctx, core_str_from_cstr("asks.log"), (ports_room_t){text, sizeof text - 1u}, &length) != PORTS_KFS_OK) return 0;
    text[length] = '\0';
    for (const char *place = strstr(text, words); place != NULL; place = strstr(place + 1, words)) count++;
    return count;
}

static void only_a_run_that_reached_its_agent_begins_the_count_again(ctest_t *test) {
    CHECK(test, loopwork_machine_begin(loopwork_machine_not_ready));
    loopwork_machine_until_machines(2);
    loopwork_machine_until_next(loopwork_machine_agent);
    CHECK_EQ_U64(test, loopwork_machine_work.book.not_ready, 0);
    CHECK_EQ_U64(test, loopwork_machine_ticket()->machines, 2);
    loopwork_machine_until_machines(4);
    loopwork_machine_until_next(loopwork_machine_restarted);
    CHECK_EQ_U64(test, loopwork_machine_work.book.not_ready, 2);
    CHECK_EQ_STR(test, loopwork_machine_work.book.halt, "");
    loopwork_machine_until_machines(5);
    CHECK(test, loopwork_machine_work.book.halt[0] != '\0');
    CHECK_EQ_U64(test, loopwork_machine_said("PERSON #7: three runs ended with 66"), 1);
}

static void the_sixth_66_of_a_ticket_sets_it_aside(ctest_t *test) {
    CHECK(test, loopwork_machine_begin(loopwork_machine_not_ready));
    for (uint32_t turn = 1; turn <= 6; turn++) {
        loopwork_machine_until_machines(turn);
        CHECK_EQ_U64(test, loopwork_machine_ticket()->machines, turn);
        CHECK_EQ_I64(test, loopwork_machine_ticket()->state, turn < 6 ? LOOPBOOK_AGAIN : LOOPBOOK_ASIDE);
        loopstage_put(&loopwork_machine_stage, "orders", "{\"what\": \"go\"}\n");
        CHECK(test, loopwork_machine_open());
        if (turn == 3) loopwork_machine_until_next(loopwork_machine_restarted);
    }
    CHECK_EQ_U64(test, loopwork_machine_said("PERSON #7: 6 of its runs ended with 66"), 1);
    CHECK_EQ_U64(test, loopwork_machine_said("then `retry 7`"), 1);
    CHECK_EQ_U64(test, loopwork_machine_work.book.results, 0);
    loopstage_put(&loopwork_machine_stage, "orders", "{\"what\": \"go\"}\n{\"what\": \"retry\", \"issue\": 7}\n");
    loopwork_machine_minutes(1);
    CHECK_EQ_U64(test, loopwork_machine_ticket()->machines, 0);
}

static void the_sixth_that_is_also_the_third_in_a_row_stops_the_loop(ctest_t *test) {
    CHECK(test, loopwork_machine_begin(loopwork_machine_not_ready));
    loopwork_machine_until_machines(3);
    loopstage_put(&loopwork_machine_stage, "orders", "{\"what\": \"go\"}\n");
    loopwork_machine_minutes(1);
    CHECK_EQ_STR(test, loopwork_machine_work.book.halt, "");
    loopwork_machine_until_machines(6);
    CHECK_EQ_I64(test, loopwork_machine_ticket()->state, LOOPBOOK_ASIDE);
    CHECK(test, loopwork_machine_work.book.halt[0] != '\0');
    CHECK_EQ_U64(test, loopwork_machine_said("PERSON #7: 6 of its runs ended with 66"), 1);
}

static void a_run_whose_words_come_later_is_waited_for(ctest_t *test) {
    CHECK(test, loopwork_machine_begin(loopwork_machine_untold));
    while (loopwork_machine_stage.counts.starts == 0) loopwork_machine_minutes(1);
    loopwork_machine_minutes(1);
    CHECK_EQ_I64(test, loopwork_machine_ticket()->state, LOOPBOOK_WORKS);
    loopwork_machine_stage.end_state = loopwork_machine_not_ready;
    loopwork_machine_minutes(1);
    CHECK_EQ_U64(test, loopwork_machine_ticket()->machines, 1);
    CHECK_EQ_U64(test, loopwork_machine_ticket()->failures, 0);
    CHECK(test, loopwork_machine_begin(loopwork_machine_untold));
    loopwork_machine_minutes(LOOPWORK_MACHINE_FEW);
    CHECK_EQ_U64(test, loopwork_machine_ticket()->machines, 0);
    CHECK(test, loopwork_machine_ticket()->failures > 0);
}

CTEST_SUITE("loopwork_machine",
            {"a_machine_that_is_not_ready_costs_no_try_and_stops_the_loop", a_machine_that_is_not_ready_costs_no_try_and_stops_the_loop},
            {"only_a_run_that_reached_its_agent_begins_the_count_again", only_a_run_that_reached_its_agent_begins_the_count_again},
            {"the_sixth_66_of_a_ticket_sets_it_aside", the_sixth_66_of_a_ticket_sets_it_aside},
            {"the_sixth_that_is_also_the_third_in_a_row_stops_the_loop", the_sixth_that_is_also_the_third_in_a_row_stops_the_loop},
            {"a_run_whose_words_come_later_is_waited_for", a_run_whose_words_come_later_is_waited_for})
