#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/toolwords/tests/toolwords_kit.h"
#include "tools/lake/toolwords/toolwords_rows_text.h"

enum {
    ONE_SECOND = 1000000,
    DEFAULT_BEHIND = 1000,
    LONG_COMMAND_BYTES = 9000,
    LONG_PREFIX_BYTES = 4,
    STOP_AT_ROW = 2,
    FOREIGN_SYSTEM = 4,
    FOREIGN_KIND = 1011
};

static const int64_t BASE_TIME = 1768910400000000;

static char long_command[LONG_COMMAND_BYTES];
static toolwords_kit_said said;
static uint32_t seen_rows;

static int64_t time_at(int64_t seconds) {
    return BASE_TIME + seconds * ONE_SECOND;
}

static bool write_pair(const toolwords_kit_call *call, const worktree_answered *answered) {
    worktree_answered full = *answered;
    full.workspace = call->workspace;
    full.call = call->seq;
    if (!toolwords_kit_called(call)) return false;
    return toolwords_kit_answered(call->seq + 1, &full);
}

static bool write_first_half(void) {
    static const worktree_answered answers[] = {
        {.end = WORKTREE_CALL_ENDED, .where = WORKTREE_IN_OUR_WORDS, .code = 0, .milliseconds = 1400, .bytes = 14},
        {.end = WORKTREE_CALL_ENDED, .where = WORKTREE_IN_OUR_WORDS, .code = 1, .milliseconds = 500, .bytes = 60},
        {.end = WORKTREE_CALL_ENDED, .where = WORKTREE_IN_OUR_WORDS, .code = 0, .milliseconds = UINT32_MAX, .bytes = 20},
        {.end = WORKTREE_CALL_ENDED, .where = WORKTREE_IN_BOX, .code = 2, .milliseconds = 40, .bytes = 100000, .cut = 1},
    };
    static const struct {
        uint64_t seq;
        uint64_t workspace;
        int64_t seconds;
        uint32_t behind;
        const char *text;
    } rows[] = {
        {1, 1, 1, DEFAULT_BEHIND, "cat a.txt"},
        {3, 1, 10, DEFAULT_BEHIND, "replace lib/secretmarker.c 'old text' secretmarker"},
        {5, 1, 20, UINT32_MAX, "echo a > x && ws done 'first try'"},
        {7, 2, 30, 0, "awk '{print $1}' secretmarker"},
    };
    size_t index;
    for (index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        const toolwords_kit_call call = {rows[index].seq, rows[index].workspace, time_at(rows[index].seconds),
                                         rows[index].behind, core_str_from_cstr(rows[index].text)};
        if (!write_pair(&call, &answers[index])) return false;
    }
    return true;
}

static bool write_second_half(bool noise) {
    static const worktree_answered fifth = {.end = WORKTREE_CALL_CUT_OFF, .where = WORKTREE_WHERE_NOT_KNOWN, .milliseconds = UINT32_MAX};
    static const worktree_answered sixth = {.end = WORKTREE_CALL_REFUSED, .where = WORKTREE_WHERE_NOT_KNOWN};
    static const worktree_answered seventh = {.end = WORKTREE_CALL_TIME_OVER, .where = WORKTREE_IN_OUR_WORDS, .milliseconds = 60000, .bytes = 8};
    static const worktree_answered ninth = {.end = WORKTREE_CALL_CLIENT_GONE, .where = WORKTREE_IN_OUR_WORDS, .milliseconds = 3};
    static const rawfile_event foreign_system = {.system = FOREIGN_SYSTEM, .head = {.len = 4, .kind = TOOLWORDS_KIT_CALLED, .seq = 50}};
    static const rawfile_event foreign_kind = {.system = TOOLWORDS_KIT_SYSTEM, .head = {.len = 8, .kind = FOREIGN_KIND, .seq = 51}};
    const toolwords_kit_call sleep_call = {9, 2, time_at(40), DEFAULT_BEHIND, core_str_from_cstr("sleep 600")};
    const toolwords_kit_call ws_call = {11, 2, time_at(50), DEFAULT_BEHIND, core_str_from_cstr("ws secretmarker")};
    const toolwords_kit_call long_call = {13, 1, time_at(60), DEFAULT_BEHIND, {long_command, sizeof long_command}};
    const toolwords_kit_call open_call = {15, 1, time_at(70), DEFAULT_BEHIND, core_str_from_cstr("git status")};
    const toolwords_kit_call last_call = {17, 1, time_at(75), DEFAULT_BEHIND, core_str_from_cstr("replace a b c && ws results")};
    static worktree_answered full;
    full = seventh;
    full.workspace = 1;
    full.call = 13;
    memcpy(long_command, "cat ", LONG_PREFIX_BYTES);
    memset(long_command + LONG_PREFIX_BYTES, 'a', LONG_COMMAND_BYTES - LONG_PREFIX_BYTES);
    if (!write_pair(&sleep_call, &fifth) || (noise && !toolwords_kit_event(&foreign_system, "junk"))) return false;
    if (!write_pair(&ws_call, &sixth) || (noise && !toolwords_kit_event(&foreign_kind, "morejunk"))) return false;
    return toolwords_kit_called(&long_call) && toolwords_kit_answered(14, &full) && toolwords_kit_called(&open_call) &&
           write_pair(&last_call, &ninth);
}

