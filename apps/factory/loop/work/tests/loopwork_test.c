#include "apps/factory/loop/work/loopwork.h"

#include <string.h>

#include "apps/factory/loop/work/tests/loopstage.h"
#include "ctest/ctest.h"

enum { LOOPWORK_TEST_ROUNDS = 40, LOOPWORK_TEST_STEPS = 400, LOOPWORK_TEST_WRITES = 2000, LOOPWORK_TEST_ROUND_MS = 1000 };

static loopwork loopwork_test_work;
static loopstage loopwork_test_stage;

static bool loopwork_test_open(void) {
    loopwork *work = &loopwork_test_work;
    memset(work->last_ms, 0, sizeof work->last_ms);
    memset(work->looked_ms, 0, sizeof work->looked_ms);
    memset(work->wait, 0, sizeof work->wait);
    return loopwork_open(work, &loopwork_test_stage.world) && loopwork_read_settings(work) && loopwork_read_journal(work, true);
}

static const loopbook_ticket *loopwork_test_ticket(void) {
    static loopbook_ticket none;
    const loopbook_ticket *ticket = loopbook_find(&loopwork_test_work.book, LOOPSTAGE_ISSUE);
    return ticket != NULL ? ticket : &none;
}

static void loopwork_test_round(void) {
    loopwork_test_stage.now += LOOPWORK_TEST_ROUND_MS;
    loopwork_round(&loopwork_test_work);
}

static bool loopwork_test_until(loopbook_state state) {
    for (uint32_t round = 0; round < LOOPWORK_TEST_ROUNDS && loopwork_test_ticket()->state != state; round++) loopwork_test_round();
    return loopwork_test_ticket()->state == state;
}

static void loopwork_test_say(const char *word) {
    loopstage_say(&loopwork_test_stage, loopwork_test_ticket()->run, loopwork_test_ticket()->digest, word);
}

static bool loopwork_test_read(void) {
    loopstage_init(&loopwork_test_stage);
    return loopwork_test_open() && loopwork_test_until(LOOPBOOK_READING);
}

static void a_ticket_goes_from_the_list_to_main(ctest_t *test) {
    const loopstage_counts *counts = &loopwork_test_stage.counts;
    CHECK(test, loopwork_test_read());
    CHECK_EQ_U64(test, counts->publishes, 0);
    loopwork_test_say("yes");
    CHECK(test, loopwork_test_until(LOOPBOOK_DONE));
    CHECK_EQ_U64(test, counts->starts, 1);
    CHECK_EQ_U64(test, counts->publishes, 1);
    CHECK_EQ_U64(test, counts->queues, 1);
    CHECK_EQ_U64(test, counts->marks, 2);
    CHECK_EQ_U64(test, counts->closes, 1);
    CHECK(test, loopwork_test_stage.issue_closed);
}

static void a_yes_for_another_patch_publishes_nothing(ctest_t *test) {
    CHECK(test, loopwork_test_read());
    loopstage_say(&loopwork_test_stage, loopwork_test_ticket()->run, "another", "yes");
    for (uint32_t round = 0; round < 3; round++) loopwork_test_round();
    CHECK_EQ_I64(test, loopwork_test_ticket()->state, LOOPBOOK_READING);
    CHECK_EQ_U64(test, loopwork_test_stage.counts.publishes, 0);
}

static void a_patch_that_changed_after_the_yes_is_not_published(ctest_t *test) {
    loopevent event = {.what = LOOPEVENT_ASKED_READING};
    CHECK(test, loopwork_test_read());
    event.number[LOOPEVENT_ISSUE] = LOOPSTAGE_ISSUE;
    event.text[LOOPEVENT_DIGEST] = core_str_from_cstr("read before");
    CHECK(test, loopbook_fold(&loopwork_test_work.book, &event));
    loopwork_test_say("yes");
    CHECK(test, loopwork_test_until(LOOPBOOK_ASIDE));
    CHECK_EQ_STR(test, loopwork_test_ticket()->why, "the patch is not the one that was read");
    CHECK_EQ_U64(test, loopwork_test_stage.counts.publishes, 0);
}

