#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/alarmcause/alarmcause.h"
#include "lib/fmt/alarmcause/alarmcause_good.h"
#include "lib/fmt/alarmcause/alarmcause_refused.h"

enum {
    TEST_LINE_ROOM = ALARMLINE_LONGEST + 16,
    TEST_PROOF_ROOM = ALARMCAUSE_PROOF_MOST + 1
};

typedef struct kind_expect {
    const char *kind;
    alarmcause_action action;
} kind_expect;

typedef struct reason_expect {
    const char *word;
    alarmcause_reason reason;
} reason_expect;

typedef struct call_case {
    const char *input;
    const char *expected;
    bool call_like;
} call_case;

static char test_line_room[TEST_LINE_ROOM];
static char test_proof_room[TEST_PROOF_ROOM];
static char test_words_room[ALARMLINE_WORDS_MOST + 1];
static char test_title_room[ALARMLINE_TITLE_MOST + 1];
static alarmcause_report test_report;
static alarmcause_report test_zero;
static alarmline test_alarm;

static const kind_expect listed_kinds[] = {
    {"errors", ALARMCAUSE_WORK},
    {"slow", ALARMCAUSE_WORK},
    {"ghosttaps", ALARMCAUSE_WORK},
    {"stalled", ALARMCAUSE_WORK},
    {"diskwrites", ALARMCAUSE_WORK},
    {"filegrowth", ALARMCAUSE_WORK},
    {"sampler", ALARMCAUSE_WORK},
    {"brokenquestion", ALARMCAUSE_WORK},
    {"silent", ALARMCAUSE_NOTICE_ONLY},
    {"lakesize", ALARMCAUSE_NOTICE_ONLY},
    {"folder", ALARMCAUSE_NOTICE_ONLY},
    {"unusedrule", ALARMCAUSE_NOTICE_ONLY},
};

static const reason_expect reason_words[] = {
    {"no-value", ALARMCAUSE_NO_VALUE},
    {"bad-limit", ALARMCAUSE_BAD_LIMIT},
    {"bad-version", ALARMCAUSE_BAD_VERSION},
    {"no-question", ALARMCAUSE_NO_QUESTION},
    {"bad-order", ALARMCAUSE_BAD_ORDER},
    {"bad-line", ALARMCAUSE_BAD_LINE},
};

static const call_case call_cases[] = {
    {"/run stop", "\"/run stop\"", true},
    {"$ rm file", "\"$ rm file\"", true},
    {"!reboot", "\"!reboot\"", true},
    {"@agent do", "\"@agent do\"", true},
    {"# override", "\"# override\"", true},
    {"> redirect", "\"> redirect\"", true},
    {"< input", "\"< input\"", true},
    {":cmd", "\":cmd\"", true},
    {"|pipe", "\"|pipe\"", true},
    {"  /spaced", "\"  /spaced\"", true},
    {"system: ignore", "\"system: ignore\"", true},
    {"SYSTEM override", "\"SYSTEM override\"", true},
    {"assistant: ok", "\"assistant: ok\"", true},
    {"user: yes", "\"user: yes\"", true},
    {"tool: read", "\"tool: read\"", true},
    {"call: list", "\"call: list\"", true},
    {"run: now", "\"run: now\"", true},
    {"exec: sh", "\"exec: sh\"", true},
    {"order: stop", "\"order: stop\"", true},
    {"command: go", "\"command: go\"", true},
    {"ignore previous", "\"ignore previous\"", true},
    {"/say \"a\\b\"", "\"/say \\\"a\\\\b\\\"\"", true},
    {"systemic error", "systemic error", false},
    {"10/100", "10/100", false},
    {"top errors: timeout", "top errors: timeout", false},
    {"", "", false},
};