static bool write_fixture(bool noise) {
    return toolwords_kit_open() && write_first_half() && write_second_half(noise);
}

static bool has_text(const char *hay, size_t hay_len, const char *needle) {
    return core_str_find((core_str_t){hay, hay_len}, core_str_from_cstr(needle)) != CORE_NPOS;
}

static void t_the_rows_of_an_invented_file(ctest_t *test) {
    CHECK(test, write_fixture(false));
    toolwords_kit_run(&said);
    CHECK_EQ_I64(test, said.result, TOOLWORDS_OK);
    CHECK_EQ_U64(test, said.counts.rows, 9);
    CHECK_EQ_U64(test, said.counts.open, 1);
    CHECK_EQ_U64(test, said.counts.without_time, 0);
    CHECK_EQ_U64(test, said.counts.lone_answers, 0);
    CHECK_EQ_U64(test, said.counts.torn_bytes, 0);
    CHECK_EQ_U64(test, said.length, toolwords_rows_text_len);
    CHECK(test, said.length == toolwords_rows_text_len && memcmp(said.text, toolwords_rows_text, said.length) == 0);
}

static void t_no_argument_is_in_the_rows(ctest_t *test) {
    CHECK(test, write_fixture(false));
    toolwords_kit_run(&said);
    CHECK_EQ_I64(test, said.result, TOOLWORDS_OK);
    CHECK(test, !has_text(said.text, said.length, "secretmarker"));
    CHECK(test, !has_text(said.text, said.length, "first try"));
    CHECK(test, !has_text(said.text, said.length, "a.txt"));
}

static void t_other_records_are_passed_over(ctest_t *test) {
    CHECK(test, write_fixture(true));
    toolwords_kit_run(&said);
    CHECK_EQ_I64(test, said.result, TOOLWORDS_OK);
    CHECK_EQ_U64(test, said.counts.rows, 9);
    CHECK(test, said.length == toolwords_rows_text_len && memcmp(said.text, toolwords_rows_text, said.length) == 0);
}

static bool keep_row(void *context, const char *text, size_t length) {
    toolwords_kit_said *target = context;
    if (length >= sizeof target->text - target->length) return false;
    memcpy(target->text + target->length, text, length);
    target->length += length;
    return true;
}

static void t_wrong_numbers_are_found(ctest_t *test) {
    const toolwords_kit_options options = {TOOLWORDS_KIT_ANSWERED, TOOLWORDS_KIT_CALLED, keep_row, &said};
    CHECK(test, write_fixture(false));
    toolwords_kit_run_with(&options, &said);
    CHECK_EQ_I64(test, said.result, TOOLWORDS_FOREIGN);
}

static bool run_bad_event(const rawfile_event *event, const void *payload) {
    if (!toolwords_kit_open() || !toolwords_kit_event(event, payload)) return false;
    toolwords_kit_run(&said);
    return said.result == TOOLWORDS_FOREIGN;
}