static void a_judge_waits_for_a_person(ctest_t *test) {
    static const int32_t codes[] = {11, 12};
    for (size_t index = 0; index < sizeof codes / sizeof codes[0]; index++) {
        loopstage_init(&loopwork_test_stage);
        loopwork_test_stage.guard_code = codes[index];
        CHECK(test, loopwork_test_open());
        CHECK(test, loopwork_test_until(LOOPBOOK_ASIDE));
        loopwork_test_say("yes");
        for (uint32_t round = 0; round < 3; round++) loopwork_test_round();
        CHECK_EQ_I64(test, loopwork_test_ticket()->state, LOOPBOOK_ASIDE);
        CHECK_EQ_U64(test, loopwork_test_stage.counts.publishes, 0);
        CHECK(test, strncmp(loopwork_test_ticket()->why, "it changes a judge", strlen("it changes a judge")) == 0);
    }
}

static void a_guard_without_an_answer_is_asked_again(ctest_t *test) {
    static const int32_t codes[] = {-9, 1, 2, 126, 127};
    for (size_t index = 0; index < sizeof codes / sizeof codes[0]; index++) {
        loopstage_init(&loopwork_test_stage);
        loopwork_test_stage.guard_code = codes[index];
        CHECK(test, loopwork_test_open());
        for (uint32_t round = 0; round < 6; round++) loopwork_test_round();
        CHECK_EQ_I64(test, loopwork_test_ticket()->state, LOOPBOOK_WORKS);
        loopwork_test_stage.guard_code = 0;
        CHECK(test, loopwork_test_until(LOOPBOOK_READING));
    }
}

static void a_factory_call_that_breaks_is_no_answer(ctest_t *test) {
    static const int32_t codes[] = {-9, 2, 3, 126, 127};
    for (size_t index = 0; index < sizeof codes / sizeof codes[0]; index++) {
        CHECK(test, loopwork_test_read());
        loopwork_test_say("yes");
        loopwork_test_stage.factory_code = codes[index];
        for (uint32_t round = 0; round < 3; round++) loopwork_test_round();
        CHECK_EQ_I64(test, loopwork_test_ticket()->state, LOOPBOOK_READING);
        loopwork_test_stage.factory_code = 0;
        CHECK(test, loopwork_test_until(LOOPBOOK_DONE));
        CHECK_EQ_U64(test, loopwork_test_stage.counts.publishes, 1);
    }
}

static void a_refused_start_is_taken_back(ctest_t *test) {
    loopstage_init(&loopwork_test_stage);
    loopwork_test_stage.refuses = true;
    CHECK(test, loopwork_test_open());
    for (uint32_t round = 0; round < 3; round++) loopwork_test_round();
    CHECK_EQ_I64(test, loopwork_test_ticket()->state, LOOPBOOK_NEW);
    loopwork_test_stage.run[0] = (loopstage_run){.run = LOOPSTAGE_FIRST_RUN, .issue = LOOPSTAGE_ISSUE, .state = LOOPSTAGE_READY, .tree = true};
    loopwork_test_stage.runs = 1;
    loopwork_test_stage.refuses = false;
    for (uint32_t round = 0; round < LOOPWORK_TEST_ROUNDS; round++) loopwork_test_round();
    CHECK(test, loopwork_test_stage.run[0].tree);
    CHECK(test, loopwork_test_ticket()->run != LOOPSTAGE_FIRST_RUN);
}

static void a_ticket_that_is_too_long_does_not_hold_the_next(ctest_t *test) {
    loopstage_init(&loopwork_test_stage);
    loopstage_put(&loopwork_test_stage, "tickets.json", "[{\"issue\": 7, \"why\": \"test\"}, {\"issue\": 8, \"why\": \"test\"}]");
    loopwork_test_stage.too_long = true;
    CHECK(test, loopwork_test_open());
    for (uint32_t round = 0; round < 2; round++) loopwork_test_round();
    CHECK_EQ_U64(test, loopwork_test_stage.counts.starts, 1);
    CHECK_EQ_I64(test, loopwork_test_stage.run[0].issue, 8);
}

static void a_shorter_list_needs_two_readers(ctest_t *test) {
    loopstage_init(&loopwork_test_stage);
    loopwork_test_stage.guard_code = 10;
    CHECK(test, loopwork_test_open());
    CHECK(test, loopwork_test_until(LOOPBOOK_READING));
    CHECK_EQ_I64(test, loopwork_test_ticket()->readers, 2);
    loopwork_test_say("yes");
    for (uint32_t round = 0; round < 3; round++) loopwork_test_round();
    CHECK_EQ_I64(test, loopwork_test_ticket()->state, LOOPBOOK_READING);
}

static void loopwork_test_stop(const char *text) {
    const ports_kfs_t home = simfs_port(&loopwork_test_stage.home.files);
    if (text != NULL) loopstage_put(&loopwork_test_stage, "STOP", text);
    else (void)home.ops->remove(home.ctx, core_str_from_cstr("STOP"));
}