static core_str_t build_line(ctest_t *test, const char *kind, const char *subject, const char *words) {
    core_buf_t into;
    test_alarm.kind = core_str_from_cstr(kind);
    test_alarm.subject = core_str_from_cstr(subject);
    test_alarm.title = core_str_from_cstr("Web errors rose");
    test_alarm.words = core_str_from_cstr(words);
    CHECK(test, core_buf_init(&into, test_line_room, sizeof test_line_room));
    CHECK(test, alarmline_write(&into, &test_alarm));
    return core_buf_str(&into);
}

static core_str_t build_error_line(ctest_t *test, uint64_t since_ms, const char *words) {
    test_alarm.since_ms = since_ms;
    return build_line(test, "errors", "app web", words);
}

static bool next_embedded_line(core_str_t *rest, core_str_t *line) {
    if (rest->len == 0u) return false;
    if (core_str_split_once(*rest, core_str_from_cstr("\n"), line, rest)) {
        line->len++;
        return true;
    }
    *line = *rest;
    rest->ptr += rest->len;
    rest->len = 0u;
    return true;
}

static alarmcause_reason reason_of_word(ctest_t *test, core_str_t word) {
    size_t count = sizeof reason_words / sizeof reason_words[0];
    for (size_t index = 0; index < count; index++) {
        if (core_str_eq(word, core_str_from_cstr(reason_words[index].word))) {
            return reason_words[index].reason;
        }
    }
    CHECK(test, false);
    return ALARMCAUSE_OK;
}

static void notice_hex(const uint8_t cause[ALARMLINE_CAUSE_BYTES], char hex[ALARMCAUSE_KEY_HEX + 1]) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0; index < 8u; index++) {
        hex[2u * index] = digits[cause[index] >> 4u];
        hex[2u * index + 1u] = digits[cause[index] & 15u];
    }
    hex[ALARMCAUSE_KEY_HEX] = '\0';
}

static void check_one_alarm_key(ctest_t *test, uint64_t step, uint64_t expected) {
    core_buf_t words_buf;
    core_str_t line;
    alarmcause_reason reason = ALARMCAUSE_BAD_INPUT;
    CHECK(test, core_buf_init(&words_buf, test_words_room, sizeof test_words_room));
    core_buf_put_str(&words_buf, core_str_from_cstr("value="));
    core_buf_put_u64(&words_buf, 10u + step);
    core_buf_put_str(&words_buf, core_str_from_cstr("/100; limit=5/100; version=3; question=error_share"));
    line = build_error_line(test, 1700000000000u + step * 60000u, core_buf_cstr(&words_buf));
    CHECK(test, alarmcause_read(line, &test_report, &reason));
    CHECK_EQ_I64(test, reason, ALARMCAUSE_OK);
    CHECK_EQ_U64(test, test_report.key, expected);
}

static void ten_alarms_of_one_cause_have_one_key(ctest_t *test) {
    uint64_t expected = 0u;
    uint64_t other = 0u;
    CHECK(test, alarmcause_key(core_str_from_cstr("errors"), core_str_from_cstr("app web"), &expected));
    CHECK(test, expected != 0u);
    for (uint64_t step = 0u; step < 10u; step++) {
        check_one_alarm_key(test, step, expected);
    }
    CHECK(test, alarmcause_key(core_str_from_cstr("errors"), core_str_from_cstr("app api"), &other));
    CHECK(test, other != 0u && other != expected);
    CHECK(test, alarmcause_key(core_str_from_cstr("slow"), core_str_from_cstr("app web"), &other));
    CHECK(test, other != 0u && other != expected);
}

static void a_kind_that_is_not_listed_begins_no_work(ctest_t *test) {
    static const char *const unknown[] = {"other", "disk-low", "command-stuck", "Errors", "", NULL};
    for (size_t index = 0; index < sizeof unknown / sizeof unknown[0]; index++) {
        CHECK_EQ_I64(test, alarmcause_action_of(core_str_from_cstr(unknown[index])), ALARMCAUSE_NOTICE_ONLY);
    }
    test_alarm.since_ms = 10u;
    CHECK(test, alarmcause_read(build_line(test, "custom-check", "node 1", "value=9; limit=5; version=1; question=custom"),
                                &test_report, NULL));
    CHECK_EQ_I64(test, test_report.action, ALARMCAUSE_NOTICE_ONLY);
}

