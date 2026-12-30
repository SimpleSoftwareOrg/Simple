#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "tools/landaudit/tests/landaudit_kit.h"

static landaudit_state g_state;
static char g_text_buf[1048576];
static char g_commit_hex[LANDAUDIT_HEX_ID + 1];
static char g_tree_hex[LANDAUDIT_HEX_ID + 1];
static char g_question_hex[LANDAUDIT_HEX_QUESTION + 1];

static void setup_hex(void) {
    landaudit_kit_fill_hex(g_commit_hex, 'a', 1u);
    landaudit_kit_fill_hex(g_tree_hex, 'b', 2u);
    landaudit_kit_fill_question(g_question_hex, 3u);
}

static void check_date(ctest_t *test, uint64_t seconds, const char *want) {
    uint64_t day_index = seconds / LANDAUDIT_SECONDS_IN_DAY;
    char text[LANDAUDIT_DATE_BYTES + 1];
    CHECK(test, landaudit_format_day(day_index, text));
    CHECK_EQ_MEM(test, text, strlen(text), want, strlen(want));
}

static void t_utc_days_cross_month_leap_and_year(ctest_t *test) {
    char text[LANDAUDIT_DATE_BYTES + 1];
    check_date(test, 0u, "1970-01-01");
    check_date(test, 1769903999u, "2026-01-31");
    check_date(test, 1769904000u, "2026-02-01");
    check_date(test, 1709078400u, "2024-02-28");
    check_date(test, 1709164800u, "2024-02-29");
    check_date(test, 1709251200u, "2024-03-01");
    check_date(test, 1798761599u, "2026-12-31");
    check_date(test, 1798761600u, "2027-01-01");
    check_date(test, 253402300799ULL, "9999-12-31");
    CHECK(test, !landaudit_format_day(2932897u, text));
}

static void t_parse_valid_commit_with_landing(ctest_t *test) {
    core_buf_t buf;
    landaudit_commit parsed;
    setup_hex();
    CHECK(test, core_buf_init(&buf, g_text_buf, sizeof g_text_buf));
    core_buf_put_str(&buf, core_str_from_cstr("tree "));
    core_buf_put_str(&buf, core_str_from_cstr(g_tree_hex));
    core_buf_put_str(&buf, core_str_from_cstr("\nparent "));
    core_buf_put_str(&buf, core_str_from_cstr(g_commit_hex));
    core_buf_put_str(&buf, core_str_from_cstr("\nauthor Ann <ann@example.invalid> 1769903900 +0200\n"));
    core_buf_put_str(&buf, core_str_from_cstr("committer Ann <ann@example.invalid> 1769903999 +0200\n\n"));
    core_buf_put_str(&buf, core_str_from_cstr("Add item\n\nLanding: 7 1/1\nLanding-change: 4.2\n"));
    core_buf_put_str(&buf, core_str_from_cstr("Landing-question: sha256:"));
    core_buf_put_str(&buf, core_str_from_cstr(g_question_hex));
    core_buf_put_str(&buf, core_str_from_cstr("\nLanding-takes-back: 3\n"));
    landaudit_commit_input input = {core_buf_str(&buf), g_commit_hex, &g_state.scratch_mark};
    CHECK(test, landaudit_parse_commit(&input, &parsed));
    CHECK(test, parsed.has_mark);
    CHECK_EQ_U64(test, parsed.time_s, 1769903999u);
    CHECK_EQ_U64(test, parsed.landing, 7u);
    CHECK_EQ_U64(test, parsed.place, 1u);
    CHECK_EQ_U64(test, parsed.total, 1u);
    CHECK_EQ_U64(test, parsed.takes_back, 3u);
    CHECK_EQ_MEM(test, parsed.tree, LANDAUDIT_HEX_ID, g_tree_hex, LANDAUDIT_HEX_ID);
    CHECK_EQ_MEM(test, parsed.question, LANDAUDIT_HEX_QUESTION, g_question_hex, LANDAUDIT_HEX_QUESTION);
}

