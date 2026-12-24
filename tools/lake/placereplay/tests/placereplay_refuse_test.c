#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "tools/lake/placereplay/tests/read_kit.h"

enum { MANY_BYTES = 4194304 };

static placereplay_machines g_machines;
static placereplay_classes g_classes;
static placereplay_jobs g_jobs;
static char g_many[MANY_BYTES];

static uint32_t after_a_machine(const char *row) {
    return kit_machines("first\t10000\t1000\t4000\t9000\t\t\t60\n", row, &g_machines);
}

static uint32_t after_a_class(const char *row) {
    return kit_classes("first\t\t\t3\t4\t\t\t\t8\t9\n", row, &g_classes);
}

static uint32_t after_a_job(const char *row) {
    return kit_jobs("5\t\ttest\tnorth\texit\t1\t2\t3\t4\t5\t6\t7\n", row, &g_jobs);
}

static void t_a_wrong_header(ctest_t *test) {
    CHECK_EQ_U64(test, placereplay_read_machines(core_str_from_cstr(kit_head(KIT_CLASSES)), &g_machines), 1);
    CHECK_EQ_U64(test, placereplay_read_classes(core_str_from_cstr(kit_head(KIT_JOBS)), &g_classes), 1);
    CHECK_EQ_U64(test, kit_jobs_of(core_str_from_cstr(kit_head(KIT_MACHINES)), &g_jobs), 1);
    CHECK_EQ_U64(test, kit_jobs_of(core_str_from_cstr(""), &g_jobs), 1);
    CHECK_EQ_U64(test, kit_jobs_of(core_str_from_cstr("asked_ms"), &g_jobs), 1);
}

static void t_a_field_too_few(ctest_t *test) {
    CHECK_EQ_U64(test, after_a_machine("south\t10000\t1000\t4000\t9000\t\t60\n"), 3);
    CHECK_EQ_U64(test, after_a_class("build\t\t\t3\t4\t\t\t8\t9\n"), 3);
    CHECK_EQ_U64(test, after_a_job("5\t\ttest\tnorth\texit\t1\t2\t3\t4\t5\t6\n"), 3);
    CHECK_EQ_U64(test, after_a_job("\n"), 3);
}

static void t_a_field_too_many(ctest_t *test) {
    CHECK_EQ_U64(test, after_a_machine("north\t10000\t1000\t4000\t9000\t\t\t60\t\n"), 3);
    CHECK_EQ_U64(test, after_a_class("test\t\t\t3\t4\t\t\t\t8\t9\t9\n"), 3);
    CHECK_EQ_U64(test, after_a_job("5\t\ttest\tnorth\texit\t1\t2\t3\t4\t5\t6\t7\t\n"), 3);
}

static void t_a_sign(ctest_t *test) {
    CHECK_EQ_U64(test, after_a_machine("north\t+10000\t1000\t4000\t9000\t\t\t60\n"), 3);
    CHECK_EQ_U64(test, after_a_class("test\t-1\t\t3\t4\t\t\t\t8\t9\n"), 3);
    CHECK_EQ_U64(test, after_a_job("5\t\ttest\tnorth\texit\t-1\t2\t3\t4\t5\t6\t7\n"), 3);
    CHECK_EQ_U64(test, after_a_job("+5\t\ttest\tnorth\texit\t1\t2\t3\t4\t5\t6\t7\n"), 3);
}

static void t_a_leading_zero(ctest_t *test) {
    CHECK_EQ_U64(test, after_a_machine("north\t10000\t1000\t4000\t9000\t\t\t00\n"), 3);
    CHECK_EQ_U64(test, after_a_class("test\t\t\t03\t4\t\t\t\t8\t9\n"), 3);
    CHECK_EQ_U64(test, after_a_job("5\t\ttest\tnorth\texit\t01\t2\t3\t4\t5\t6\t7\n"), 3);
    CHECK_EQ_U64(test, after_a_job("05\t\ttest\tnorth\texit\t1\t2\t3\t4\t5\t6\t7\n"), 3);
    CHECK_EQ_U64(test, after_a_job("5\t07\ttest\tnorth\texit\t1\t2\t3\t4\t5\t6\t7\n"), 3);
}

