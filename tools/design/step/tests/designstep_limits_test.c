#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/own_file.h"
#include "tools/design/step/tests/designstep_kit.h"

static char many_buf[DESIGNSTEP_FILE_BYTES + 1u];
static char in_dir[256];
static char out_dir[256];
static char long_out[DESIGNSTEP_PATH_BYTES + 8u];
static char padded_in[DESIGNSTEP_PATH_BYTES + 8u];
static char bad_lines[80 * 16];

static void build_agreed_with_rules(uint32_t count) {
    core_buf_t buf;
    (void)core_buf_init(&buf, designstep_kit_agreed_buf, sizeof designstep_kit_agreed_buf);
    core_buf_put_str(&buf, core_str_from_cstr("form 1\nkind design\nname door\ngoal Many rules.\none person yes\n"
                                              "in door.scan from door\nmodule systems/door\nrisk low ok\n"));
    for (uint32_t index = 1u; index <= count; index++) {
        core_buf_put_str(&buf, core_str_from_cstr("rule R"));
        core_buf_put_u64(&buf, index);
        core_buf_put_str(&buf, core_str_from_cstr(" Rule text.\n"));
    }
    designstep_kit_state.agreed_len = (uint32_t)(core_buf_len(&buf) & UINT32_MAX);
}

static void put_numbered(core_buf_t *buf, const char *before, uint32_t number, const char *after) {
    core_buf_put_str(buf, core_str_from_cstr(before));
    core_buf_put_u64(buf, number);
    core_buf_put_str(buf, core_str_from_cstr(after));
}

static core_str_t build_full_agreed(void) {
    core_buf_t buf;
    (void)core_buf_init(&buf, designstep_kit_agreed_buf, sizeof designstep_kit_agreed_buf);
    core_buf_put_str(&buf, core_str_from_cstr("form 1\nkind design\nname door.entry\ngoal Many rules.\none person yes\n"
                                              "in door.scan from door\nout door.refused to record\n"
                                              "on door.scan gives door.refused\nevent door.scan draft ticket:u64\n"
                                              "event door.refused draft ticket:u64\nmodule systems/door/entry\nrisk low ok\n"));
    for (uint32_t index = 1u; index <= DESIGNFORM_RULES; index++) put_numbered(&buf, "rule R", index, " Rule text.\n");
    for (uint32_t index = 1u; index <= DESIGNFORM_EXAMPLES; index++) {
        put_numbered(&buf, "example X", index, "");
        put_numbered(&buf, " for R", index, "\nwhen door.scan ticket=7\nthen door.refused ticket=7\n");
    }
    return core_buf_str(&buf);
}

static void t_full_tables_are_covered_by_as_many_lines(ctest_t *test) {
    static char rows[DESIGNFORM_RULES * 40u];
    static char passes[DESIGNFORM_EXAMPLES * 16u];
    core_buf_t rules;
    core_buf_t examples;
    core_str_t agreed = build_full_agreed();
    (void)core_buf_init(&rules, rows, sizeof rows);
    (void)core_buf_init(&examples, passes, sizeof passes);
    for (uint32_t index = 1u; index <= DESIGNFORM_RULES; index++) {
        put_numbered(&rules, "rule R", index, " checked r");
        put_numbered(&rules, "", index, "_test\n");
    }
    for (uint32_t index = 1u; index <= DESIGNFORM_EXAMPLES; index++) put_numbered(&examples, "X", index, " passed\n");
    core_str_t result = designstep_kit_make_result(agreed, core_buf_cstr(&rules));
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_RULES, agreed, result, (core_str_t){"", 0u}), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.finds, 0u);
    CHECK_EQ_U64(test, designstep_kit_report.covered, DESIGNFORM_RULES + 1u);
    CHECK_EQ_U64(test, designstep_kit_report.rule_count, DESIGNFORM_RULES);
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_EXAMPLES, agreed, result, core_buf_str(&examples)), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.finds, 0u);
    CHECK_EQ_U64(test, designstep_kit_report.covered, DESIGNFORM_EXAMPLES);
    CHECK_EQ_U64(test, designstep_kit_report.example_count, DESIGNFORM_EXAMPLES);
}

static bool pad_path(char *dest, const char *base, size_t target, bool slash_end) {
    core_buf_t buf;
    if (!core_buf_init(&buf, dest, DESIGNSTEP_PATH_BYTES + 8u)) return false;
    core_buf_put_str(&buf, core_str_from_cstr(base));
    size_t want = slash_end ? target - 1u : target;
    if (want < core_buf_len(&buf) + 3u) return false;
    size_t need = want - core_buf_len(&buf);
    if ((need % 2u) != 0u) core_buf_put_str(&buf, core_str_from_cstr("//."));
    while (core_buf_len(&buf) < want) core_buf_put_str(&buf, core_str_from_cstr("/."));
    if (slash_end) core_buf_put_char(&buf, '/');
    return !core_buf_overflow(&buf) && core_buf_len(&buf) == target;
}