static void t_parse_commit_without_landing_keeps_fault(ctest_t *test) {
    core_buf_t buf;
    landaudit_commit parsed;
    setup_hex();
    CHECK(test, core_buf_init(&buf, g_text_buf, sizeof g_text_buf));
    core_buf_put_str(&buf, core_str_from_cstr("tree "));
    core_buf_put_str(&buf, core_str_from_cstr(g_tree_hex));
    core_buf_put_str(&buf, core_str_from_cstr("\ncommitter Ann <ann@example.invalid> 1769904000 +0000\n\n"));
    core_buf_put_str(&buf, core_str_from_cstr("Direct push\n"));
    landaudit_commit_input input = {core_buf_str(&buf), g_commit_hex, &g_state.scratch_mark};
    CHECK(test, landaudit_parse_commit(&input, &parsed));
    CHECK(test, !parsed.has_mark);
    CHECK_EQ_U64(test, parsed.mark_fault, LANDMARK_NO_BLOCK);
    CHECK_EQ_U64(test, parsed.time_s, 1769904000u);
}

static void build_record_line(core_buf_t *buf, uint32_t landing, const char *tail) {
    core_buf_put_u64(buf, landing);
    core_buf_put_char(buf, '\t');
    core_buf_put_str(buf, core_str_from_cstr(g_commit_hex));
    core_buf_put_char(buf, '\t');
    core_buf_put_str(buf, core_str_from_cstr(g_tree_hex));
    core_buf_put_char(buf, '\t');
    core_buf_put_str(buf, core_str_from_cstr(g_question_hex));
    core_buf_put_char(buf, '\t');
    core_buf_put_str(buf, core_str_from_cstr(tail));
}

static void check_record_refusal(ctest_t *test, const char *text, landaudit_fault want_fault, uint32_t want_line) {
    landaudit_reset(&g_state);
    landaudit_refusal res = landaudit_parse_records(&g_state, core_str_from_cstr(text));
    CHECK_EQ_U64(test, res.fault, want_fault);
    CHECK_EQ_U64(test, res.line, want_line);
}

static void check_tail_refusal(ctest_t *test, const char *tail, landaudit_fault want_fault) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, g_text_buf, sizeof g_text_buf));
    build_record_line(&buf, 1u, tail);
    landaudit_reset(&g_state);
    landaudit_refusal res = landaudit_parse_records(&g_state, core_buf_str(&buf));
    CHECK_EQ_U64(test, res.fault, want_fault);
    CHECK_EQ_U64(test, res.line, want_fault == LANDAUDIT_FINE ? 0u : 1u);
}

typedef struct record_fields_spec {
    const char *landing;
    const char *commit;
    const char *tree;
    const char *question;
    const char *tail;
} record_fields_spec;

static void check_record_spec(ctest_t *test, const record_fields_spec *spec, landaudit_fault want_fault) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, g_text_buf, sizeof g_text_buf));
    core_buf_put_str(&buf, core_str_from_cstr(spec->landing));
    core_buf_put_char(&buf, '\t');
    core_buf_put_str(&buf, core_str_from_cstr(spec->commit));
    core_buf_put_char(&buf, '\t');
    core_buf_put_str(&buf, core_str_from_cstr(spec->tree));
    core_buf_put_char(&buf, '\t');
    core_buf_put_str(&buf, core_str_from_cstr(spec->question));
    core_buf_put_char(&buf, '\t');
    core_buf_put_str(&buf, core_str_from_cstr(spec->tail));
    landaudit_reset(&g_state);
    landaudit_refusal res = landaudit_parse_records(&g_state, core_buf_str(&buf));
    CHECK_EQ_U64(test, res.fault, want_fault);
    CHECK_EQ_U64(test, res.line, want_fault == LANDAUDIT_FINE ? 0u : 1u);
}

static void t_records_refuse_malformed_lines(ctest_t *test) {
    setup_hex();
    check_record_refusal(test, "bad", LANDAUDIT_CUT, 1u);
    check_record_refusal(test, "1\t2\t3\n", LANDAUDIT_BAD_FIELDS, 1u);
    check_record_refusal(test, "0\tx\tx\tx\t-\t10\t-\t0\tnone\t-\n", LANDAUDIT_BAD_NUMBER, 1u);
    check_tail_refusal(test, "100\t90\t-\t0\tnone\t-\n", LANDAUDIT_BAD_ORDER);
    check_tail_refusal(test, "100\t120\t90\t0\tnone\t-\n", LANDAUDIT_BAD_ORDER);
    check_tail_refusal(test, "10\t20\t-\t0\tplain\t-\n", LANDAUDIT_BAD_WORD);
    check_tail_refusal(test, "10\t20\t-\t0\trule\t-\n", LANDAUDIT_BAD_WORD);
    check_tail_refusal(test, "10\t20\t-\t1\tnone\t-\n", LANDAUDIT_BAD_WORD);
    check_tail_refusal(test, "10\t20\t-\t1\tbadword\t-\n", LANDAUDIT_BAD_WORD);
    check_tail_refusal(test, "010\t20\t-\t0\tnone\t-\n", LANDAUDIT_BAD_NUMBER);
    check_tail_refusal(test, "10\t20\t-\t4294967296\tplain\t-\n", LANDAUDIT_BAD_NUMBER);
    check_tail_refusal(test, "10\t20\t-\t4294967297\tplain\t-\n", LANDAUDIT_BAD_NUMBER);
    check_tail_refusal(test, "10\t20\t-\t0\tnone\t-\textra\n", LANDAUDIT_BAD_FIELDS);
}