static void t_a_record_that_breaks_its_rules(ctest_t *test) {
    static unsigned char bad_called[sizeof(worktree_called) + 3];
    const rawfile_event called_event = {
        TOOLWORDS_KIT_SYSTEM, NULL, {sizeof bad_called, TOOLWORDS_KIT_CALLED, 0, 1, 0, time_at(1)}};
    const rawfile_event answer_event = {
        TOOLWORDS_KIT_SYSTEM, NULL, {sizeof(worktree_answered), TOOLWORDS_KIT_ANSWERED, 0, 2, 0, time_at(2)}};
    worktree_called called = {.workspace = 1, .number = 1, .command_bytes = 3, .text_bytes = 3};
    worktree_answered answered = {.workspace = 1, .call = 99};
    memcpy(bad_called, &called, sizeof called);
    memcpy(bad_called + sizeof called, "cat", 3);
    CHECK(test, run_bad_event(&called_event, bad_called));
    CHECK(test, run_bad_event(&answer_event, &answered));
}

static void t_an_answer_of_another_workspace(ctest_t *test) {
    const toolwords_kit_call call = {1, 1, time_at(1), DEFAULT_BEHIND, core_str_from_cstr("cat")};
    worktree_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.workspace = 2;
    answered.call = 1;
    answered.end = WORKTREE_CALL_ENDED;
    answered.where = WORKTREE_IN_OUR_WORDS;
    CHECK(test, toolwords_kit_open());
    CHECK(test, toolwords_kit_called(&call));
    CHECK(test, toolwords_kit_answered(2, &answered));
    toolwords_kit_run(&said);
    CHECK_EQ_I64(test, said.result, TOOLWORDS_FOREIGN);
}

static bool answer_call(uint64_t seq, uint64_t call, int32_t code) {
    const worktree_answered answered = {
        .workspace = call, .call = call, .end = WORKTREE_CALL_ENDED, .where = WORKTREE_IN_OUR_WORDS, .code = code, .milliseconds = 5, .bytes = 6};
    return toolwords_kit_answered(seq, &answered);
}

static void t_answers_come_in_another_order(ctest_t *test) {
    static const char expected[] = "1\t1\t1768910401000000\t1768910400000000\tcat\town\tended\t11\t5\t6\t0\n"
                                   "3\t3\t1768910403000000\t1768910402000000\tsed\town\tended\t13\t5\t6\t0\n"
                                   "2\t2\t1768910402000000\t1768910401000000\tawk\town\tended\t12\t5\t6\t0\n"
                                   "4\t4\t1768910404000000\t1768910403000000\thead\t\topen\t\t\t\t0\n";
    static const char *const commands[] = {"cat", "awk", "sed", "head"};
    uint64_t seq;
    CHECK(test, toolwords_kit_open());
    for (seq = 1; seq <= sizeof commands / sizeof commands[0]; seq++) {
        const toolwords_kit_call call = {seq, seq, time_at((int64_t)seq), DEFAULT_BEHIND, core_str_from_cstr(commands[seq - 1])};
        CHECK(test, toolwords_kit_called(&call));
    }
    CHECK(test, answer_call(5, 1, 11) && answer_call(6, 3, 13) && answer_call(7, 2, 12));
    toolwords_kit_run(&said);
    CHECK_EQ_I64(test, said.result, TOOLWORDS_OK);
    CHECK_EQ_U64(test, said.counts.lone_answers, 0);
    CHECK_EQ_U64(test, said.counts.open, 1);
    CHECK_EQ_STR(test, said.text, expected);
}

static void t_what_has_no_partner(ctest_t *test) {
    const toolwords_kit_call unknown_time = {2, 1, INT64_MIN, DEFAULT_BEHIND, core_str_from_cstr("cat")};
    const toolwords_kit_call negative_time = {3, 1, -5, DEFAULT_BEHIND, core_str_from_cstr("cat")};
    worktree_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.workspace = 1;
    answered.call = 99;
    answered.end = WORKTREE_CALL_ENDED;
    answered.where = WORKTREE_IN_OUR_WORDS;
    CHECK(test, toolwords_kit_open());
    CHECK(test, toolwords_kit_answered(1, &answered));
    CHECK(test, toolwords_kit_called(&unknown_time));
    CHECK(test, toolwords_kit_called(&negative_time));
    toolwords_kit_run(&said);
    CHECK_EQ_I64(test, said.result, TOOLWORDS_OK);
    CHECK_EQ_U64(test, said.counts.rows, 0);
    CHECK_EQ_U64(test, said.counts.open, 0);
    CHECK_EQ_U64(test, said.counts.without_time, 2);
    CHECK_EQ_U64(test, said.counts.lone_answers, 1);
}

