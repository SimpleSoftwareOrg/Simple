#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_tools/tests/run_tools_bench.h"

enum { PARENT = 1200, FOLLOWER = 1300, THIRD = 1400, ISSUE = 576 };

static const char patch_text[] = "diff --git a/a.c b/a.c\n";
static const char fix_args[] = "{\"run\":1200,\"note\":\"fix a.c:3\"}";
static run_ledger_book book;
static char args_room[RUN_TOOLS_BENCH_ARGS_MAX];

static run_ledger_row ready_row(uint64_t run_id) {
    run_ledger_row row = {.run_id = run_id, .issue = ISSUE, .phase = RUN_PHASE_READY, .verdict = RUN_PATCH_GOOD, .files = 1,
                          .patch_bytes = sizeof patch_text - 1u};
    memset(row.patch, RUN_TOOLS_BENCH_FILL, sizeof row.patch);
    return row;
}

static bool open_with(bool with_order) {
    run_tools_bench_blob(patch_text);
    return run_tools_bench_open(with_order) && run_tools_bench_rows(&book);
}

static bool hold_ready(bool with_order) {
    book = (run_ledger_book){.used = 1};
    book.rows[0] = ready_row(PARENT);
    return open_with(with_order);
}

static bool hold_chain(uint8_t phase) {
    book = (run_ledger_book){.used = 2, .limit = 2};
    book.rows[0] = ready_row(PARENT);
    book.rows[1] = ready_row(FOLLOWER);
    book.rows[1].parent = PARENT;
    book.rows[1].tries = 1;
    book.rows[1].phase = phase;
    return open_with(true);
}

static bool refused(uint32_t which, const char *args, const char *words) {
    if (run_tools_bench_call(RUN_TOOLS_AGAIN, which, args) != EVTEST_OK) return false;
    return run_tools_bench_says(which, 1, words) && run_tools_bench_count(RUN_FOLLOWS) == 0u;
}

static bool says_part(uint32_t which, const char *words) {
    core_str_t said = {.ptr = NULL, .len = 0};
    return run_tools_bench_said(which, 0, &said) && strstr(said.ptr, words) != NULL;
}

static const char *escaped(const char *escape, uint32_t count) {
    core_buf_t text;
    (void)core_buf_init(&text, args_room, sizeof args_room);
    run_tools_put(&text, "{\"run\":1200,\"note\":\"");
    for (uint32_t index = 0; index < count; index++) run_tools_put(&text, escape);
    run_tools_put(&text, "\"}");
    return core_buf_cstr(&text);
}

static bool sent(const char *args, core_str_t want) {
    run_again_asked asked = {0};
    core_str_t note = {.ptr = NULL, .len = 0};
    if (!hold_ready(false) || run_tools_bench_call(RUN_TOOLS_AGAIN, 1, args) != EVTEST_OK) return false;
    if (run_tools_bench_outputs() != 1u || !run_tools_bench_again(&asked, &note)) return false;
    return asked.note_bytes == want.len && core_str_eq(note, want);
}

static void t_the_event_names_run_patch_and_note(ctest_t *test) {
    run_again_asked want = {.run_id = PARENT, .source = RUN_SOURCE_TOOL, .note_bytes = 9};
    run_again_asked asked = {0};
    core_str_t note = {.ptr = NULL, .len = 0};
    CHECK(test, hold_ready(false));
    memset(want.patch, RUN_TOOLS_BENCH_FILL, sizeof want.patch);
    want.call_seq = run_tools_bench_seq();
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_AGAIN, 1, fix_args), EVTEST_OK);
    CHECK_EQ_U64(test, run_tools_bench_outputs(), 1);
    CHECK(test, run_tools_bench_again(&asked, &note));
    CHECK_EQ_MEM(test, &asked, sizeof asked, &want, sizeof want);
    CHECK(test, core_str_eq(note, core_str_from_cstr("fix a.c:3")));
    CHECK_EQ_U64(test, run_tools_bench_waits()->open[0].call_seq, want.call_seq);
}