static void t_a_number_that_is_too_large(ctest_t *test) {
    CHECK_EQ_U64(test, after_a_job("5\t\ttest\tnorth\texit\t4294967294\t2\t3\t4\t5\t6\t7\n"), 0);
    CHECK_EQ_U64(test, g_jobs.rows[1].used.run_ms, DEMAND_LARGEST);
    CHECK_EQ_U64(test, after_a_job("5\t\ttest\tnorth\texit\t4294967295\t2\t3\t4\t5\t6\t7\n"), 3);
    CHECK_EQ_U64(test, after_a_job("281474976710655\t\ttest\tnorth\texit\t1\t2\t3\t4\t5\t6\t7\n"), 0);
    CHECK_EQ_U64(test, after_a_job("281474976710656\t\ttest\tnorth\texit\t1\t2\t3\t4\t5\t6\t7\n"), 3);
    CHECK_EQ_U64(test, after_a_job("5\t18446744073709551616\ttest\tnorth\texit\t1\t2\t3\t4\t5\t6\t7\n"), 3);
}

static void t_times_out_of_order(ctest_t *test) {
    CHECK_EQ_U64(test, after_a_job("4\t\ttest\tnorth\texit\t1\t2\t3\t4\t5\t6\t7\n"), 3);
    CHECK_EQ_U64(test, after_a_job("\t\ttest\tnorth\texit\t1\t2\t3\t4\t5\t6\t7\n"), 3);
}

static void t_an_unknown_machine(ctest_t *test) {
    CHECK_EQ_U64(test, after_a_job("5\t\ttest\twest\texit\t1\t2\t3\t4\t5\t6\t7\n"), 3);
    CHECK_EQ_U64(test, after_a_job("5\t\ttest\t\texit\t1\t2\t3\t4\t5\t6\t7\n"), 3);
}

static void t_an_unknown_class(ctest_t *test) {
    CHECK_EQ_U64(test, after_a_job("5\t\tother\tnorth\texit\t1\t2\t3\t4\t5\t6\t7\n"), 3);
    CHECK_EQ_U64(test, after_a_job("5\t\t\tnorth\texit\t1\t2\t3\t4\t5\t6\t7\n"), 3);
}

static void t_a_class_without_memory_or_disk_space(ctest_t *test) {
    CHECK_EQ_U64(test, after_a_class("build\t1\t2\t\t4\t5\t6\t7\t8\t9\n"), 3);
    CHECK_EQ_U64(test, after_a_class("build\t1\t2\t3\t\t5\t6\t7\t8\t9\n"), 3);
    CHECK_EQ_U64(test, after_a_class("build\t1\t2\t3\t4\t5\t6\t7\t\t9\n"), 3);
    CHECK_EQ_U64(test, after_a_class("build\t1\t2\t3\t4\t5\t6\t7\t8\t\n"), 3);
}

static void t_a_machine_without_a_size_a_speed_or_a_held_time(ctest_t *test) {
    CHECK_EQ_U64(test, after_a_machine("north\t\t1000\t4000\t9000\t\t\t60\n"), 3);
    CHECK_EQ_U64(test, after_a_machine("north\t10000\t0\t4000\t9000\t\t\t60\n"), 3);
    CHECK_EQ_U64(test, after_a_machine("north\t10000\t1000\t0\t9000\t\t\t60\n"), 3);
    CHECK_EQ_U64(test, after_a_machine("north\t10000\t1000\t4000\t\t\t\t60\n"), 3);
    CHECK_EQ_U64(test, after_a_machine("north\t10000\t1000\t4000\t9000\t\t\t\n"), 3);
}

static void t_a_name_twice_or_no_name(ctest_t *test) {
    CHECK_EQ_U64(test, after_a_machine("first\t10000\t1000\t4000\t9000\t\t\t60\n"), 3);
    CHECK_EQ_U64(test, after_a_class("first\t\t\t3\t4\t\t\t\t8\t9\n"), 3);
    CHECK_EQ_U64(test, after_a_class("\t\t\t3\t4\t\t\t\t8\t9\n"), 3);
    CHECK_EQ_U64(test, after_a_class("a b\t\t\t3\t4\t\t\t\t8\t9\n"), 3);
    CHECK_EQ_U64(test, after_a_class("abcdefghijklmnopqrstuvwxyzabcdef\t\t\t3\t4\t\t\t\t8\t9\n"), 0);
    CHECK_EQ_U64(test, after_a_class("abcdefghijklmnopqrstuvwxyzabcdefg\t\t\t3\t4\t\t\t\t8\t9\n"), 3);
}