static void a_stop_holds_publish_and_queue(ctest_t *test) {
    const loopstage_counts *counts = &loopwork_test_stage.counts;
    CHECK(test, loopwork_test_read());
    loopwork_test_say("yes");
    loopwork_test_stop("a pause");
    for (uint32_t round = 0; round < 4; round++) loopwork_test_round();
    CHECK_EQ_U64(test, counts->publishes, 0);
    loopwork_test_stop(NULL);
    CHECK(test, loopwork_test_until(LOOPBOOK_PRESSED));
    loopwork_test_stop("");
    for (uint32_t round = 0; round < 4; round++) loopwork_test_round();
    CHECK_EQ_I64(test, loopwork_test_ticket()->state, LOOPBOOK_PULL);
    CHECK_EQ_U64(test, counts->queues, 0);
    loopwork_test_stop(NULL);
    CHECK(test, loopwork_test_until(LOOPBOOK_DONE));
    CHECK_EQ_U64(test, counts->queues, 1);
}

static void a_stop_starts_nothing(ctest_t *test) {
    loopstage_init(&loopwork_test_stage);
    loopwork_test_stop("a pause");
    CHECK(test, loopwork_test_open());
    for (uint32_t round = 0; round < 3; round++) loopwork_test_round();
    CHECK_EQ_U64(test, loopwork_test_stage.counts.starts, 0);
    CHECK_EQ_U64(test, loopwork_test_stage.counts.marks, 0);
}

static bool loopwork_test_whole_way(void) {
    for (uint32_t round = 0; round < LOOPWORK_TEST_ROUNDS; round++) {
        if (loopstage_is_dead(&loopwork_test_stage) && (!loopstage_revive(&loopwork_test_stage) || !loopwork_test_open())) return false;
        loopwork_test_round();
        if (loopwork_test_ticket()->state == LOOPBOOK_READING) loopwork_test_say("yes");
        if (loopwork_test_ticket()->state == LOOPBOOK_DONE && !loopstage_is_dead(&loopwork_test_stage)) return true;
    }
    return false;
}

static bool loopwork_test_whole_way_after_no(void) {
    const int64_t before = LOOPSTAGE_FIRST_RUN;
    for (uint32_t round = 0; round < LOOPWORK_TEST_ROUNDS && loopwork_test_ticket()->run == before; round++) {
        if (loopstage_is_dead(&loopwork_test_stage) && (!loopstage_revive(&loopwork_test_stage) || !loopwork_test_open())) return false;
        loopwork_test_round();
    }
    return loopwork_test_whole_way();
}

static void loopwork_test_nothing_twice(ctest_t *test) {
    const loopstage_counts *counts = &loopwork_test_stage.counts;
    CHECK(test, loopwork_test_whole_way());
    CHECK_EQ_U64(test, counts->starts, 1);
    CHECK_EQ_U64(test, counts->publishes, 1);
}

static void killed_after_any_command_nothing_is_done_twice(ctest_t *test) {
    uint32_t step = 0;
    do {
        step++;
        loopstage_init(&loopwork_test_stage);
        loopwork_test_stage.dies_at = step;
        CHECK(test, loopwork_test_open());
        loopwork_test_nothing_twice(test);
    } while (loopwork_test_stage.steps >= step && step < LOOPWORK_TEST_STEPS);
    CHECK(test, step > LOOPWORK_TEST_ROUNDS);
    CHECK(test, step < LOOPWORK_TEST_STEPS);
}

static void killed_after_a_no_nothing_is_done_twice(ctest_t *test) {
    const loopstage_counts *counts = &loopwork_test_stage.counts;
    uint32_t step = 0;
    do {
        step++;
        CHECK(test, loopwork_test_read());
        loopwork_test_say("no");
        loopwork_test_stage.dies_at = loopwork_test_stage.steps + step;
        CHECK(test, loopwork_test_whole_way_after_no());
        CHECK_EQ_U64(test, counts->starts, 2);
        CHECK_EQ_U64(test, counts->publishes, 1);
    } while (loopwork_test_stage.dies_at == 0 && step < LOOPWORK_TEST_STEPS);
    CHECK(test, step > LOOPWORK_TEST_ROUNDS);
    CHECK(test, step < LOOPWORK_TEST_STEPS);
}