static void t_a_note_is_sent_byte_for_byte(ctest_t *test) {
    static const char mixed[] = "say \"no\"\nb.c:7\t\xF0\x9F\x90\x9B \\ end ";
    static char letters[RUN_NOTE_MAX];
    CHECK(test, sent("{\"run\":1200,\"note\":\"x\"}", core_str_from_cstr("x")));
    CHECK(test, sent("{\"run\":1200,\"note\":\"say \\\"no\\\"\\nb.c:7\\t\\ud83d\\udc1b \\\\ end \"}", core_str_from_cstr(mixed)));
    for (uint32_t index = 0; index < sizeof letters; index++) letters[index] = index % 2u == 0u ? '\xC3' : '\xA4';
    CHECK(test, sent(escaped("\\u00e4", RUN_NOTE_MAX / 2u), (core_str_t){.ptr = letters, .len = sizeof letters}));
    memset(letters, 'a', sizeof letters);
    CHECK(test, sent(escaped("\\u0061", RUN_NOTE_MAX), (core_str_t){.ptr = letters, .len = sizeof letters}));
}

static void t_a_longer_note_is_refused_and_never_cut(ctest_t *test) {
    CHECK(test, hold_ready(true));
    CHECK(test, refused(1, escaped("a", RUN_NOTE_MAX + 1u), "note is 2049 bytes, at most 2048"));
    CHECK_EQ_U64(test, run_tools_bench_outputs(), 1);
    CHECK(test, refused(2, escaped("\\u00e4", RUN_NOTE_MAX / 2u + 1u), "note is 2050 bytes, at most 2048"));
    CHECK_EQ_U64(test, run_tools_bench_outputs(), 1);
}

static void t_a_run_without_a_patch_is_refused_at_once(ctest_t *test) {
    book = (run_ledger_book){.used = 1};
    book.rows[0] = (run_ledger_row){.run_id = PARENT, .issue = ISSUE, .phase = RUN_PHASE_RUNNING};
    CHECK(test, open_with(true));
    CHECK(test, refused(1, fix_args, "run 1200 has no stored patch: running"));
    CHECK_EQ_U64(test, run_tools_bench_outputs(), 1);
    CHECK(test, refused(2, "{\"run\":5,\"note\":\"fix\"}", "no such run"));
    CHECK_EQ_U64(test, run_tools_bench_outputs(), 1);
}

static void t_the_ninth_caller_is_told_to_ask_again(ctest_t *test) {
    CHECK(test, hold_ready(false));
    for (uint32_t index = 0; index < RUN_TOOLS_WAITS; index++) {
        CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_AGAIN, index, fix_args), EVTEST_OK);
        CHECK_EQ_U64(test, run_tools_bench_count(RUN_AGAIN_ASKED), 1);
    }
    CHECK(test, refused(RUN_TOOLS_WAITS, fix_args, "busy, ask again"));
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_AGAIN_ASKED), 0);
}

static void t_a_taken_note_starts_a_run_that_names_its_parent(ctest_t *test) {
    char want[64];
    core_buf_t text;
    CHECK(test, hold_ready(true));
    (void)core_buf_init(&text, want, sizeof want);
    run_tools_put_number(&text, "run ", run_tools_bench_seq() + 1u, " started for issue 576");
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_AGAIN, 1, fix_args), EVTEST_OK);
    CHECK(test, run_tools_bench_says(1, 0, want));
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_FOLLOWS), 1);
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_BRIEF_WANTED), 1);
    CHECK_EQ_U64(test, run_tools_bench_waits()->open[0].call_seq, 0);
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUN, 2, "{}"), EVTEST_OK);
    CHECK(test, says_part(2, "\nstate: preparing\ncontinues: run 1200, try 1 of 3\n"));
}

static bool parent_refused(uint8_t phase, uint8_t tries, const char *words) {
    book = (run_ledger_book){.used = 1};
    book.rows[0] = ready_row(PARENT);
    book.rows[0].phase = phase;
    book.rows[0].tries = tries;
    return open_with(true) && refused(1, fix_args, words);
}

static bool pull_refused(uint8_t phase, uint8_t state, const char *words) {
    book = (run_ledger_book){.used = 1};
    book.rows[0] = ready_row(PARENT);
    book.rows[0].phase = phase;
    book.rows[0].pull = 7u;
    book.rows[0].pull_state = state;
    return open_with(true) && refused(1, fix_args, words);
}

