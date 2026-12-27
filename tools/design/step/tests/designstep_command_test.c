#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "tools/design/step/tests/designstep_kit.h"

static char in_dir[256];
static char out_dir[256];
static char out_file[384];
static char marker_file[384];
static char file_buf[DESIGNSTEP_REPORT_BYTES];
static char frame_buf[4096];
static checkreport cut_report;

static int call_cli(char *check, char *folder, char *target) {
    char *words[] = {"designstep", check, folder, target};
    designstep_call call = {.words = words, .count = 4, .out = designstep_kit_out, .out_bytes = sizeof designstep_kit_out};
    return designstep_command(&call, &designstep_kit_state);
}

static void clean_case(void) {
    designstep_kit_drop_file(in_dir, "agreed.design");
    designstep_kit_drop_file(in_dir, "result.design");
    designstep_kit_drop_file(in_dir, "examples.txt");
    (void)unlink(out_file);
    (void)unlink(marker_file);
    designstep_kit_drop_dirs(in_dir, out_dir);
}

static void t_other_checks_are_refused_with_exit_2(ctest_t *test) {
    static char refused[4][16] = {"design", "empty", "drawing", "other"};
    CHECK(test, designstep_kit_make_dirs(in_dir, sizeof in_dir, out_dir, sizeof out_dir));
    (void)snprintf(out_file, sizeof out_file, "%s/report.txt", out_dir);
    for (size_t index = 0u; index < 4u; index++) {
        designstep_kit_write_file(out_dir, "report.txt", core_str_from_cstr("stale"));
        char *words[] = {"designstep", refused[index], in_dir, out_file};
        designstep_call call = {.words = words, .count = 4, .out = designstep_kit_out, .out_bytes = sizeof designstep_kit_out};
        CHECK_EQ_I64(test, designstep_command(&call, &designstep_kit_state), 2);
        CHECK(test, core_str_find(call.text, core_str_from_cstr("not a check of this version")) != CORE_NPOS);
        CHECK(test, access(out_file, F_OK) != 0);
    }
    char *short_words[] = {"designstep", "rules"};
    designstep_call short_call = {.words = short_words, .count = 2, .out = designstep_kit_out, .out_bytes = sizeof designstep_kit_out};
    CHECK_EQ_I64(test, designstep_command(&short_call, &designstep_kit_state), 2);
    CHECK(test, core_str_starts_with(short_call.text, core_str_from_cstr("usage: ")));
    designstep_kit_write_file(out_dir, "report.txt", core_str_from_cstr("keep"));
    char *long_words[] = {"designstep", "rules", in_dir, out_file, "extra"};
    designstep_call long_call = {.words = long_words, .count = 5, .out = designstep_kit_out, .out_bytes = sizeof designstep_kit_out};
    CHECK_EQ_I64(test, designstep_command(&long_call, &designstep_kit_state), 2);
    CHECK(test, core_str_starts_with(long_call.text, core_str_from_cstr("usage: ")));
    CHECK_EQ_I64(test, access(out_file, F_OK), 0);
    clean_case();
}

static void t_a_cut_report_did_not_say(ctest_t *test) {
    core_str_t agreed = designstep_kit_agreed_design();
    core_str_t result = designstep_kit_make_result(agreed, "rule R1 checked r1_enters_once\nrule R2 checked r2_unknown_refused\n");
    core_str_t encoded;
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_RULES, agreed, result, (core_str_t){"", 0u}), 0);
    CHECK(test, designstep_kit_encode_and_read(&encoded));
    for (size_t cut = 0u; cut < encoded.len; cut++) {
        checkreport_refusal refusal;
        CHECK(test, !checkreport_read((core_str_t){encoded.ptr, cut}, &cut_report, &refusal));
        checkreport_judgement judge = checkreport_judge(&cut_report, core_str_from_cstr("rules"), designstep_kit_state.report.input);
        CHECK_EQ_U64(test, (uint64_t)judge.answer, (uint64_t)CHECKREPORT_DID_NOT_SAY);
    }
}