static void killed_in_any_write_nothing_is_done_twice(ctest_t *test) {
    uint64_t write = 0;
    do {
        write++;
        loopstage_init(&loopwork_test_stage);
        CHECK(test, loopwork_test_open());
        loopstage_die_in_write(&loopwork_test_stage, write);
        loopwork_test_nothing_twice(test);
    } while (simfs_steps(&loopwork_test_stage.home.files) >= write && write < LOOPWORK_TEST_WRITES);
    CHECK(test, write > LOOPWORK_TEST_ROUNDS);
    CHECK(test, write < LOOPWORK_TEST_WRITES);
}

static void a_no_goes_back_with_its_note_three_times(ctest_t *test) {
    CHECK(test, loopwork_test_read());
    for (uint32_t turn = 1; turn < 3; turn++) {
        loopwork_test_say("no");
        CHECK(test, loopwork_test_until(LOOPBOOK_NO));
        CHECK_EQ_STR(test, loopwork_test_ticket()->note, "do it");
        CHECK(test, loopwork_test_until(LOOPBOOK_READING));
        CHECK_EQ_U64(test, loopwork_test_stage.counts.starts, turn + 1u);
    }
    loopwork_test_say("no");
    CHECK(test, loopwork_test_until(LOOPBOOK_ASIDE));
    CHECK_EQ_U64(test, loopwork_test_stage.counts.starts, 3);
}

static void a_refused_sign_in_stops_all(ctest_t *test) {
    loopstage_init(&loopwork_test_stage);
    loopwork_test_stage.end_state = "agent failed\ncause: sign-in failed";
    CHECK(test, loopwork_test_open());
    for (uint32_t round = 0; round < LOOPWORK_TEST_ROUNDS; round++) {
        loopwork_test_stage.now += 1000000;
        loopwork_test_round();
    }
    CHECK_EQ_U64(test, loopwork_test_stage.counts.starts, 4);
    CHECK_EQ_STR(test, loopwork_test_work.book.halt, "the sign-in of the agent failed again and again");
}

static void a_red_check_is_not_queued(ctest_t *test) {
    CHECK(test, loopwork_test_read());
    loopwork_test_stage.red = true;
    loopwork_test_say("yes");
    CHECK(test, loopwork_test_until(LOOPBOOK_PULL));
    for (uint32_t round = 0; round < 3; round++) loopwork_test_round();
    CHECK_EQ_U64(test, loopwork_test_ticket()->reruns, 1);
    loopwork_test_stage.now += 1000000;
    loopwork_test_round();
    CHECK_EQ_I64(test, loopwork_test_ticket()->state, LOOPBOOK_ASIDE);
    CHECK_EQ_U64(test, loopwork_test_stage.counts.queues, 0);
}

static void an_order_is_taken_once(ctest_t *test) {
    loopstage_init(&loopwork_test_stage);
    loopstage_put(&loopwork_test_stage, "orders", "{\"what\": \"word\", \"for\": 7, \"word\": \"later\"}\n");
    loopwork_test_stage.dies_at = 1;
    CHECK(test, loopwork_test_open());
    loopwork_test_round();
    CHECK(test, loopstage_is_dead(&loopwork_test_stage));
    CHECK(test, loopstage_revive(&loopwork_test_stage));
    CHECK(test, loopwork_test_open());
    for (uint32_t round = 0; round < 3; round++) loopwork_test_round();
    CHECK_EQ_U64(test, loopwork_test_work.book.words, 1);
    CHECK_EQ_U64(test, loopwork_test_stage.counts.starts, 0);
    loopstage_put(&loopwork_test_stage, "orders", "{\"what\": \"word\", \"for\": 7, \"word\": \"free\"}\n");
    CHECK(test, loopwork_test_until(LOOPBOOK_WORKS));
}

static void a_journal_of_the_script_is_read_and_its_torn_end_cut(ctest_t *test) {
    static const char lines[] =
        "{\"at\": 1777636000, \"what\": \"labels\", \"issue\": 7}\n"
        "{\"at\": 1777636000, \"what\": \"labelled\", \"issue\": 7, \"on\": true}\n"
        "{\"at\": 1777636000, \"what\": \"asked\", \"issue\": 7}\n"
        "{\"at\": 1777636001, \"what\": \"sta";
    loopstage_init(&loopwork_test_stage);
    loopwork_test_stage.marked = true;
    loopstage_put(&loopwork_test_stage, "journal.jsonl", lines);
    CHECK(test, loopwork_test_open());
    CHECK_EQ_I64(test, loopwork_test_ticket()->state, LOOPBOOK_ASKED);
    CHECK(test, loopwork_test_ticket()->ours);
    CHECK(test, loopwork_test_until(LOOPBOOK_WORKS));
    CHECK(test, loopwork_test_open());
    CHECK_EQ_I64(test, loopwork_test_ticket()->state, LOOPBOOK_WORKS);
}