static void t_a_pull_request_that_ended_is_named(ctest_t *test) {
    static const uint8_t phases[] = {RUN_PHASE_PUBLISHED, RUN_PHASE_DISCARDING, RUN_PHASE_DISCARDED};
    static const char merged[] = "run 1200 cannot be continued: its pull request is merged, start the issue again if something is left to do";
    static const char closed[] = "run 1200 cannot be continued: its pull request is closed, start the issue again if something is left to do";
    for (uint32_t index = 0; index < sizeof phases; index++) {
        CHECK(test, pull_refused(phases[index], RUN_PULL_MERGED, merged));
        CHECK(test, pull_refused(phases[index], RUN_PULL_CLOSED, closed));
    }
}

static void t_run_order_refuses_in_words(ctest_t *test) {
    static const char no_repair[] =
        "run 1200 cannot be continued: it has no patch that can still be published, or its patch has changed since you read it; "
        "look at the run again";
    CHECK(test, parent_refused(RUN_PHASE_READY, RUN_TRIES_MAX, "run 1200 is the third try in a row, start the issue again"));
    CHECK(test, parent_refused(RUN_PHASE_PUBLISHED, 0, no_repair));
    CHECK(test, parent_refused(RUN_PHASE_PUBLISHING, 0, "run 1200 is publishing: this is not possible now"));
    CHECK(test, hold_chain(RUN_PHASE_RUNNING));
    CHECK(test, refused(5, fix_args, "busy: run 1300 is working on issue 576"));
}

static void t_a_patch_that_is_gone_starts_nothing(ctest_t *test) {
    CHECK(test, hold_ready(true));
    run_tools_bench_blob(NULL);
    CHECK(test, refused(1, fix_args, "the patch of run 1200 is no longer stored, start the issue again"));
}

static void t_a_run_with_a_published_successor_is_not_published(ctest_t *test) {
    static const char later[] = "run 1200 is ready: publish is not possible, run 1300, which went on from it, is published";
    CHECK(test, hold_chain(RUN_PHASE_READY));
    book.rows[1].pull = 7;
    CHECK(test, open_with(true));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_PUBLISH, 1, "{\"run\":1200}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(1, 1, later));
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_PUBLISH_WANTED), 0);
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUN, 2, "{\"run\":1200}"), EVTEST_OK);
    CHECK(test, says_part(2, "\npossible now: discard, retry"));
}

static void t_a_run_waits_while_its_successor_is_publishing(ctest_t *test) {
    static const char later[] = "busy: run 1300, which went on from this one, is publishing";
    CHECK(test, hold_chain(RUN_PHASE_PUBLISHING));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_PUBLISH, 1, "{\"run\":1200}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(1, 1, later));
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_PUBLISH_WANTED), 0);
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUN, 2, "{\"run\":1200}"), EVTEST_OK);
    CHECK(test, says_part(2, "\npossible now: discard, retry"));
    CHECK(test, hold_chain(RUN_PHASE_READY));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUN, 3, "{\"run\":1200}"), EVTEST_OK);
    CHECK(test, says_part(3, "\npossible now: publish, discard, retry"));
}

static void t_a_continued_run_says_so_and_is_not_published(ctest_t *test) {
    static const char continued[] =
        "busy: run 1300, which went on from this one, is at work; publish is possible when it has ended, or stop it";
    CHECK(test, hold_chain(RUN_PHASE_RUNNING));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_PUBLISH, 1, "{\"run\":1200}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(1, 1, continued));
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_PUBLISH_WANTED), 0);
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUN, 2, "{\"run\":1200}"), EVTEST_OK);
    CHECK(test, says_part(2, "\nstate: ready\ncontinued by: run 1300\n"));
    CHECK(test, says_part(2, "\npossible now: discard, retry"));
    CHECK(test, hold_chain(RUN_PHASE_READY));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUN, 3, "{\"run\":1200}"), EVTEST_OK);
    CHECK(test, says_part(3, "\ncontinued by: run 1300\n"));
    CHECK(test, says_part(3, "\npossible now: publish, discard, retry"));
}

static void t_the_first_of_three_names_the_run_at_work(ctest_t *test) {
    static const char at_work[] =
        "busy: run 1400, which went on from this one, is at work; publish is possible when it has ended, or stop it";
    CHECK(test, hold_chain(RUN_PHASE_READY));
    book.used = 3;
    book.rows[2] = ready_row(THIRD);
    book.rows[2].parent = FOLLOWER;
    book.rows[2].tries = 2;
    book.rows[2].phase = RUN_PHASE_RUNNING;
    CHECK(test, open_with(true));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_PUBLISH, 1, "{\"run\":1200}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(1, 1, at_work));
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_PUBLISH_WANTED), 0);
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_PUBLISH, 2, "{\"run\":1300}"), EVTEST_OK);
    CHECK(test, run_tools_bench_says(2, 1, at_work));
    CHECK_EQ_U64(test, run_tools_bench_count(RUN_PUBLISH_WANTED), 0);
}

