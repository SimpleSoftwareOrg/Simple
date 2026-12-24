#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/read/usage_read.h"

enum { LINE_BYTES = 2048 };

typedef struct line_word {
    const char *word;
    const char *text;
} line_word;

static const line_word words[] = {
    {"$top", "'timestamp':'2023-11-14T22:13:20.000Z','sessionId':'session-1'"},
    {"$assistant", "'type':'assistant','timestamp':'2023-11-14T22:13:20.000Z','sessionId':'session-1'"},
    {"$refused", "'type':'assistant','timestamp':'2023-11-14T22:13:20.000Z','sessionId':'session-1',"
                 "'message':{'id':'9','model':'<synthetic>','usage':{'input_tokens':0}}"},
    {"$names", "'id':'msg_1','model':'model-a'"},
    {"$input", "'input_tokens':3,'cache_read_input_tokens':500,'cache_creation_input_tokens':70"},
    {"$split", "'cache_creation':{'ephemeral_1h_input_tokens':60,'ephemeral_5m_input_tokens':10}"},
    {"$output", "'output_tokens':90,'output_tokens_details':{'thinking_tokens':25}"},
    {"$standard", "'speed':'standard','service_tier':'standard'"},
};

static const char main_line[] = "{$assistant,'message':{$names,'usage':{$input,$split,$output,$standard}}}";
static const char main_record[] =
    "msg_1\tclaude\t1700000000000\trecord\t\tsession-1\t\t\tmodel-a\t3\t500\t10\t60\t65\t25";

static usage_reading reading;
static char written[USAGE_ANSWER_LINE_BYTES + 1];
static char line_text[LINE_BYTES];

static void put_quoted(core_buf_t *line, const char *text) {
    for (; *text != '\0'; text++) core_buf_put_char(line, (char)(*text == '\'' ? '"' : *text));
}

static const line_word *word_at(core_str_t form) {
    uint32_t index;
    for (index = 0; index < sizeof words / sizeof words[0]; index++) {
        if (core_str_starts_with(form, core_str_from_cstr(words[index].word))) return &words[index];
    }
    return NULL;
}

static core_str_t line_of(const char *form) {
    core_buf_t line;
    if (!core_buf_init(&line, line_text, sizeof line_text)) return (core_str_t){NULL, 0};
    while (*form != '\0') {
        const line_word *word = word_at(core_str_from_cstr(form));
        const char single[] = {*form, '\0'};
        put_quoted(&line, word == NULL ? single : word->text);
        form += word == NULL ? 1 : strlen(word->word);
    }
    return core_buf_overflow(&line) ? (core_str_t){NULL, 0} : core_buf_str(&line);
}

static usage_line_kind reads(const char *form) {
    return usage_claude_read(&reading, line_of(form));
}

static void check_answer(ctest_t *test, const char *form, const char *record) {
    core_buf_t line;
    CHECK_EQ_U64(test, reads(form), USAGE_LINE_ANSWER);
    CHECK(test, core_buf_init(&line, written, sizeof written) && usage_answer_write(&reading.answer, &line));
    CHECK_EQ_STR(test, written, record);
}

static void check_limit(ctest_t *test, const char *form, const char *record) {
    core_buf_t line;
    CHECK_EQ_U64(test, reads(form), USAGE_LINE_LIMIT);
    CHECK(test, core_buf_init(&line, written, sizeof written) && usage_limit_write(&reading.limit, &line));
    CHECK_EQ_STR(test, written, record);
}

static void check_no_record(ctest_t *test, const char *form, usage_line_kind kind) {
    static const usage_answer no_answer;
    static const usage_limit no_limit;
    CHECK_EQ_U64(test, reads(form), kind);
    CHECK(test, memcmp(&reading.answer, &no_answer, sizeof no_answer) == 0);
    CHECK(test, memcmp(&reading.limit, &no_limit, sizeof no_limit) == 0);
    CHECK(test, reading.odd == (kind == USAGE_LINE_ODD));
}

static void t_an_answer_of_the_main_session(ctest_t *test) {
    check_answer(test, main_line, main_record);
    CHECK(test, !reading.odd);
}

static void t_an_answer_of_a_sub_agent(ctest_t *test) {
    check_answer(test,
                 "{'isSidechain':true,'agentId':'agent-1','message':{$names,'usage':{$input,$split,$output}},"
                 "'attributionAgent':'reader','type':'assistant',$top}",
                 "msg_1\tclaude\t1700000000000\trecord\t\tsession-1\tagent-1\treader\tmodel-a\t3\t500\t10\t60\t65\t25");
    CHECK(test, !reading.odd);
}