static void check_in_and_out_path_limits(ctest_t *test) {
    posix_fs_sys_t own = posix_fs_own_sys();
    CHECK(test, pad_path(padded_in, in_dir, 497u, false));
    designstep_reset(&designstep_kit_state);
    CHECK_EQ_I64(test, designstep_run_folder(DESIGNSTEP_CHECK_RULES, padded_in, &designstep_kit_state), 0);
    CHECK(test, pad_path(padded_in, in_dir, 498u, false));
    designstep_reset(&designstep_kit_state);
    CHECK_EQ_I64(test, designstep_run_folder(DESIGNSTEP_CHECK_RULES, padded_in, &designstep_kit_state), 2);
    CHECK_EQ_STR(test, designstep_kit_state.error.rule, "bad_path");
    CHECK(test, pad_path(padded_in, in_dir, 498u, true));
    designstep_reset(&designstep_kit_state);
    CHECK_EQ_I64(test, designstep_run_folder(DESIGNSTEP_CHECK_RULES, padded_in, &designstep_kit_state), 0);
    CHECK(test, pad_path(padded_in, in_dir, 499u, true));
    designstep_reset(&designstep_kit_state);
    CHECK_EQ_I64(test, designstep_run_folder(DESIGNSTEP_CHECK_RULES, padded_in, &designstep_kit_state), 2);
    CHECK_EQ_STR(test, designstep_kit_state.error.rule, "bad_path");
    CHECK(test, pad_path(long_out, out_dir, 500u, false));
    memcpy(long_out + 500u, "/report.txt", 12u);
    designstep_reset(&designstep_kit_state);
    CHECK_EQ_I64(test, designstep_write_out_with(long_out, core_str_from_cstr("x"), &own, &designstep_kit_state), 0);
    designstep_kit_drop_file(out_dir, "report.txt");
    CHECK(test, pad_path(long_out, out_dir, 501u, false));
    memcpy(long_out + 501u, "/report.txt", 12u);
    designstep_reset(&designstep_kit_state);
    CHECK_EQ_I64(test, designstep_write_out_with(long_out, core_str_from_cstr("x"), &own, &designstep_kit_state), 2);
    CHECK_EQ_STR(test, designstep_kit_state.error.rule, "bad_out");
}

static void check_file_and_path_limits(ctest_t *test, core_str_t empty_res) {
    CHECK(test, designstep_kit_make_dirs(in_dir, sizeof in_dir, out_dir, sizeof out_dir));
    memset(many_buf, 'x', sizeof many_buf);
    designstep_kit_write_file(in_dir, "examples.txt", (core_str_t){many_buf, DESIGNSTEP_FILE_BYTES});
    designstep_kit_write_file(in_dir, "agreed.design", designstep_kit_agreed_no_rules());
    designstep_kit_write_file(in_dir, "result.design", empty_res);
    designstep_reset(&designstep_kit_state);
    CHECK_EQ_I64(test, designstep_run_folder(DESIGNSTEP_CHECK_EXAMPLES, in_dir, &designstep_kit_state), 0);
    check_in_and_out_path_limits(test);
    designstep_kit_write_file(in_dir, "examples.txt", (core_str_t){many_buf, DESIGNSTEP_FILE_BYTES + 1u});
    designstep_reset(&designstep_kit_state);
    CHECK_EQ_I64(test, designstep_run_folder(DESIGNSTEP_CHECK_EXAMPLES, in_dir, &designstep_kit_state), 2);
    CHECK_EQ_STR(test, designstep_kit_state.error.rule, "unreadable_file");
    memset(long_out, 'a', DESIGNSTEP_NAME_BYTES + 1u);
    long_out[DESIGNSTEP_NAME_BYTES + 1u] = '\0';
    designstep_reset(&designstep_kit_state);
    posix_fs_sys_t own = posix_fs_own_sys();
    CHECK_EQ_I64(test, designstep_write_out_with(long_out, core_str_from_cstr("x"), &own, &designstep_kit_state), 2);
    CHECK_EQ_STR(test, designstep_kit_state.error.rule, "bad_out");
    designstep_kit_drop_file(in_dir, "agreed.design");
    designstep_kit_drop_file(in_dir, "result.design");
    designstep_kit_drop_file(in_dir, "examples.txt");
    designstep_kit_drop_dirs(in_dir, out_dir);
}

static void t_limits_hold_at_edge_and_above(ctest_t *test) {
    build_agreed_with_rules(DESIGNFORM_RULES);
    core_str_t agreed = {designstep_kit_agreed_buf, designstep_kit_state.agreed_len};
    core_str_t wrong = designstep_kit_make_result_hash(
        "cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc", "");
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_RULES, agreed, wrong, (core_str_t){"", 0u}), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.expected, 65u);
    CHECK_EQ_U64(test, designstep_kit_report.covered, 1u);
    CHECK_EQ_U64(test, designstep_kit_report.finds, 65u);
    CHECK_EQ_U64(test, designstep_kit_report.find_count, CHECKREPORT_FIND_MAX);
    core_buf_t lines;
    (void)core_buf_init(&lines, bad_lines, sizeof bad_lines);
    for (uint32_t index = 0u; index < 70u; index++) core_buf_put_str(&lines, core_str_from_cstr("badline\n"));
    core_str_t empty_res = designstep_kit_make_result(designstep_kit_agreed_no_rules(), "");
    CHECK_EQ_I64(test, designstep_kit_run(DESIGNSTEP_CHECK_EXAMPLES, designstep_kit_agreed_no_rules(), empty_res, core_buf_str(&lines)), 0);
    CHECK(test, designstep_kit_encode_and_read(NULL));
    CHECK_EQ_U64(test, designstep_kit_report.finds, 70u);
    CHECK_EQ_U64(test, designstep_kit_report.find_count, CHECKREPORT_FIND_MAX);
    check_file_and_path_limits(test, empty_res);
}

CTEST_SUITE("designstep_limits",
            {"full_tables_are_covered_by_as_many_lines", t_full_tables_are_covered_by_as_many_lines},
            {"limits_hold_at_edge_and_above", t_limits_hold_at_edge_and_above})