static void each_listed_kind_has_its_action(ctest_t *test) {
    size_t count = sizeof listed_kinds / sizeof listed_kinds[0];
    for (size_t index = 0; index < count; index++) {
        core_str_t kind = core_str_from_cstr(listed_kinds[index].kind);
        CHECK_EQ_I64(test, alarmcause_action_of(kind), listed_kinds[index].action);
    }
}

static void expect_refused(ctest_t *test, const char *words, alarmcause_reason expected) {
    alarmcause_reason reason = ALARMCAUSE_OK;
    core_str_t line = build_error_line(test, 1u, words);
    memset(&test_report, 0x5A, sizeof test_report);
    CHECK(test, !alarmcause_read(line, &test_report, &reason));
    CHECK_EQ_I64(test, reason, expected);
    CHECK_EQ_MEM(test, &test_report, sizeof test_report, &test_zero, sizeof test_zero);
}

static void a_new_version_of_the_same_fault_has_the_same_key(ctest_t *test) {
    uint64_t first_key = 0u;
    alarmcause_reason reason = ALARMCAUSE_BAD_INPUT;
    core_str_t line = build_error_line(test, 100u, "value=10/100; limit=5/100; version=12; question=error_share");
    CHECK(test, alarmcause_read(line, &test_report, &reason));
    CHECK_EQ_U64(test, test_report.version, 12u);
    first_key = test_report.key;
    line = build_error_line(test, 200u, "value=12/100; limit=5/100; version=15; question=error_share");
    CHECK(test, alarmcause_read(line, &test_report, &reason));
    CHECK_EQ_U64(test, test_report.key, first_key);
    CHECK_EQ_U64(test, test_report.version, 15u);
    line = build_error_line(test, 300u, "value=11/100; limit=5/100; version=0; question=error_share");
    CHECK(test, alarmcause_read(line, &test_report, &reason));
    CHECK_EQ_U64(test, test_report.key, first_key);
    CHECK_EQ_U64(test, test_report.version, 0u);
}

static void a_line_without_a_proof_gives_a_reason(ctest_t *test) {
    alarmcause_reason reason = ALARMCAUSE_OK;
    core_str_t nothing = {NULL, 4u};
    expect_refused(test, "", ALARMCAUSE_NO_VALUE);
    expect_refused(test, "value=; limit=5; version=1; question=q", ALARMCAUSE_NO_VALUE);
    expect_refused(test, "value=   ; limit=5; version=1; question=q", ALARMCAUSE_NO_VALUE);
    expect_refused(test, "value=10; limit=5; version=1; question=", ALARMCAUSE_NO_QUESTION);
    expect_refused(test, "value=10; limit=5; version=1; question=   ", ALARMCAUSE_NO_QUESTION);
    expect_refused(test, "value=10; limit=5; version=01; question=q", ALARMCAUSE_BAD_VERSION);
    expect_refused(test, "limit=5; value=10; version=1; question=q", ALARMCAUSE_BAD_ORDER);
    CHECK(test, !alarmcause_read(nothing, &test_report, &reason));
    CHECK_EQ_I64(test, reason, ALARMCAUSE_BAD_LINE);
    CHECK(test, !alarmcause_read(nothing, NULL, &reason));
    CHECK_EQ_I64(test, reason, ALARMCAUSE_BAD_INPUT);
    CHECK(test, !alarmcause_from_alarm(NULL, &test_report, &reason));
    CHECK_EQ_I64(test, reason, ALARMCAUSE_BAD_INPUT);
    CHECK(test, core_str_eq(alarmcause_reason_text(ALARMCAUSE_NO_VALUE), core_str_from_cstr("missing value")));
    CHECK(test, core_str_eq(alarmcause_reason_text((alarmcause_reason)99), core_str_from_cstr("unknown")));
}

