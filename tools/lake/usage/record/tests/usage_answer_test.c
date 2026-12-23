#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/record/usage_record.h"

static const char full_line[] = "msg_1\tclaude\t1700000000000\trecord\tlamp\tsession-1\tagent-1\treader\tmodel-a\t1\t2\t3\t4\t5\t6";
static const char bare_line[] = "conversation-1#7\tagy\t0\tfile\t\t\t\t\t\t0\t\t\t\t18446744073709551615\t";

static usage_answer given;
static usage_answer found;
static char written[USAGE_ANSWER_LINE_BYTES + 1];

static bool reads(const char *text) {
    return usage_answer_read(&found, core_str_from_cstr(text));
}

static bool writes(const usage_answer *answer) {
    core_buf_t line;
    return core_buf_init(&line, written, sizeof written) && usage_answer_write(answer, &line);
}

static bool answer_is_empty(void) {
    static const usage_answer empty;
    return memcmp(&found, &empty, sizeof empty) == 0;
}

static void fill_texts(usage_answer *answer) {
    memset(answer, 0, sizeof *answer);
    memcpy(answer->answer_id, "msg_1", 6);
    memcpy(answer->account, "lamp", 5);
    memcpy(answer->session, "session-1", 10);
    memcpy(answer->agent, "agent-1", 8);
    memcpy(answer->agent_type, "reader", 7);
    memcpy(answer->model, "model-a", 8);
}

static void fill(usage_answer *answer) {
    uint32_t kind;
    fill_texts(answer);
    answer->harness = USAGE_CLAUDE;
    answer->time_from = USAGE_TIME_OF_RECORD;
    answer->time_ms = 1700000000000;
    answer->known = (1u << USAGE_KINDS) - 1u;
    for (kind = 0; kind < USAGE_KINDS; kind++) answer->tokens[kind] = kind + 1u;
}

static void t_a_full_answer_comes_back_equal(ctest_t *test) {
    fill(&given);
    CHECK(test, writes(&given));
    CHECK_EQ_STR(test, written, full_line);
    CHECK(test, reads(written));
    CHECK(test, memcmp(&given, &found, sizeof given) == 0);
}

static void t_an_unknown_kind_stays_unknown(ctest_t *test) {
    CHECK(test, reads(bare_line));
    CHECK_EQ_U64(test, found.known, (1u << USAGE_FRESH) | (1u << USAGE_OUT_TEXT));
    CHECK_EQ_U64(test, found.tokens[USAGE_FRESH], 0);
    CHECK_EQ_U64(test, found.tokens[USAGE_OUT_TEXT], UINT64_MAX);
    CHECK_EQ_U64(test, found.harness, USAGE_AGY);
    CHECK_EQ_U64(test, found.time_from, USAGE_TIME_OF_FILE);
    CHECK(test, writes(&found));
    CHECK_EQ_STR(test, written, bare_line);
}

static void t_every_mask_of_known_kinds_comes_back(ctest_t *test) {
    uint32_t mask;
    uint32_t kind;
    for (mask = 0; mask < (1u << USAGE_KINDS); mask++) {
        fill(&given);
        given.known = (uint8_t)mask;
        for (kind = 0; kind < USAGE_KINDS; kind++) {
            if ((mask & (1u << kind)) == 0) given.tokens[kind] = 0;
        }
        CHECK(test, writes(&given) && reads(written));
        CHECK(test, memcmp(&given, &found, sizeof given) == 0);
    }
}

static char *text_of(usage_answer *answer, uint32_t field, size_t *most) {
    char *const texts[] = {answer->answer_id, answer->session, answer->agent, answer->agent_type, answer->model, answer->account};
    *most = field == 5 ? USAGE_ACCOUNT_BYTES : USAGE_TEXT_BYTES;
    return texts[field];
}