static void t_thinking_that_is_not_reported_stays_unknown(ctest_t *test) {
    static const char record[] = "msg_1\tclaude\t1700000000000\trecord\t\tsession-1\t\t\tmodel-a\t3\t500\t10\t60\t90\t";
    check_answer(test, "{$assistant,'message':{$names,'usage':{$input,$split,'output_tokens':90}}}", record);
    CHECK(test, !reading.odd);
    check_answer(
        test, "{$assistant,'message':{$names,'usage':{$input,$split,'output_tokens':90,'output_tokens_details':null}}}",
        record);
    CHECK(test, !reading.odd);
}

static void t_thinking_above_the_output_is_odd_and_does_not_wrap(ctest_t *test) {
    check_answer(test,
                 "{$assistant,'message':{$names,'usage':{$input,$split,'output_tokens':90,'output_tokens_details':{'"
                 "thinking_tokens':91}}}}",
                 "msg_1\tclaude\t1700000000000\trecord\t\tsession-1\t\t\tmodel-a\t3\t500\t10\t60\t0\t90");
    CHECK(test, reading.odd);
    check_answer(test,
                 "{$assistant,'message':{$names,'usage':{$input,$split,'output_tokens':90,'output_tokens_details':{'"
                 "thinking_tokens':90}}}}",
                 "msg_1\tclaude\t1700000000000\trecord\t\tsession-1\t\t\tmodel-a\t3\t500\t10\t60\t0\t90");
    CHECK(test, !reading.odd);
}

static void t_writes_without_a_split_count_as_five_minutes(ctest_t *test) {
    static const char record[] = "msg_1\tclaude\t1700000000000\trecord\t\tsession-1\t\t\tmodel-a\t3\t500\t70\t\t65\t25";
    check_answer(test, "{$assistant,'message':{$names,'usage':{$input,$output}}}", record);
    CHECK(test, reading.odd);
    check_answer(test, "{$assistant,'message':{$names,'usage':{$input,'cache_creation':null,$output}}}", record);
    CHECK(test, reading.odd);
}

static void t_half_a_split_is_not_filled_up(ctest_t *test) {
    check_answer(
        test,
        "{$assistant,'message':{$names,'usage':{$input,'cache_creation':{'ephemeral_1h_input_tokens':60},$output}}}",
        "msg_1\tclaude\t1700000000000\trecord\t\tsession-1\t\t\tmodel-a\t3\t500\t\t60\t65\t25");
    CHECK(test, reading.odd);
}

static void t_another_speed_or_tier_joins_the_model(ctest_t *test) {
    check_answer(
        test,
        "{$assistant,'message':{$names,'usage':{$input,$split,$output,'speed':'fast','service_tier':'standard'}}}",
        "msg_1\tclaude\t1700000000000\trecord\t\tsession-1\t\t\tmodel-a+fast\t3\t500\t10\t60\t65\t25");
    check_answer(
        test, "{$assistant,'message':{$names,'usage':{$input,$split,$output,'service_tier':'batch','speed':'fast'}}}",
        "msg_1\tclaude\t1700000000000\trecord\t\tsession-1\t\t\tmodel-a+fast+batch\t3\t500\t10\t60\t65\t25");
    check_answer(test,
                 "{$assistant,'message':{$names,'usage':{$input,$split,$output,'service_tier':null,'speed':null}}}",
                 main_record);
    check_no_record(test, "{$assistant,'message':{$names,'usage':{$input,$split,$output,'speed':7}}}", USAGE_LINE_ODD);
}

static void t_a_model_that_does_not_fit_with_its_speed_is_odd(ctest_t *test) {
    static const char form[] =
        "{$assistant,'message':{'id':'msg_1',"
        "'model':'mmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmm','usage':{$input,$split,"
        "$output,'speed':'fast'}}}";
    check_no_record(test, form, USAGE_LINE_ODD);
}