static void t_records_refuse_malformed_ids(ctest_t *test) {
    const char *bad_hex = "zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz";
    const char *bad_question = "zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz";
    const char *valid_tail = "-\t10\t-\t0\tnone\t-\n";
    setup_hex();
    record_fields_spec over_landing = {"4294967296", g_commit_hex, g_tree_hex, g_question_hex, valid_tail};
    record_fields_spec wrap_landing = {"4294967297", g_commit_hex, g_tree_hex, g_question_hex, valid_tail};
    record_fields_spec bad_commit = {"1", bad_hex, g_tree_hex, g_question_hex, valid_tail};
    record_fields_spec bad_tree = {"1", g_commit_hex, bad_hex, g_question_hex, valid_tail};
    record_fields_spec upper = {"1", "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA", g_tree_hex, g_question_hex, valid_tail};
    record_fields_spec bad_q = {"1", g_commit_hex, g_tree_hex, bad_question, valid_tail};
    check_record_spec(test, &over_landing, LANDAUDIT_BAD_NUMBER);
    check_record_spec(test, &wrap_landing, LANDAUDIT_BAD_NUMBER);
    check_record_spec(test, &bad_commit, LANDAUDIT_BAD_ID);
    check_record_spec(test, &upper, LANDAUDIT_BAD_ID);
    check_record_spec(test, &bad_tree, LANDAUDIT_BAD_ID);
    check_record_spec(test, &bad_q, LANDAUDIT_BAD_QUESTION);
}

static void t_records_limit_at_max_and_above(ctest_t *test) {
    core_buf_t buf;
    setup_hex();
    CHECK(test, core_buf_init(&buf, g_text_buf, sizeof g_text_buf));
    for (uint32_t index = 1u; index <= LANDAUDIT_RECORDS_MOST; index++) {
        build_record_line(&buf, index, "100\t200\t300\t0\tnone\t-\n");
    }
    landaudit_reset(&g_state);
    landaudit_refusal ok_res = landaudit_parse_records(&g_state, core_buf_str(&buf));
    CHECK_EQ_U64(test, ok_res.fault, LANDAUDIT_FINE);
    CHECK_EQ_U64(test, g_state.record_count, LANDAUDIT_RECORDS_MOST);
    build_record_line(&buf, LANDAUDIT_RECORDS_MOST + 1u, "100\t200\t300\t0\tnone\t-\n");
    landaudit_reset(&g_state);
    landaudit_refusal over_res = landaudit_parse_records(&g_state, core_buf_str(&buf));
    CHECK_EQ_U64(test, over_res.fault, LANDAUDIT_TOO_MANY);
    CHECK_EQ_U64(test, over_res.line, LANDAUDIT_RECORDS_MOST + 1u);
}

static void t_old_times_parse_and_limit(ctest_t *test) {
    core_buf_t buf;
    landaudit_reset(&g_state);
    landaudit_refusal bad = landaudit_parse_old_times(&g_state, core_str_from_cstr("other\t10\n"));
    CHECK_EQ_U64(test, bad.fault, LANDAUDIT_BAD_WORD);
    CHECK_EQ_U64(test, bad.line, 1u);
    landaudit_reset(&g_state);
    landaudit_refusal cut = landaudit_parse_old_times(&g_state, core_str_from_cstr("offered_to_landed\t10"));
    CHECK_EQ_U64(test, cut.fault, LANDAUDIT_CUT);
    CHECK_EQ_U64(test, cut.line, 1u);
    landaudit_reset(&g_state);
    landaudit_refusal extra = landaudit_parse_old_times(&g_state, core_str_from_cstr("offered_to_landed\t10\textra\n"));
    CHECK_EQ_U64(test, extra.fault, LANDAUDIT_BAD_FIELDS);
    CHECK_EQ_U64(test, extra.line, 1u);
    CHECK(test, core_buf_init(&buf, g_text_buf, sizeof g_text_buf));
    for (uint32_t index = 0u; index < LANDAUDIT_OLD_TIMES_MOST; index++) {
        core_buf_put_str(&buf, core_str_from_cstr("offered_to_landed\t50\n"));
    }
    landaudit_reset(&g_state);
    CHECK_EQ_U64(test, landaudit_parse_old_times(&g_state, core_buf_str(&buf)).fault, LANDAUDIT_FINE);
    core_buf_put_str(&buf, core_str_from_cstr("offered_to_good\t60\n"));
    landaudit_reset(&g_state);
    landaudit_refusal over = landaudit_parse_old_times(&g_state, core_buf_str(&buf));
    CHECK_EQ_U64(test, over.fault, LANDAUDIT_TOO_MANY);
    CHECK_EQ_U64(test, over.line, LANDAUDIT_OLD_TIMES_MOST + 1u);
}