static void t_a_bad_byte_is_refused_in_each_text(ctest_t *test) {
    static const char bad[] = {'\t', '\n', '\r', '\x01', '\x1f', '\x7f', '\x80', '\xff'};
    uint32_t field;
    uint32_t index;
    size_t most;
    for (field = 0; field < 6; field++) {
        for (index = 0; index < sizeof bad; index++) {
            fill(&given);
            text_of(&given, field, &most)[1] = bad[index];
            CHECK(test, !writes(&given));
            CHECK_EQ_STR(test, written, "");
        }
        fill(&given);
        text_of(&given, field, &most)[1] = '~';
        text_of(&given, field, &most)[2] = ' ';
        CHECK(test, writes(&given) && reads(written));
        CHECK(test, memcmp(&given, &found, sizeof given) == 0);
    }
}

static bool reads_with(uint32_t column, const char *value, size_t length) {
    static char text[1024];
    static const char *const values[] = {"i", "claude", "1", "record", "a", "s", "g", "t", "m", "1", "2", "3", "4", "5", "6"};
    core_buf_t line;
    uint32_t index;
    bool begun = core_buf_init(&line, text, sizeof text);
    for (index = 0; index < 15; index++) {
        if (index > 0) core_buf_put_char(&line, '\t');
        if (index == column) core_buf_put(&line, value, length);
        if (index != column) core_buf_put_str(&line, core_str_from_cstr(values[index]));
    }
    return begun && !core_buf_overflow(&line) && usage_answer_read(&found, core_buf_str(&line));
}

static void t_the_reader_refuses_a_bad_byte_in_each_text(ctest_t *test) {
    static const uint32_t columns[] = {0, 4, 5, 6, 7, 8};
    static const char bad[] = {'\t', '\n', '\r', '\0', '\x1f', '\x7f', '\x80', '\xff'};
    char text[3] = "a~";
    uint32_t place;
    uint32_t index;
    for (place = 0; place < 6; place++) {
        CHECK(test, reads_with(columns[place], text, 2));
        for (index = 0; index < sizeof bad; index++) {
            text[1] = bad[index];
            CHECK(test, !reads_with(columns[place], text, 2));
            CHECK(test, answer_is_empty());
        }
        text[1] = '~';
    }
}

static void t_a_text_one_byte_too_long_is_refused(ctest_t *test) {
    static const uint32_t columns[] = {0, 5, 6, 7, 8, 4};
    char longest[USAGE_TEXT_BYTES + 2];
    uint32_t field;
    size_t most = 0;
    memset(longest, 'x', sizeof longest);
    for (field = 0; field < 6; field++) {
        fill(&given);
        memset(text_of(&given, field, &most), 'x', most);
        text_of(&given, field, &most)[most] = '\0';
        CHECK(test, writes(&given));
        text_of(&given, field, &most)[most] = 'x';
        CHECK(test, !writes(&given));
        CHECK(test, reads_with(columns[field], longest, most));
        CHECK(test, !reads_with(columns[field], longest, most + 1));
    }
}

static bool refuses_number(uint32_t column) {
    static const char *const refused[] = {"-1", "+1", "01", "00", " 1", "1 ", "1.0", "1e3", "0x1", "18446744073709551616", "99999999999999999999"};
    uint32_t index;
    for (index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        if (reads_with(column, refused[index], strlen(refused[index]))) return false;
    }
    return true;
}

static void t_numbers_are_plain_decimals_of_64_bits(ctest_t *test) {
    uint32_t column;
    CHECK(test, refuses_number(2));
    for (column = 9; column < 15; column++) {
        CHECK(test, refuses_number(column));
        CHECK(test, reads_with(column, "18446744073709551615", 20));
        CHECK_EQ_U64(test, found.tokens[column - 9], UINT64_MAX);
        CHECK(test, reads_with(column, "0", 1));
    }
    CHECK(test, reads_with(2, "9223372036854775807", 19));
    CHECK_EQ_I64(test, found.time_ms, INT64_MAX);
    CHECK(test, !reads_with(2, "9223372036854775808", 19));
}

static void t_an_answer_needs_id_harness_and_time(ctest_t *test) {
    CHECK(test, !reads_with(0, "", 0));
    CHECK(test, !reads_with(1, "", 0));
    CHECK(test, !reads_with(1, "Claude", 6));
    CHECK(test, !reads_with(2, "", 0));
    CHECK(test, !reads_with(3, "", 0));
    CHECK(test, !reads_with(3, "clock", 5));
    CHECK(test, reads_with(1, "opencode", 8));
    CHECK_EQ_U64(test, found.harness, USAGE_OPENCODE);
}