static void t_a_refused_call_is_a_limit_of_unknown_share(ctest_t *test) {
    check_limit(test,
                "{$refused,'quotaLimits':{'status':'rejected','resetsAt':1700003600,'rateLimitType':'seven_day'}}",
                "\tsession-1\tseven_day\t1700000000000\t\t1700003600000\t1\ttranscript");
    CHECK(test, !reading.limit.used_known);
    CHECK_EQ_U64(test, reading.limit.used_ppm, 0);
    CHECK_EQ_STR(test, reading.answer.answer_id, "");
    CHECK(test, !reading.odd);
}

static void t_a_reset_in_seconds_becomes_milliseconds(ctest_t *test) {
    CHECK_EQ_U64(test, reads("{$refused,'quotaLimits':{'resetsAt':1700003600,'rateLimitType':'seven_day'}}"),
                 USAGE_LINE_LIMIT);
    CHECK(test, reading.limit.reset_known);
    CHECK_EQ_I64(test, reading.limit.reset_ms, 1700003600000);
    CHECK_EQ_U64(test, reads("{$refused,'quotaLimits':{'resetsAt':9223372036854775,'rateLimitType':'seven_day'}}"),
                 USAGE_LINE_LIMIT);
    CHECK_EQ_I64(test, reading.limit.reset_ms, 9223372036854775000);
    CHECK_EQ_U64(test, reads("{$refused,'quotaLimits':{'resetsAt':9223372036854776,'rateLimitType':'seven_day'}}"),
                 USAGE_LINE_LIMIT);
    CHECK(test, !reading.limit.reset_known && reading.odd);
}

static void t_a_refused_call_without_its_limit_gives_nothing(ctest_t *test) {
    check_no_record(test, "{$refused}", USAGE_LINE_NOTHING);
    check_no_record(test, "{$refused,'quotaLimits':null}", USAGE_LINE_NOTHING);
    check_no_record(test, "{$refused,'quotaLimits':{'resetsAt':1700003600}}", USAGE_LINE_ODD);
    check_limit(test, "{$refused,'quotaLimits':{'rateLimitType':'seven_day'}}",
                "\tsession-1\tseven_day\t1700000000000\t\t\t1\ttranscript");
}

static void t_usage_inside_iterations_and_tool_input_is_not_read(ctest_t *test) {
    check_answer(test,
                 "{$top,'message':{$names,'content':[{'type':'tool_use','id':'tool-1','input':{'model':'x',"
                 "'usage':{'input_tokens':7777,'output_tokens':7777}}}],'usage':{$input,$split,$output,"
                 "'iterations':[{'input_tokens':7777,'output_tokens':7777,'cache_read_input_tokens':7777,"
                 "'cache_creation':{'ephemeral_5m_input_tokens':7777,'ephemeral_1h_input_tokens':7777}}]}},"
                 "'wireToolInputs':{'tool-1':{'message':{'usage':{'input_tokens':7777}},'type':'user'}},"
                 "'type':'assistant'}",
                 main_record);
    CHECK(test, !reading.odd);
}

static void t_a_user_line_with_sums_of_a_sub_agent_gives_nothing(ctest_t *test) {
    check_no_record(test, "{'type':'user',$top,'message':{'role':'user'},'toolUseResult':{'usage':{$input,$output}}}",
                    USAGE_LINE_NOTHING);
    check_no_record(test, "{'type':'user',$top,'message':{$names,'usage':{$input}}}", USAGE_LINE_NOTHING);
    check_no_record(test, "{'message':{'usage':{}}}", USAGE_LINE_NOTHING);
    check_no_record(test, "{'type':'assistant',$top,'message':{$names}}", USAGE_LINE_NOTHING);
}

static void t_the_order_of_keys_does_not_matter(ctest_t *test) {
    check_answer(test,
                 "{'type':'assistant','message':{'usage':{$standard,"
                 "'output_tokens_details':{'thinking_tokens':25},'output_tokens':90,$split,"
                 "'cache_creation_input_tokens':70,'cache_read_input_tokens':500,'input_tokens':3},"
                 "'model':'model-a','id':'msg_1'},'sessionId':'session-1','timestamp':'2023-11-14T22:13:20.000Z'}",
                 main_record);
    CHECK(test, !reading.odd);
}