static bool tells_nothing_of_the_note(uint32_t which) {
    core_str_t said = {.ptr = NULL, .len = 0};
    return run_tools_bench_said(which, 0, &said) && said.len > 0u && strstr(said.ptr, "fix a.c") == NULL;
}

static void t_no_answer_of_a_follow_up_holds_the_note(ctest_t *test) {
    uint64_t follower;
    CHECK(test, hold_ready(true));
    follower = run_tools_bench_seq() + 1u;
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_AGAIN, 1, fix_args), EVTEST_OK);
    CHECK(test, tells_nothing_of_the_note(1));
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUN, 2, "{}"), EVTEST_OK);
    CHECK(test, tells_nothing_of_the_note(2));
    CHECK_EQ_I64(test, run_tools_bench_brief_failed(follower, RUN_BRIEF_WHY_SECRET), EVTEST_OK);
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_RUN, 3, "{}"), EVTEST_OK);
    CHECK(test, says_part(3, "continues: run 1200") && tells_nothing_of_the_note(3));
}

static void t_the_answer_reaches_the_caller_who_asked(ctest_t *test) {
    run_answered answer = {.run_id = FOLLOWER, .issue = ISSUE, .verb = RUN_VERB_RETRY, .source = RUN_SOURCE_TOOL,
                           .answer = RUN_ANSWER_TAKEN};
    uint64_t first;
    uint64_t second;
    CHECK(test, hold_ready(false));
    first = run_tools_bench_seq();
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_AGAIN, 1, fix_args), EVTEST_OK);
    second = run_tools_bench_seq();
    CHECK_EQ_I64(test, run_tools_bench_call(RUN_TOOLS_AGAIN, 2, fix_args), EVTEST_OK);
    answer.call_seq = second;
    CHECK_EQ_I64(test, run_tools_bench_answer(&answer), EVTEST_OK);
    CHECK(test, run_tools_bench_says(2, 0, "run 1300 started for issue 576"));
    answer.call_seq = first;
    answer.answer = RUN_ANSWER_TRIES;
    answer.run_id = PARENT;
    CHECK_EQ_I64(test, run_tools_bench_answer(&answer), EVTEST_OK);
    CHECK(test, run_tools_bench_says(1, 1, "run 1200 is the third try in a row, start the issue again"));
}

CTEST_SUITE("run_tools_again",
            {"no_answer_of_a_follow_up_holds_the_note", t_no_answer_of_a_follow_up_holds_the_note},
            {"the_event_names_run_patch_and_note", t_the_event_names_run_patch_and_note},
            {"a_note_is_sent_byte_for_byte", t_a_note_is_sent_byte_for_byte},
            {"a_longer_note_is_refused_and_never_cut", t_a_longer_note_is_refused_and_never_cut},
            {"a_run_without_a_patch_is_refused_at_once", t_a_run_without_a_patch_is_refused_at_once},
            {"the_ninth_caller_is_told_to_ask_again", t_the_ninth_caller_is_told_to_ask_again},
            {"a_taken_note_starts_a_run_that_names_its_parent", t_a_taken_note_starts_a_run_that_names_its_parent},
            {"a_pull_request_that_ended_is_named", t_a_pull_request_that_ended_is_named},
            {"run_order_refuses_in_words", t_run_order_refuses_in_words},
            {"a_patch_that_is_gone_starts_nothing", t_a_patch_that_is_gone_starts_nothing},
            {"a_run_with_a_published_successor_is_not_published", t_a_run_with_a_published_successor_is_not_published},
            {"a_run_waits_while_its_successor_is_publishing", t_a_run_waits_while_its_successor_is_publishing},
            {"a_continued_run_says_so_and_is_not_published", t_a_continued_run_says_so_and_is_not_published},
            {"the_first_of_three_names_the_run_at_work", t_the_first_of_three_names_the_run_at_work},
            {"the_answer_reaches_the_caller_who_asked", t_the_answer_reaches_the_caller_who_asked})