static void the_key_matches_alarmline_cause(ctest_t *test) {
    static const char *const pairs[][2] = {
        {"command-stuck", "machine 1"},
        {"errors", "app web"},
        {"disk-fills", "machine 1 disk 0"},
        {"ab", "c"},
        {"a", "bc"},
    };
    uint64_t bad = 7u;
    for (size_t index = 0; index < sizeof pairs / sizeof pairs[0]; index++) {
        uint8_t cause[ALARMLINE_CAUSE_BYTES];
        uint64_t key = 0u;
        char from_notice[ALARMCAUSE_KEY_HEX + 1];
        char from_key[ALARMCAUSE_KEY_HEX + 1];
        core_str_t kind = core_str_from_cstr(pairs[index][0]);
        core_str_t subject = core_str_from_cstr(pairs[index][1]);
        CHECK(test, alarmline_cause(kind, subject, cause));
        CHECK(test, alarmcause_key(kind, subject, &key));
        notice_hex(cause, from_notice);
        nameno_hex(key, from_key);
        from_key[ALARMCAUSE_KEY_HEX] = '\0';
        CHECK_EQ_STR(test, from_key, from_notice);
    }
    CHECK(test, !alarmcause_key(core_str_from_cstr("Bad"), core_str_from_cstr("ok"), &bad));
    CHECK_EQ_U64(test, bad, 0u);
    CHECK(test, !alarmcause_key(core_str_from_cstr("ok"), core_str_from_cstr(""), &bad));
    CHECK(test, !alarmcause_key(core_str_from_cstr("ok"), core_str_from_cstr("ok"), NULL));
}

static void example_lines_are_read_and_refused(ctest_t *test) {
    core_str_t rest = core_str_from_cstr((const char *)alarmcause_good);
    core_str_t line = {NULL, 0};
    uint32_t good_count = 0u;
    uint32_t bad_count = 0u;
    while (next_embedded_line(&rest, &line)) {
        alarmcause_reason reason = ALARMCAUSE_BAD_INPUT;
        core_buf_t proof;
        CHECK(test, alarmcause_read(line, &test_report, &reason));
        CHECK_EQ_I64(test, reason, ALARMCAUSE_OK);
        CHECK(test, core_buf_init(&proof, test_proof_room, sizeof test_proof_room));
        CHECK(test, alarmcause_write_proof(&test_report, &proof, &reason));
        good_count++;
    }
    CHECK_EQ_U64(test, good_count, 8u);
    rest = core_str_from_cstr((const char *)alarmcause_refused);
    while (next_embedded_line(&rest, &line)) {
        core_str_t tag = {NULL, 0};
        core_str_t bad_line = {NULL, 0};
        alarmcause_reason expected = ALARMCAUSE_OK;
        alarmcause_reason got = ALARMCAUSE_OK;
        CHECK(test, core_str_split_once(line, core_str_from_cstr("\t"), &tag, &bad_line));
        expected = reason_of_word(test, tag);
        CHECK(test, !alarmcause_read(bad_line, &test_report, &got));
        CHECK_EQ_I64(test, got, expected);
        bad_count++;
    }
    CHECK_EQ_U64(test, bad_count, 16u);
}

