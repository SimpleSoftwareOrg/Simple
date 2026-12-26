#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/read/usage_read.h"

enum { LONG_NAME = 65, TEXT_BYTES = 1024 };

typedef usage_line_kind stream_reader(usage_reading *reading, core_str_t line);

typedef struct line_change {
    const char *old;
    const char *now;
} line_change;

static const char init[] = "{\"event\":\"init\",\"conversation_id\":\"talk-1\",\"init\":{\"model\":\"model-g\",\"tools\":[\"a\"]}}";
static const char step[] =
    "{\"event\":\"step_update\",\"step_update\":{\"conversation_id\":\"talk-1\",\"step_index\":4,\"state\":\"DONE\","
    "\"step_type\":\"agent_response\",\"text_delta\":\"private\",\"usage\":{\"input_tokens\":70,\"output_tokens\":90,"
    "\"thinking_tokens\":25,\"cache_read_tokens\":500,\"total_tokens\":160}}}";
static const char step_record[] = "talk-1/4\tagy\t1700000005000\tfile\t\ttalk-1\t\t\tmodel-g\t70\t500\t\t\t65\t25";
static const char finish[] =
    "{\"type\":\"step_finish\",\"timestamp\":1700000000123,\"sessionID\":\"ses_1\",\"part\":{\"id\":\"prt_1\","
    "\"messageID\":\"msg_1\",\"type\":\"step-finish\",\"cost\":0.5,\"tokens\":{\"total\":668,\"input\":70,\"output\":90,"
    "\"reasoning\":25,\"cache\":{\"read\":500,\"write\":0}}}}";

static usage_reading reading;
static char written[USAGE_ANSWER_LINE_BYTES + 1];
static char line_text[TEXT_BYTES];
static char record_text[TEXT_BYTES];

static bool open_file(const char *model) {
    return usage_reading_open(&reading, core_str_from_cstr(model), INT64_C(1700000005000));
}

static const char *record_of(stream_reader *read, const char *line) {
    core_buf_t record;
    if (read(&reading, core_str_from_cstr(line)) != USAGE_LINE_ANSWER) return "no answer";
    if (!core_buf_init(&record, written, sizeof written)) return "no memory";
    return usage_answer_write(&reading.answer, &record) ? written : "no record";
}

static const char *change(char *result, const char *text, const line_change *wanted) {
    const char *place = strstr(text, wanted->old);
    core_buf_t changed;
    if (place == NULL || !core_buf_init(&changed, result, TEXT_BYTES)) return "not changed";
    core_buf_put(&changed, text, (size_t)(place - text));
    core_buf_put_str(&changed, core_str_from_cstr(wanted->now));
    core_buf_put_str(&changed, core_str_from_cstr(place + strlen(wanted->old)));
    return result;
}

static const char *with(const char *line, const char *old, const char *now) {
    const line_change wanted = {old, now};
    return change(line_text, line, &wanted);
}

static const char *step_record_with(const char *old, const char *now) {
    const line_change wanted = {old, now};
    return change(record_text, step_record, &wanted);
}

static usage_line_kind kind_of(stream_reader *read, const char *line) {
    return read(&reading, core_str_from_cstr(line));
}

static void t_an_antigravity_step_has_the_model_of_its_init_line(ctest_t *test) {
    CHECK(test, open_file(""));
    CHECK_EQ_U64(test, kind_of(usage_agy_read, init), USAGE_LINE_NOTHING);
    CHECK_EQ_STR(test, record_of(usage_agy_read, step), step_record);
    CHECK(test, !reading.odd);
    CHECK_EQ_U64(test, kind_of(usage_agy_read, with(init, "model-g", "model-h")), USAGE_LINE_NOTHING);
    CHECK_EQ_STR(test, record_of(usage_agy_read, step), step_record_with("model-g", "model-h"));
    CHECK(test, open_file("model-l"));
    CHECK_EQ_STR(test, record_of(usage_agy_read, step), step_record_with("model-g", "model-l"));
    CHECK(test, open_file(""));
    CHECK_EQ_STR(test, record_of(usage_agy_read, step), step_record_with("model-g", ""));
}

static void t_a_checkpoint_counts_and_other_antigravity_lines_do_not(ctest_t *test) {
    CHECK(test, open_file("model-g"));
    CHECK_EQ_STR(test, record_of(usage_agy_read, with(step, "agent_response", "checkpoint")), step_record);
    CHECK_EQ_U64(test, kind_of(usage_agy_read, with(step, "DONE", "ACTIVE")), USAGE_LINE_NOTHING);
    CHECK_EQ_U64(test, kind_of(usage_agy_read, with(step, "\"usage\"", "\"other\"")), USAGE_LINE_NOTHING);
    CHECK_EQ_U64(test, kind_of(usage_agy_read, with(step, "\"step_update\",", "\"result\",")), USAGE_LINE_NOTHING);
    CHECK_EQ_U64(test,
                 kind_of(usage_agy_read, "{\"event\":\"result\",\"result\":{\"conversation_id\":\"talk-1\",\"status\":\"SUCCESS\","
                                         "\"usage\":{\"input_tokens\":9,\"output_tokens\":8}}}"),
                 USAGE_LINE_NOTHING);
    CHECK_EQ_U64(test, kind_of(usage_agy_read, "{\"event\""), USAGE_LINE_MALFORMED);
}