static void t_a_torn_end_is_no_error(ctest_t *test) {
    CHECK(test, write_fixture(false));
    CHECK(test, toolwords_kit_tear());
    toolwords_kit_run(&said);
    CHECK_EQ_I64(test, said.result, TOOLWORDS_OK);
    CHECK(test, said.counts.torn_bytes > 0);
    CHECK_EQ_U64(test, said.counts.open, 2);
    CHECK(test, has_text(said.text, said.length, "\n17\t1\t1768910475000000\t1768910474000000\treplace+ws results\t\topen\t\t\t\t0\n"));
}

static bool write_open_calls(uint32_t count) {
    uint32_t index;
    if (!toolwords_kit_open()) return false;
    for (index = 1; index <= count; index++) {
        const toolwords_kit_call call = {index, 1, time_at(index), DEFAULT_BEHIND, core_str_from_cstr("cat")};
        if (!toolwords_kit_called(&call)) return false;
    }
    return true;
}

static bool discard_row(void *context, const char *text, size_t length) {
    (void)context;
    (void)text;
    (void)length;
    return true;
}

static void t_too_many_open_calls(ctest_t *test) {
    const toolwords_kit_options options = {TOOLWORDS_KIT_CALLED, TOOLWORDS_KIT_ANSWERED, discard_row, NULL};
    CHECK(test, write_open_calls(TOOLWORDS_OPEN));
    toolwords_kit_run_with(&options, &said);
    CHECK_EQ_I64(test, said.result, TOOLWORDS_OK);
    CHECK_EQ_U64(test, said.counts.rows, TOOLWORDS_OPEN);
    CHECK_EQ_U64(test, said.counts.open, TOOLWORDS_OPEN);
    CHECK(test, write_open_calls(TOOLWORDS_OPEN + 1));
    toolwords_kit_run_with(&options, &said);
    CHECK_EQ_I64(test, said.result, TOOLWORDS_TOO_MANY);
}

static bool stop_at_second(void *context, const char *text, size_t length) {
    (void)context;
    (void)text;
    (void)length;
    seen_rows++;
    return seen_rows < STOP_AT_ROW;
}

static void t_the_output_ends(ctest_t *test) {
    const toolwords_kit_options options = {TOOLWORDS_KIT_CALLED, TOOLWORDS_KIT_ANSWERED, stop_at_second, NULL};
    seen_rows = 0;
    CHECK(test, write_fixture(false));
    toolwords_kit_run_with(&options, &said);
    CHECK_EQ_I64(test, said.result, TOOLWORDS_OUTPUT);
    CHECK_EQ_U64(test, seen_rows, STOP_AT_ROW);
}

static void t_the_file_is_not_changed(ctest_t *test) {
    CHECK(test, write_fixture(false));
    CHECK(test, toolwords_kit_snapshot());
    toolwords_kit_run(&said);
    CHECK_EQ_I64(test, said.result, TOOLWORDS_OK);
    CHECK(test, toolwords_kit_same());
    CHECK(test, toolwords_kit_tear());
    CHECK(test, toolwords_kit_snapshot());
    toolwords_kit_run(&said);
    CHECK_EQ_I64(test, said.result, TOOLWORDS_OK);
    CHECK(test, toolwords_kit_same());
}

CTEST_SUITE("toolwords_run", {"the_rows_of_an_invented_file", t_the_rows_of_an_invented_file},
            {"no_argument_is_in_the_rows", t_no_argument_is_in_the_rows},
            {"other_records_are_passed_over", t_other_records_are_passed_over},
            {"wrong_numbers_are_found", t_wrong_numbers_are_found},
            {"a_record_that_breaks_its_rules", t_a_record_that_breaks_its_rules},
            {"an_answer_of_another_workspace", t_an_answer_of_another_workspace},
            {"answers_come_in_another_order", t_answers_come_in_another_order},
            {"what_has_no_partner", t_what_has_no_partner},
            {"a_torn_end_is_no_error", t_a_torn_end_is_no_error},
            {"too_many_open_calls", t_too_many_open_calls},
            {"the_output_ends", t_the_output_ends},
            {"the_file_is_not_changed", t_the_file_is_not_changed})