static void t_a_name_in_the_input_starts_no_program(ctest_t *test) {
    CHECK(test, designstep_kit_make_dirs(in_dir, sizeof in_dir, out_dir, sizeof out_dir));
    (void)snprintf(out_file, sizeof out_file, "%s/report.txt", out_dir);
    (void)snprintf(marker_file, sizeof marker_file, "%s/pwned", out_dir);
    core_str_t agreed = designstep_kit_agreed_design();
    core_str_t result = designstep_kit_make_result(agreed, "rule R1 checked r1_enters_once\nrule R2 checked r2_unknown_refused\n");
    core_buf_t buf;
    (void)core_buf_init(&buf, frame_buf, sizeof frame_buf);
    core_buf_put_str(&buf, core_str_from_cstr("$(touch "));
    core_buf_put_str(&buf, core_str_from_cstr(marker_file));
    core_buf_put_str(&buf, core_str_from_cstr(")\n; touch "));
    core_buf_put_str(&buf, core_str_from_cstr(marker_file));
    core_buf_put_str(&buf, core_str_from_cstr("\n"));
    designstep_kit_write_file(in_dir, "agreed.design", agreed);
    designstep_kit_write_file(in_dir, "result.design", result);
    designstep_kit_write_file(in_dir, "examples.txt", core_buf_str(&buf));
    CHECK_EQ_I64(test, call_cli("examples", in_dir, out_file), 0);
    CHECK(test, access(marker_file, F_OK) != 0);
    size_t got_len = 0u;
    CHECK(test, designstep_kit_read_file(out_file, file_buf, sizeof file_buf, &got_len));
    checkreport_refusal refusal;
    CHECK(test, checkreport_read((core_str_t){file_buf, got_len}, &designstep_kit_report, &refusal));
    CHECK_EQ_U64(test, designstep_kit_report.finds, 2u);
    clean_case();
}

static void t_input_hash_matches_fixed_bytes(ctest_t *test) {
    core_str_t agreed = designstep_kit_agreed_no_rules();
    core_str_t result = designstep_kit_make_result(agreed, "");
    core_str_t examples = core_str_from_cstr("X1 passed\n");
    core_buf_t buf;
    uint8_t expected[SHA256_BYTES] = {0};
    (void)core_buf_init(&buf, frame_buf, sizeof frame_buf);
    core_buf_put_str(&buf, core_str_from_cstr("agreed.design\n"));
    core_buf_put_u64(&buf, agreed.len);
    core_buf_put_char(&buf, '\n');
    core_buf_put_str(&buf, agreed);
    core_buf_put_str(&buf, core_str_from_cstr("\nresult.design\n"));
    core_buf_put_u64(&buf, result.len);
    core_buf_put_char(&buf, '\n');
    core_buf_put_str(&buf, result);
    core_buf_put_char(&buf, '\n');
    CHECK(test, sha256_of(core_buf_cstr(&buf), core_buf_len(&buf), expected));
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_RULES, agreed, result, examples), 0);
    CHECK(test, memcmp(designstep_kit_state.report.input, expected, SHA256_BYTES) == 0);
    core_buf_put_str(&buf, core_str_from_cstr("examples.txt\n"));
    core_buf_put_u64(&buf, examples.len);
    core_buf_put_char(&buf, '\n');
    core_buf_put_str(&buf, examples);
    core_buf_put_char(&buf, '\n');
    CHECK(test, sha256_of(core_buf_cstr(&buf), core_buf_len(&buf), expected));
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_EXAMPLES, agreed, result, examples), 0);
    CHECK(test, memcmp(designstep_kit_state.report.input, expected, SHA256_BYTES) == 0);
}

CTEST_SUITE("designstep_command",
            {"other_checks_are_refused_with_exit_2", t_other_checks_are_refused_with_exit_2},
            {"a_cut_report_did_not_say", t_a_cut_report_did_not_say},
            {"a_name_in_the_input_starts_no_program", t_a_name_in_the_input_starts_no_program},
            {"input_hash_matches_fixed_bytes", t_input_hash_matches_fixed_bytes})