static void t_an_antigravity_step_without_its_name_is_odd(ctest_t *test) {
    CHECK(test, open_file("model-g"));
    CHECK_EQ_U64(test, kind_of(usage_agy_read, with(step, "\"talk-1\"", "\"\"")), USAGE_LINE_ODD);
    CHECK_EQ_U64(test, kind_of(usage_agy_read, with(step, ":4,", ":4.5,")), USAGE_LINE_ODD);
    CHECK_EQ_U64(test, kind_of(usage_agy_read, with(step, "\"step_index\"", "\"index\"")), USAGE_LINE_ODD);
    CHECK_EQ_U64(test,
                 kind_of(usage_agy_read, with(step, "talk-1", "0123456789012345678901234567890123456789012345678901234567890123")),
                 USAGE_LINE_ODD);
    CHECK_EQ_U64(test, kind_of(usage_agy_read, with(init, "\"model-g\"", "7")), USAGE_LINE_ODD);
    CHECK_EQ_STR(test, record_of(usage_agy_read, step), step_record_with("model-g", ""));
}

static void t_a_doubt_in_an_antigravity_step_is_told(ctest_t *test) {
    CHECK(test, open_file("model-g"));
    CHECK_EQ_STR(test, record_of(usage_agy_read, with(step, ":25,", ":95,")), step_record_with("65\t25", "0\t90"));
    CHECK(test, reading.odd);
    CHECK_EQ_STR(test, record_of(usage_agy_read, with(step, "\"output_tokens\"", "\"other\"")),
                 step_record_with("65\t25", "\t25"));
    CHECK(test, reading.odd);
}

static void t_opencode_reasoning_stands_beside_the_output(ctest_t *test) {
    CHECK(test, open_file("model-d"));
    CHECK_EQ_STR(test, record_of(usage_opencode_read, finish),
                 "msg_1\topencode\t1700000000123\trecord\t\tses_1\t\t\tmodel-d\t70\t500\t0\t0\t90\t25");
    CHECK(test, !reading.odd);
    CHECK_EQ_STR(test, record_of(usage_opencode_read, with(finish, "\"write\":0", "\"write\":40")),
                 "msg_1\topencode\t1700000000123\trecord\t\tses_1\t\t\tmodel-d\t70\t500\t40\t\t90\t25");
    CHECK(test, open_file(""));
    CHECK_EQ_STR(test, record_of(usage_opencode_read, with(finish, "\"write\"", "\"other\"")),
                 "msg_1\topencode\t1700000000123\trecord\t\tses_1\t\t\t\t70\t500\t\t\t90\t25");
}

static void t_other_opencode_lines_give_no_answer(ctest_t *test) {
    CHECK(test, open_file("model-d"));
    CHECK_EQ_U64(test, kind_of(usage_opencode_read, with(finish, "step_finish", "tool_use")), USAGE_LINE_NOTHING);
    CHECK_EQ_U64(test, kind_of(usage_opencode_read, with(finish, "\"tokens\"", "\"other\"")), USAGE_LINE_NOTHING);
    CHECK_EQ_U64(test, kind_of(usage_opencode_read, with(finish, "\"msg_1\"", "\"\"")), USAGE_LINE_ODD);
    CHECK_EQ_U64(test, kind_of(usage_opencode_read, with(finish, "1700000000123", "9223372036854775808")), USAGE_LINE_ODD);
    CHECK_EQ_U64(test, kind_of(usage_opencode_read, with(finish, "\"timestamp\"", "\"other\"")), USAGE_LINE_ODD);
    CHECK_EQ_U64(test, kind_of(usage_opencode_read, "{\"type\""), USAGE_LINE_MALFORMED);
    CHECK_EQ_U64(test, kind_of(usage_opencode_read, with(finish, "\"output\"", "\"other\"")), USAGE_LINE_ANSWER);
    CHECK(test, reading.odd);
}

static void t_a_model_of_the_list_has_at_most_64_bytes(ctest_t *test) {
    static char name[LONG_NAME + 1];
    memset(name, 'm', LONG_NAME);
    CHECK(test, !open_file(name));
    name[LONG_NAME - 1] = '\0';
    CHECK(test, open_file(name));
    CHECK_EQ_STR(test, reading.file.model, name);
}

CTEST_SUITE("usage_streams_read",
            {"an_antigravity_step_has_the_model_of_its_init_line", t_an_antigravity_step_has_the_model_of_its_init_line},
            {"a_checkpoint_counts_and_other_antigravity_lines_do_not", t_a_checkpoint_counts_and_other_antigravity_lines_do_not},
            {"an_antigravity_step_without_its_name_is_odd", t_an_antigravity_step_without_its_name_is_odd},
            {"a_doubt_in_an_antigravity_step_is_told", t_a_doubt_in_an_antigravity_step_is_told},
            {"opencode_reasoning_stands_beside_the_output", t_opencode_reasoning_stands_beside_the_output},
            {"other_opencode_lines_give_no_answer", t_other_opencode_lines_give_no_answer},
            {"a_model_of_the_list_has_at_most_64_bytes", t_a_model_of_the_list_has_at_most_64_bytes})
