#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/collect/tests/collect_kit.h"

enum { TEXT_BYTES = 512 };

static const char answers[] = "answers.tsv";
static const char finish[] =
    "{\"type\":\"step_finish\",\"timestamp\":1700000000123,\"sessionID\":\"ses_1\",\"part\":{\"messageID\":\"msg_1\","
    "\"tokens\":{\"input\":70,\"output\":90,\"reasoning\":25,\"cache\":{\"read\":500,\"write\":0}}}}\n";
static const char from_database[] = "msg_1\topencode\t1700000000100\trecord\t\tses_1\t\t\tmodel-d\t70\t500\t0\t0\t90\t25\n";

static char text[TEXT_BYTES];

static const usage_counts *counts(void) {
    return &collect_kit_now()->counts;
}

static void put_init(const char *path) {
    collect_kit_kind(path, "agy-stream", "lamp\t-");
    collect_kit_text(path, "{\"event\":\"init\",\"conversation_id\":\"talk-1\",\"init\":{\"model\":\"model-g\"}}\n");
}

static void put_step(const char *path, uint32_t step) {
    (void)snprintf(text, sizeof text,
                   "{\"event\":\"step_update\",\"step_update\":{\"conversation_id\":\"talk-1\",\"step_index\":%u,"
                   "\"state\":\"DONE\",\"usage\":{\"input_tokens\":70,\"output_tokens\":90,\"thinking_tokens\":25,"
                   "\"cache_read_tokens\":500}}}\n",
                   step);
    collect_kit_text(path, text);
}

static void put_run(const char *path, uint32_t steps) {
    uint32_t step;
    put_init(path);
    for (step = 0; step < steps; step++) put_step(path, step);
    collect_kit_text(path, "{\"event\":\"result\",\"result\":{\"usage\":{\"input_tokens\":999,\"output_tokens\":999}}}\n");
}

static void t_a_resumed_conversation_is_counted_once(ctest_t *test) {
    CHECK(test, collect_kit_start());
    put_run("/a", 2);
    put_run("/b", 2);
    put_run("/c", 3);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_U64(test, collect_kit_rows(answers), 3);
    CHECK_EQ_U64(test, counts()->repeats, 4);
    CHECK_EQ_U64(test, counts()->different, 0);
    CHECK_EQ_STR(test, collect_kit_table(answers),
                 "talk-1/0\tagy\t0\tfile\tlamp\ttalk-1\t\t\tmodel-g\t70\t500\t\t\t65\t25\n"
                 "talk-1/1\tagy\t0\tfile\tlamp\ttalk-1\t\t\tmodel-g\t70\t500\t\t\t65\t25\n"
                 "talk-1/2\tagy\t2\tfile\tlamp\ttalk-1\t\t\tmodel-g\t70\t500\t\t\t65\t25\n");
}

static void t_a_grown_antigravity_file_keeps_its_model(ctest_t *test) {
    CHECK(test, collect_kit_start());
    put_init("/a");
    put_step("/a", 0);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    put_step("/a", 1);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_U64(test, counts()->lines, 3);
    CHECK_EQ_U64(test, collect_kit_rows(answers), 2);
    CHECK(test, strstr(collect_kit_table(answers), "talk-1/1\tagy\t0\tfile\tlamp\ttalk-1\t\t\tmodel-g\t") != NULL);
}

static void t_the_model_of_one_file_does_not_reach_the_next(ctest_t *test) {
    CHECK(test, collect_kit_start());
    put_run("/a", 1);
    collect_kit_kind("/b", "agy-stream", NULL);
    put_step("/b", 7);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK(test, strstr(collect_kit_table(answers), "\ntalk-1/7\tagy\t1\tfile\t\ttalk-1\t\t\t\t70\t") != NULL);
}

static void t_an_opencode_step_without_the_word_usage_is_counted(ctest_t *test) {
    CHECK(test, collect_kit_start());
    collect_kit_kind("/a", "opencode-stream", "lamp\tmodel-l");
    collect_kit_text("/a", "{\"type\":\"tool_use\",\"broken\"\n");
    collect_kit_text("/a", finish);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_STR(test, collect_kit_table(answers),
                 "msg_1\topencode\t1700000000123\trecord\tlamp\tses_1\t\t\tmodel-l\t70\t500\t0\t0\t90\t25\n");
    CHECK_EQ_U64(test, counts()->malformed, 0);
}

static void t_a_message_in_rows_and_stream_keeps_the_model_of_the_rows(ctest_t *test) {
    CHECK(test, collect_kit_start());
    collect_kit_kind("/rows", "rows", NULL);
    collect_kit_text("/rows", from_database);
    collect_kit_text("/rows", "not a row\n");
    collect_kit_kind("/stream", "opencode-stream", "lamp\t-");
    collect_kit_text("/stream", finish);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_STR(test, collect_kit_table(answers), from_database);
    CHECK_EQ_U64(test, counts()->repeats, 1);
    CHECK_EQ_U64(test, counts()->odd, 1);
}

static void t_the_account_of_the_list_replaces_a_longer_one(ctest_t *test) {
    CHECK(test, collect_kit_start());
    collect_kit_kind("/rows", "rows", "lamp\t-");
    collect_kit_text("/rows", "msg_1\topencode\t5\trecord\tlonger-name\tses_1\t\t\tmodel-d\t70\t500\t0\t0\t90\t25\n");
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_OK);
    CHECK_EQ_STR(test, collect_kit_table(answers),
                 "msg_1\topencode\t5\trecord\tlamp\tses_1\t\t\tmodel-d\t70\t500\t0\t0\t90\t25\n");
}

static void t_rows_stand_before_streams_in_the_list(ctest_t *test) {
    CHECK(test, collect_kit_start());
    collect_kit_kind("/stream", "opencode-stream", NULL);
    collect_kit_text("/stream", finish);
    collect_kit_kind("/rows", "rows", NULL);
    collect_kit_text("/rows", from_database);
    CHECK_EQ_U64(test, collect_kit_run(), USAGE_COLLECT_LIST);
}

CTEST_SUITE("usage_collect_streams",
            {"a_resumed_conversation_is_counted_once", t_a_resumed_conversation_is_counted_once},
            {"a_grown_antigravity_file_keeps_its_model", t_a_grown_antigravity_file_keeps_its_model},
            {"the_model_of_one_file_does_not_reach_the_next", t_the_model_of_one_file_does_not_reach_the_next},
            {"an_opencode_step_without_the_word_usage_is_counted", t_an_opencode_step_without_the_word_usage_is_counted},
            {"a_message_in_rows_and_stream_keeps_the_model_of_the_rows",
             t_a_message_in_rows_and_stream_keeps_the_model_of_the_rows},
            {"the_account_of_the_list_replaces_a_longer_one", t_the_account_of_the_list_replaces_a_longer_one},
            {"rows_stand_before_streams_in_the_list", t_rows_stand_before_streams_in_the_list})