static void t_a_line_without_id_time_or_model_is_odd(ctest_t *test) {
    static const char *const odd[] = {
        "{$assistant,'message':{'model':'model-a','usage':{$input}}}",
        "{$assistant,'message':{'id':'','model':'model-a','usage':{$input}}}",
        "{$assistant,'message':{'id':'a\\tb','model':'model-a','usage':{$input}}}",
        "{$assistant,'message':{'id':'msg_1','usage':{$input}}}",
        "{$assistant,'message':{'id':'msg_1','model':'','usage':{$input}}}",
        "{'type':'assistant','message':{$names,'usage':{$input}}}",
        "{'type':'assistant','timestamp':'2023-11-14','message':{$names,'usage':{$input}}}",
        "{'type':'assistant',$top,'message':{$names,'usage':[]}}",
    };
    uint32_t index;
    for (index = 0; index < sizeof odd / sizeof odd[0]; index++) check_no_record(test, odd[index], USAGE_LINE_ODD);
}

static void t_a_number_that_is_no_count_is_unknown_and_odd(ctest_t *test) {
    check_answer(test,
                 "{$assistant,'message':{$names,'usage':{'input_tokens':-3,'cache_read_input_tokens':1.5,$split,"
                 "'output_tokens':18446744073709551616}}}",
                 "msg_1\tclaude\t1700000000000\trecord\t\tsession-1\t\t\tmodel-a\t\t\t10\t60\t\t");
    CHECK(test, reading.odd);
}

static void t_a_line_cut_anywhere_gives_no_answer(ctest_t *test) {
    size_t whole = line_of(main_line).len;
    size_t length;
    CHECK(test, whole > 0);
    for (length = 0; length < whole; length++) {
        core_str_t line = {line_text, length};
        CHECK_EQ_U64(test, usage_claude_read(&reading, line), USAGE_LINE_MALFORMED);
        CHECK_EQ_STR(test, reading.answer.answer_id, "");
    }
}

static bool reading_holds(const char *text) {
    const char *bytes = (const char *)&reading;
    size_t length = strlen(text);
    size_t index;
    for (index = 0; index + length <= sizeof reading; index++) {
        if (memcmp(bytes + index, text, length) == 0) return true;
    }
    return false;
}

static void t_no_message_text_is_kept(ctest_t *test) {
    CHECK_EQ_U64(test,
                 reads("{'type':'assistant',$top,'message':{$names,'usage':{$input,$split,$output},"
                       "'content':[{'type':'text','text':'planted words'}]},'cwd':'planted words'}"),
                 USAGE_LINE_ANSWER);
    CHECK(test, reading_holds("session-1"));
    CHECK(test, !reading_holds("planted"));
}

CTEST_SUITE(
    "usage_claude_read", {"an_answer_of_the_main_session", t_an_answer_of_the_main_session},
    {"an_answer_of_a_sub_agent", t_an_answer_of_a_sub_agent},
    {"thinking_that_is_not_reported_stays_unknown", t_thinking_that_is_not_reported_stays_unknown},
    {"thinking_above_the_output_is_odd_and_does_not_wrap", t_thinking_above_the_output_is_odd_and_does_not_wrap},
    {"writes_without_a_split_count_as_five_minutes", t_writes_without_a_split_count_as_five_minutes},
    {"half_a_split_is_not_filled_up", t_half_a_split_is_not_filled_up},
    {"another_speed_or_tier_joins_the_model", t_another_speed_or_tier_joins_the_model},
    {"a_model_that_does_not_fit_with_its_speed_is_odd", t_a_model_that_does_not_fit_with_its_speed_is_odd},
    {"a_refused_call_is_a_limit_of_unknown_share", t_a_refused_call_is_a_limit_of_unknown_share},
    {"a_reset_in_seconds_becomes_milliseconds", t_a_reset_in_seconds_becomes_milliseconds},
    {"a_refused_call_without_its_limit_gives_nothing", t_a_refused_call_without_its_limit_gives_nothing},
    {"usage_inside_iterations_and_tool_input_is_not_read", t_usage_inside_iterations_and_tool_input_is_not_read},
    {"a_user_line_with_sums_of_a_sub_agent_gives_nothing", t_a_user_line_with_sums_of_a_sub_agent_gives_nothing},
    {"the_order_of_keys_does_not_matter", t_the_order_of_keys_does_not_matter},
    {"a_line_without_id_time_or_model_is_odd", t_a_line_without_id_time_or_model_is_odd},
    {"a_number_that_is_no_count_is_unknown_and_odd", t_a_number_that_is_no_count_is_unknown_and_odd},
    {"a_line_cut_anywhere_gives_no_answer", t_a_line_cut_anywhere_gives_no_answer},
    {"no_message_text_is_kept", t_no_message_text_is_kept})