static void a_foreign_mark_starts_nothing(ctest_t *test) {
    loopstage_init(&loopwork_test_stage);
    loopwork_test_stage.marked = true;
    CHECK(test, loopwork_test_open());
    for (uint32_t round = 0; round < 3; round++) loopwork_test_round();
    CHECK_EQ_U64(test, loopwork_test_stage.counts.starts, 0);
}

static bool loopwork_test_trees(uint32_t rounds, uint32_t clears) {
    for (uint32_t round = 0; round < rounds; round++) loopwork_test_round();
    return loopwork_test_stage.counts.clears == clears;
}

static void the_build_output_of_an_ended_run_goes_once(ctest_t *test) {
    CHECK(test, loopwork_test_read());
    CHECK(test, loopwork_test_trees(3, 1));
    CHECK(test, !loopwork_test_stage.run[0].tree);
    CHECK_EQ_U64(test, loopwork_test_work.book.trees, 0);
    CHECK(test, loopwork_test_open());
    CHECK_EQ_U64(test, loopwork_test_work.book.trees, 0);
}

static void a_run_of_somebody_else_keeps_its_build_output(ctest_t *test) {
    loopstage_init(&loopwork_test_stage);
    loopwork_test_stage.run[0] = (loopstage_run){.run = LOOPSTAGE_FIRST_RUN, .issue = LOOPSTAGE_ISSUE, .tree = true};
    loopwork_test_stage.runs = 1;
    CHECK(test, loopwork_test_open());
    CHECK(test, loopwork_test_until(LOOPBOOK_READING));
    CHECK(test, loopwork_test_trees(4, 0));
    CHECK(test, loopwork_test_stage.run[0].tree);
}

static void a_mounted_build_output_waits(ctest_t *test) {
    loopstage_init(&loopwork_test_stage);
    loopwork_test_stage.mounted = true;
    CHECK(test, loopwork_test_open());
    CHECK(test, loopwork_test_until(LOOPBOOK_READING));
    CHECK(test, loopwork_test_trees(4, 0));
    CHECK_EQ_U64(test, loopwork_test_work.book.trees, 1);
    loopwork_test_stage.mounted = false;
    CHECK(test, loopwork_test_trees(1, 1));
}

static void a_run_on_its_way_to_publish_keeps_its_build_output(ctest_t *test) {
    loopstage_init(&loopwork_test_stage);
    loopwork_test_stage.mounted = true;
    CHECK(test, loopwork_test_open());
    CHECK(test, loopwork_test_until(LOOPBOOK_READING));
    loopwork_test_say("yes");
    loopwork_test_round();
    CHECK_EQ_I64(test, loopwork_test_ticket()->state, LOOPBOOK_YES);
    loopwork_test_stage.mounted = false;
    loopwork_test_stop("a pause");
    CHECK(test, loopwork_test_trees(3, 0));
    loopwork_test_stop(NULL);
    CHECK(test, loopwork_test_until(LOOPBOOK_DONE));
    CHECK_EQ_U64(test, loopwork_test_stage.counts.clears, 1);
}

static bool loopwork_test_alive(const char *word) {
    static char text[LOOPSTAGE_NOTE];
    const ports_kfs_t home = simfs_port(&loopwork_test_stage.home.files);
    size_t length = 0;
    if (home.ops->read_all(home.ctx, core_str_from_cstr("alive.json"), (ports_room_t){text, sizeof text}, &length) != PORTS_KFS_OK) return false;
    return core_str_find((core_str_t){text, length}, core_str_from_cstr(word)) != CORE_NPOS;
}

static void a_reading_that_waits_too_long_is_a_state(ctest_t *test) {
    enum { MINUTE_MS = 60000, MINUTES = 20 };
    CHECK(test, loopwork_test_read());
    CHECK(test, loopwork_test_alive("\"state\":\"on\""));
    loopwork_test_stage.now += MINUTES * MINUTE_MS;
    loopwork_test_round();
    CHECK(test, loopwork_test_alive("\"state\":\"late: run 20 waits for its reading\""));
    loopwork_test_say("yes");
    loopwork_test_round();
    CHECK(test, loopwork_test_alive("\"state\":\"on\""));
}