static void t_a_line_has_fifteen_fields(ctest_t *test) {
    CHECK(test, reads(full_line));
    CHECK(test, !reads(""));
    CHECK(test, !reads("msg_1\tclaude\t1\trecord\ta\ts\tg\tt\tm\t1\t2\t3\t4\t5"));
    CHECK(test, answer_is_empty());
    CHECK(test, !reads("msg_1\tclaude\t1\trecord\ta\ts\tg\tt\tm\t1\t2\t3\t4\t5\t6\t"));
    CHECK(test, !reads("msg_1\tclaude\t1\trecord\ta\ts\tg\tt\tm\t1\t2\t3\t4\t5\t6\n"));
    CHECK(test, !usage_answer_read(NULL, core_str_from_cstr(full_line)));
}

static void t_the_writer_refuses_what_cannot_be_read(ctest_t *test) {
    fill(&given);
    given.answer_id[0] = '\0';
    CHECK(test, !writes(&given));
    fill(&given);
    given.time_ms = -1;
    CHECK(test, !writes(&given));
    fill(&given);
    given.harness = 0;
    CHECK(test, !writes(&given));
    given.harness = USAGE_OPENCODE + 1;
    CHECK(test, !writes(&given));
    fill(&given);
    given.time_from = 0;
    CHECK(test, !writes(&given));
    given.time_from = USAGE_TIME_OF_FILE + 1;
    CHECK(test, !writes(&given));
    fill(&given);
    given.known = 1u << USAGE_KINDS;
    CHECK(test, !writes(&given));
    CHECK(test, !writes(NULL));
    fill(&given);
    CHECK(test, !usage_answer_write(&given, NULL));
}

static void fill_longest(usage_answer *answer) {
    uint32_t field;
    uint32_t kind;
    size_t most = 0;
    fill(answer);
    for (field = 0; field < 6; field++) {
        memset(text_of(answer, field, &most), 'x', most);
        text_of(answer, field, &most)[most] = '\0';
    }
    for (kind = 0; kind < USAGE_KINDS; kind++) answer->tokens[kind] = UINT64_MAX;
    answer->harness = USAGE_OPENCODE;
    answer->time_ms = INT64_MAX;
}

static void t_the_longest_line_fits_exactly(ctest_t *test) {
    core_buf_t line;
    fill_longest(&given);
    CHECK(test, writes(&given));
    CHECK_EQ_U64(test, strlen(written), USAGE_ANSWER_LINE_BYTES);
    CHECK(test, reads(written) && memcmp(&given, &found, sizeof given) == 0);
    CHECK(test, core_buf_init(&line, written, sizeof written - 1));
    CHECK(test, !usage_answer_write(&given, &line));
    CHECK_EQ_U64(test, core_buf_len(&line), 0);
}

CTEST_SUITE("usage_answer", {"a_full_answer_comes_back_equal", t_a_full_answer_comes_back_equal},
            {"an_unknown_kind_stays_unknown", t_an_unknown_kind_stays_unknown},
            {"every_mask_of_known_kinds_comes_back", t_every_mask_of_known_kinds_comes_back},
            {"a_bad_byte_is_refused_in_each_text", t_a_bad_byte_is_refused_in_each_text},
            {"the_reader_refuses_a_bad_byte_in_each_text", t_the_reader_refuses_a_bad_byte_in_each_text},
            {"a_text_one_byte_too_long_is_refused", t_a_text_one_byte_too_long_is_refused},
            {"numbers_are_plain_decimals_of_64_bits", t_numbers_are_plain_decimals_of_64_bits},
            {"an_answer_needs_id_harness_and_time", t_an_answer_needs_id_harness_and_time},
            {"a_line_has_fifteen_fields", t_a_line_has_fifteen_fields},
            {"the_writer_refuses_what_cannot_be_read", t_the_writer_refuses_what_cannot_be_read},
            {"the_longest_line_fits_exactly", t_the_longest_line_fits_exactly})