static void t_an_unknown_word_for_the_end(ctest_t *test) {
    CHECK_EQ_U64(test, after_a_job("5\t\ttest\tnorth\tkilled\t1\t2\t3\t4\t5\t6\t7\n"), 3);
    CHECK_EQ_U64(test, after_a_job("5\t\ttest\tnorth\t\t1\t2\t3\t4\t5\t6\t7\n"), 3);
}

static void t_a_file_without_its_last_line_end(ctest_t *test) {
    CHECK_EQ_U64(test, after_a_machine("north\t10000\t1000\t4000\t9000\t\t\t60"), 3);
    CHECK_EQ_U64(test, after_a_class("test\t\t\t3\t4\t\t\t\t8\t9"), 3);
    CHECK_EQ_U64(test, after_a_job("5\t\ttest\tnorth\texit\t1\t2\t3\t4\t5\t6\t7"), 3);
}

static core_buf_t many(kit_file file) {
    core_buf_t text;
    kit_require(core_buf_init(&text, g_many, sizeof g_many));
    core_buf_put_str(&text, core_str_from_cstr(kit_head(file)));
    return text;
}

static void put_rows(core_buf_t *text, const char *row, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        core_buf_put_u64(text, index);
        core_buf_put_str(text, core_str_from_cstr(row));
    }
    kit_require(!core_buf_overflow(text));
}

static void t_one_row_more_than_the_limit(ctest_t *test) {
    core_buf_t text = many(KIT_MACHINES);
    put_rows(&text, "\t1\t1\t1\t1\t\t\t0\n", PLACEREPLAY_MACHINES);
    CHECK_EQ_U64(test, placereplay_read_machines(core_buf_str(&text), &g_machines), 0);
    put_rows(&text, "x\t1\t1\t1\t1\t\t\t0\n", 1);
    CHECK_EQ_U64(test, placereplay_read_machines(core_buf_str(&text), &g_machines), PLACEREPLAY_MACHINES + 2);
    text = many(KIT_CLASSES);
    put_rows(&text, "\t\t\t3\t4\t\t\t\t8\t9\n", PLACEREPLAY_CLASSES);
    CHECK_EQ_U64(test, placereplay_read_classes(core_buf_str(&text), &g_classes), 0);
    put_rows(&text, "x\t\t\t3\t4\t\t\t\t8\t9\n", 1);
    CHECK_EQ_U64(test, placereplay_read_classes(core_buf_str(&text), &g_classes), PLACEREPLAY_CLASSES + 2);
}

static void t_one_job_more_than_the_limit(ctest_t *test) {
    core_buf_t text = many(KIT_JOBS);
    put_rows(&text, "\t\ttest\tnorth\texit\t1\t2\t3\t4\t5\t6\t7\n", PLACEREPLAY_JOBS);
    CHECK_EQ_U64(test, kit_jobs_of(core_buf_str(&text), &g_jobs), 0);
    CHECK_EQ_U64(test, g_jobs.count, PLACEREPLAY_JOBS);
    core_buf_put_str(&text, core_str_from_cstr("65536\t\ttest\tnorth\texit\t1\t2\t3\t4\t5\t6\t7\n"));
    CHECK_EQ_U64(test, kit_jobs_of(core_buf_str(&text), &g_jobs), PLACEREPLAY_JOBS + 2);
}

CTEST_SUITE("placereplay_refuse",
            {"a_wrong_header", t_a_wrong_header},
            {"a_field_too_few", t_a_field_too_few},
            {"a_field_too_many", t_a_field_too_many},
            {"a_sign", t_a_sign},
            {"a_leading_zero", t_a_leading_zero},
            {"a_number_that_is_too_large", t_a_number_that_is_too_large},
            {"times_out_of_order", t_times_out_of_order},
            {"an_unknown_machine", t_an_unknown_machine},
            {"an_unknown_class", t_an_unknown_class},
            {"a_class_without_memory_or_disk_space", t_a_class_without_memory_or_disk_space},
            {"a_machine_without_a_size_a_speed_or_a_held_time", t_a_machine_without_a_size_a_speed_or_a_held_time},
            {"a_name_twice_or_no_name", t_a_name_twice_or_no_name},
            {"an_unknown_word_for_the_end", t_an_unknown_word_for_the_end},
            {"a_file_without_its_last_line_end", t_a_file_without_its_last_line_end},
            {"one_row_more_than_the_limit", t_one_row_more_than_the_limit},
            {"one_job_more_than_the_limit", t_one_job_more_than_the_limit})