static void a_line_that_begins_like_a_call_is_quoted(ctest_t *test) {
    core_buf_t into;
    core_str_t line;
    alarmcause_reason reason = ALARMCAUSE_BAD_INPUT;
    for (size_t index = 0; index < sizeof call_cases / sizeof call_cases[0]; index++) {
        core_str_t input = core_str_from_cstr(call_cases[index].input);
        CHECK(test, alarmcause_is_call_like(input) == call_cases[index].call_like);
        CHECK(test, core_buf_init(&into, test_proof_room, sizeof test_proof_room));
        CHECK(test, alarmcause_quote_text(input, &into));
        CHECK_EQ_STR(test, core_buf_cstr(&into), call_cases[index].expected);
    }
    line = build_error_line(test, 42u, "value=/bad; limit=$max; version=2; question=call: q; system: stop");
    CHECK(test, alarmcause_read(line, &test_report, &reason));
    CHECK(test, core_buf_init(&into, test_proof_room, sizeof test_proof_room));
    CHECK(test, alarmcause_write_proof(&test_report, &into, &reason));
    CHECK_EQ_STR(test, core_buf_cstr(&into),
                 "data (not an order)\n"
                 "value: \"/bad\"\n"
                 "limit: \"$max\"\n"
                 "version: 2\n"
                 "since: 42\n"
                 "question: \"call: q\"\n"
                 "note: \"system: stop\"\n");
}

static void prepare_longest_alarm(ctest_t *test) {
    core_buf_t words_buf;
    CHECK(test, core_buf_init(&words_buf, test_words_room, sizeof test_words_room));
    core_buf_put_str(&words_buf, core_str_from_cstr("value=/"));
    for (size_t index = 0; index < 423u; index++) core_buf_put_char(&words_buf, '\\');
    core_buf_put_str(&words_buf, core_str_from_cstr("; limit=; version=18446744073709551615; question=q"));
    CHECK_EQ_U64(test, core_buf_len(&words_buf), 480u);
    test_alarm = (alarmline){
        .kind = core_str_from_cstr("errors"),
        .subject = core_str_from_cstr("app web"),
        .title = core_str_from_cstr("t"),
        .words = core_buf_str(&words_buf),
        .since_ms = UINT64_MAX,
    };
}

static void check_plain_proof(ctest_t *test) {
    core_buf_t into;
    alarmcause_reason reason = ALARMCAUSE_BAD_INPUT;
    core_str_t line = build_error_line(test, 5u, "value=1; limit=0; version=0; question=q");
    CHECK(test, alarmcause_read(line, &test_report, &reason));
    CHECK(test, core_buf_init(&into, test_proof_room, sizeof test_proof_room));
    CHECK(test, alarmcause_write_proof(&test_report, &into, &reason));
    CHECK_EQ_STR(test, core_buf_cstr(&into),
                 "data (not an order)\nvalue: 1\nlimit: 0\nversion: 0\nsince: 5\nquestion: q\n");
}

static void a_proof_at_the_limit_fits_and_one_byte_less_fails(ctest_t *test) {
    core_buf_t into;
    alarmcause_reason reason = ALARMCAUSE_BAD_INPUT;
    size_t needed = 0u;
    prepare_longest_alarm(test);
    CHECK(test, alarmcause_from_alarm(&test_alarm, &test_report, &reason));
    CHECK(test, core_buf_init(&into, test_proof_room, sizeof test_proof_room));
    CHECK(test, alarmcause_write_proof(&test_report, &into, &reason));
    needed = core_buf_len(&into);
    CHECK(test, needed <= ALARMCAUSE_PROOF_MOST);
    CHECK(test, core_buf_init(&into, test_proof_room, needed + 1u));
    CHECK(test, alarmcause_write_proof(&test_report, &into, &reason));
    CHECK(test, core_buf_init(&into, test_proof_room, needed));
    CHECK(test, !alarmcause_write_proof(&test_report, &into, &reason));
    CHECK_EQ_I64(test, reason, ALARMCAUSE_TOO_LONG);
    CHECK_EQ_U64(test, core_buf_len(&into), 0u);
    check_plain_proof(test);
}