static bool parse_commit_with_time(const char *when_text, landaudit_commit *parsed) {
    core_buf_t buf;
    if (!core_buf_init(&buf, g_text_buf, sizeof g_text_buf)) return false;
    core_buf_put_str(&buf, core_str_from_cstr("tree "));
    core_buf_put_str(&buf, core_str_from_cstr(g_tree_hex));
    core_buf_put_str(&buf, core_str_from_cstr("\ncommitter Ann <ann@example.invalid> "));
    core_buf_put_str(&buf, core_str_from_cstr(when_text));
    core_buf_put_str(&buf, core_str_from_cstr(" +0000\n\nDirect push\n"));
    landaudit_commit_input input = {core_buf_str(&buf), g_commit_hex, &g_state.scratch_mark};
    return landaudit_parse_commit(&input, parsed);
}

static void t_timestamps_refuse_year_10000_and_max(ctest_t *test) {
    landaudit_commit parsed;
    setup_hex();
    check_tail_refusal(test, "-\t253402300799\t-\t0\tnone\t-\n", LANDAUDIT_FINE);
    check_tail_refusal(test, "-\t253402300800\t-\t0\tnone\t-\n", LANDAUDIT_BAD_NUMBER);
    check_tail_refusal(test, "-\t18446744073709551615\t-\t0\tnone\t-\n", LANDAUDIT_BAD_NUMBER);
    check_tail_refusal(test, "253402300800\t253402300799\t-\t0\tnone\t-\n", LANDAUDIT_BAD_NUMBER);
    check_tail_refusal(test, "-\t100\t253402300800\t0\tnone\t-\n", LANDAUDIT_BAD_NUMBER);
    check_tail_refusal(test, "-\t100\t-\t1\trule\t253402300800\n", LANDAUDIT_BAD_NUMBER);
    CHECK(test, parse_commit_with_time("253402300799", &parsed));
    CHECK(test, !parse_commit_with_time("253402300800", &parsed));
}

static void t_the_present_time_is_whole_seconds(ctest_t *test) {
    uint64_t seconds = 0u;
    CHECK(test, landaudit_parse_seconds(core_str_from_cstr("253402300799"), &seconds));
    CHECK_EQ_U64(test, seconds, 253402300799ULL);
    CHECK(test, !landaudit_parse_seconds(core_str_from_cstr("253402300800"), &seconds));
    CHECK(test, !landaudit_parse_seconds(core_str_from_cstr("010"), &seconds));
    CHECK(test, !landaudit_parse_seconds(core_str_from_cstr("-"), &seconds));
    CHECK(test, !landaudit_parse_seconds(core_str_from_cstr(""), &seconds));
}

CTEST_SUITE("landaudit_parse",
            {"utc_days_cross_month_leap_and_year", t_utc_days_cross_month_leap_and_year},
            {"parse_valid_commit_with_landing", t_parse_valid_commit_with_landing},
            {"parse_commit_without_landing_keeps_fault", t_parse_commit_without_landing_keeps_fault},
            {"records_refuse_malformed_lines", t_records_refuse_malformed_lines},
            {"records_refuse_malformed_ids", t_records_refuse_malformed_ids},
            {"records_limit_at_max_and_above", t_records_limit_at_max_and_above},
            {"old_times_parse_and_limit", t_old_times_parse_and_limit},
            {"timestamps_refuse_year_10000_and_max", t_timestamps_refuse_year_10000_and_max},
            {"the_present_time_is_whole_seconds", t_the_present_time_is_whole_seconds})