static void a_note_is_cut_in_bytes_at_a_whole_letter(ctest_t *test) {
    enum { LETTERS = 1500, KEPT = 1999 };
    static char note[2 * LETTERS + 2];
    note[0] = 'a';
    for (size_t index = 0; index < LETTERS; index++) memcpy(note + 1 + 2 * index, "\xd0\xb6", 2);
    CHECK(test, loopwork_test_read());
    loopwork_test_stage.note = note;
    loopwork_test_say("no");
    CHECK(test, loopwork_test_until(LOOPBOOK_NO));
    CHECK_EQ_U64(test, strlen(loopwork_test_ticket()->note), KEPT);
    CHECK(test, strncmp(loopwork_test_ticket()->note, note, KEPT) == 0);
}

static void a_loop_of_another_project_stays_in_it(ctest_t *test) {
    loopstage_init(&loopwork_test_stage);
    loopstage_add_settings(&loopwork_test_stage, "\"project\":2");
    loopwork_test_stage.run[0] = (loopstage_run){.run = LOOPSTAGE_FIRST_RUN, .issue = LOOPSTAGE_ISSUE};
    loopwork_test_stage.runs = 1;
    CHECK(test, loopwork_test_open());
    CHECK(test, loopwork_test_until(LOOPBOOK_READING));
    CHECK_EQ_U64(test, loopwork_test_stage.runs, 2);
    CHECK_EQ_I64(test, loopwork_test_stage.run[1].project, 2);
    CHECK_EQ_I64(test, loopwork_test_ticket()->run, loopwork_test_stage.run[1].run);
}

CTEST_SUITE("loopwork", {"a_ticket_goes_from_the_list_to_main", a_ticket_goes_from_the_list_to_main},
            {"a_yes_for_another_patch_publishes_nothing", a_yes_for_another_patch_publishes_nothing},
            {"a_patch_that_changed_after_the_yes_is_not_published", a_patch_that_changed_after_the_yes_is_not_published},
            {"a_judge_waits_for_a_person", a_judge_waits_for_a_person}, {"a_shorter_list_needs_two_readers", a_shorter_list_needs_two_readers},
            {"a_stop_holds_publish_and_queue", a_stop_holds_publish_and_queue}, {"a_stop_starts_nothing", a_stop_starts_nothing},
            {"killed_after_any_command_nothing_is_done_twice", killed_after_any_command_nothing_is_done_twice},
            {"killed_after_a_no_nothing_is_done_twice", killed_after_a_no_nothing_is_done_twice},
            {"killed_in_any_write_nothing_is_done_twice", killed_in_any_write_nothing_is_done_twice},
            {"a_no_goes_back_with_its_note_three_times", a_no_goes_back_with_its_note_three_times},
            {"a_refused_sign_in_stops_all", a_refused_sign_in_stops_all}, {"a_red_check_is_not_queued", a_red_check_is_not_queued},
            {"an_order_is_taken_once", an_order_is_taken_once},
            {"a_journal_of_the_script_is_read_and_its_torn_end_cut", a_journal_of_the_script_is_read_and_its_torn_end_cut},
            {"a_foreign_mark_starts_nothing", a_foreign_mark_starts_nothing},
            {"the_build_output_of_an_ended_run_goes_once", the_build_output_of_an_ended_run_goes_once},
            {"a_run_of_somebody_else_keeps_its_build_output", a_run_of_somebody_else_keeps_its_build_output},
            {"a_loop_of_another_project_stays_in_it", a_loop_of_another_project_stays_in_it},
            {"a_guard_without_an_answer_is_asked_again", a_guard_without_an_answer_is_asked_again},
            {"a_factory_call_that_breaks_is_no_answer", a_factory_call_that_breaks_is_no_answer},
            {"a_refused_start_is_taken_back", a_refused_start_is_taken_back},
            {"a_ticket_that_is_too_long_does_not_hold_the_next", a_ticket_that_is_too_long_does_not_hold_the_next},
            {"a_mounted_build_output_waits", a_mounted_build_output_waits},
            {"a_run_on_its_way_to_publish_keeps_its_build_output", a_run_on_its_way_to_publish_keeps_its_build_output},
            {"a_reading_that_waits_too_long_is_a_state", a_reading_that_waits_too_long_is_a_state},
            {"a_note_is_cut_in_bytes_at_a_whole_letter", a_note_is_cut_in_bytes_at_a_whole_letter})