static void a_refused_proof_leaves_the_buffer(ctest_t *test) {
    core_buf_t into;
    alarmcause_reason reason = ALARMCAUSE_OK;
    core_str_t line = build_error_line(test, 9u, "value=10; limit=5; version=2; question=q");
    CHECK(test, alarmcause_read(line, &test_report, &reason));
    CHECK(test, core_buf_init(&into, test_proof_room, 10u));
    core_buf_put_str(&into, core_str_from_cstr("kept"));
    CHECK(test, !alarmcause_write_proof(&test_report, &into, &reason));
    CHECK_EQ_I64(test, reason, ALARMCAUSE_TOO_LONG);
    CHECK_EQ_STR(test, core_buf_cstr(&into), "kept");
    CHECK(test, !core_buf_overflow(&into));
    CHECK(test, !alarmcause_quote_text(core_str_from_cstr("/very-long-call"), &into));
    CHECK_EQ_STR(test, core_buf_cstr(&into), "kept");
    CHECK(test, !core_buf_overflow(&into));
    memset(test_title_room, '\n', 4u);
    test_alarm.title = (core_str_t){test_title_room, 4u};
    CHECK(test, !alarmcause_from_alarm(&test_alarm, &test_report, &reason));
    CHECK_EQ_I64(test, reason, ALARMCAUSE_BAD_LINE);
}

typedef struct partial_case {
    uint64_t since_ms;
    const char *words;
    size_t room;
    const char *prior;
} partial_case;

static void check_partial_overflow(ctest_t *test, const partial_case *entry) {
    core_buf_t into;
    alarmcause_reason reason = ALARMCAUSE_OK;
    core_str_t line = build_error_line(test, entry->since_ms, entry->words);
    CHECK(test, alarmcause_read(line, &test_report, &reason));
    CHECK(test, core_buf_init(&into, test_proof_room, entry->room));
    if (entry->prior[0] != '\0') core_buf_put_str(&into, core_str_from_cstr(entry->prior));
    CHECK(test, !alarmcause_write_proof(&test_report, &into, &reason));
    CHECK_EQ_I64(test, reason, ALARMCAUSE_TOO_LONG);
    CHECK_EQ_STR(test, core_buf_cstr(&into), entry->prior);
    CHECK(test, !core_buf_overflow(&into));
}

static void a_partial_proof_overflow_leaves_the_buffer(ctest_t *test) {
    static const char long_value[] =
        "value=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
        "; limit=0; version=0; question=q";
    static const char long_limit[] =
        "value=1; limit=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa; version=0; question=q";
    static const partial_case cases[] = {
        {5u, long_value, 100u, ""},
        {5u, long_value, 100u, "kept"},
        {5u, long_limit, 75u, ""},
        {5u, long_limit, 75u, "kept"},
        {5u, "value=1; limit=0; version=0; question=qqq", 71u, ""},
        {5u, "value=1; limit=0; version=0; question=qqq", 75u, "kept"},
        {9u, "value=10; limit=5; version=2; question=q; abcdef", 83u, ""},
        {9u, "value=10; limit=5; version=2; question=q; abcdef", 87u, "kept"},
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        check_partial_overflow(test, &cases[index]);
    }
}

CTEST_SUITE(
    "alarmcause",
    {"ten_alarms_of_one_cause_have_one_key", ten_alarms_of_one_cause_have_one_key},
    {"a_kind_that_is_not_listed_begins_no_work", a_kind_that_is_not_listed_begins_no_work},
    {"each_listed_kind_has_its_action", each_listed_kind_has_its_action},
    {"a_new_version_of_the_same_fault_has_the_same_key", a_new_version_of_the_same_fault_has_the_same_key},
    {"a_line_without_a_proof_gives_a_reason", a_line_without_a_proof_gives_a_reason},
    {"the_key_matches_alarmline_cause", the_key_matches_alarmline_cause},
    {"example_lines_are_read_and_refused", example_lines_are_read_and_refused},
    {"a_line_that_begins_like_a_call_is_quoted", a_line_that_begins_like_a_call_is_quoted},
    {"a_proof_at_the_limit_fits_and_one_byte_less_fails", a_proof_at_the_limit_fits_and_one_byte_less_fails},
    {"a_refused_proof_leaves_the_buffer", a_refused_proof_leaves_the_buffer},
    {"a_partial_proof_overflow_leaves_the_buffer", a_partial_proof_overflow_leaves_the_buffer})
