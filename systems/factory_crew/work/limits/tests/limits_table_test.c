#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/limits/tests/limits_bench.h"

enum { LINES = 4, USED = 300000, PACE = 2000 };

static limits_book before;

static bool open_two(void) {
    return limits_bench_open() && limits_bench_add(BENCH_FIRST, BENCH_PERSON, CREW_ANTHROPIC) &&
           limits_bench_add(BENCH_SECOND, BENCH_OTHER, CREW_ANTHROPIC);
}

static void put_table(uint32_t used_ppm) {
    static const char *const windows[] = {"five_hour", "seven_day"};
    for (uint32_t index = 0; index < LINES; index++) {
        bench_line line = {.account = BENCH_FIRST + index / 2, .window = windows[index % 2], .state = "lasts",
                           .reset_us = limits_bench_now() + 2 * BENCH_HOUR_S * BENCH_SECOND_US, .used_ppm = used_ppm, .pace_ppm = PACE};
        limits_bench_line(&line);
    }
}

static bool ask_again(void) {
    if (!limits_bench_ask()) return false;
    before = *limits_bench_book();
    return true;
}

static bool is_lost_table(void) {
    const limits_book *book = limits_bench_book();
    proc_kill_wanted kill = {0};
    if (limits_bench_count(CREW_KIND_LIMIT_SEEN) + limits_bench_count(CREW_KIND_PACE_CHANGED) != 0) return false;
    if (!limits_bench_output(CREW_KIND_PROC_KILL_WANTED, 0, &kill, sizeof kill)) return false;
    if (kill.run_id != before.run.number || book->lost_tables != before.lost_tables + 1) return false;
    return memcmp(before.accounts, book->accounts, sizeof before.accounts) == 0;
}

static size_t end_of_line(const char *text, uint32_t lines) {
    size_t end = 0;
    for (uint32_t index = 0; index < lines; index++) end = (size_t)(strchr(text + end, '\n') - text) + 1;
    return end;
}

static bool read_cut(uint32_t lines, size_t more) {
    static char text[BENCH_TABLE_BYTES];
    size_t length;
    if (!open_two() || !limits_bench_ask()) return false;
    put_table(USED);
    if (!limits_bench_read() || limits_bench_count(CREW_KIND_LIMIT_SEEN) != LINES || !limits_bench_ask()) return false;
    put_table(2 * USED);
    limits_bench_end(LINES);
    memcpy(text, limits_bench_table(&length), BENCH_TABLE_BYTES);
    if (!ask_again()) return false;
    limits_bench_text(text, end_of_line(text, lines) + more);
    return limits_bench_store(limits_bench_book()->run.number, PROC_STREAM_STDOUT);
}

static void t_a_broken_table_changes_nothing(ctest_t *test) {
    for (uint32_t lines = 0; lines <= LINES; lines++) {
        CHECK(test, lines == 0 || (read_cut(lines, 0) && is_lost_table()));
        CHECK(test, read_cut(lines, 5));
        CHECK(test, is_lost_table());
        CHECK(test, limits_bench_folds_again());
    }
    CHECK(test, read_cut(LINES + 1, 0));
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), LINES);
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_PROC_KILL_WANTED), 0);
}

static void t_only_the_right_end_ends_a_table(ctest_t *test) {
    static const char *const ends[] = {"end\t3\n", "end\t5\n", "end\t\n", "end\n", "end\t4", "end\t4\n\n", "end\t4\nend\t4\n"};
    for (uint32_t index = 0; index < sizeof ends / sizeof ends[0]; index++) {
        CHECK(test, open_two() && ask_again());
        put_table(USED);
        limits_bench_text(ends[index], strlen(ends[index]));
        CHECK(test, limits_bench_store(limits_bench_book()->run.number, PROC_STREAM_STDOUT));
        CHECK(test, is_lost_table());
    }
}

static void t_a_run_without_a_table_is_counted(ctest_t *test) {
    CHECK(test, open_two() && limits_bench_ask() && limits_bench_ask());
    CHECK_EQ_U64(test, limits_bench_book()->lost_tables, 1);
    CHECK(test, limits_bench_read() && limits_bench_ask());
    CHECK_EQ_U64(test, limits_bench_book()->lost_tables, 1);
}

static void t_a_whole_table_is_not_counted_as_lost(ctest_t *test) {
    CHECK(test, open_two());
    for (uint32_t table = 0; table < 3; table++) {
        CHECK(test, limits_bench_ask());
        put_table(USED);
        CHECK(test, limits_bench_read());
    }
    CHECK(test, limits_bench_ask() && limits_bench_book()->lost_tables == 0);
}

static void t_a_strange_line_spoils_the_table(ctest_t *test) {
    static const char *const strange[] = {
        "",
        "503\tseven_day\t1\t\t\t\t\t\tlasts",
        "503\tseven_day\t1\t\t\t\t\t\tlasts\t1\t",
        "503\tseven_day\t1\t\t\t\t\t\tfine\t1",
        "503\tseven_day\t-1\t\t\t\t\t\tlasts\t1",
        "503\tseven_day\t4294967296\t\t\t\t\t\tlasts\t1",
        "503\tseven_day\t1\t9223372036854776\t0\t\t\t\tlasts\t1",
        "503\tseven_day\t1\t5\t2\t\t\t\tlasts\t1",
        "503\t\t1\t\t\t\t\t\tlasts\t1",
        "\tseven_day\t1\t\t\t\t\t\tlasts\t1",
        "502\tseven_day\t1\t\t\t\t\t\tlasts\t1",
        "502\tfive_hour\t1\t\t\t\t\t\tlasts\t1",
        "501\tseven_day_new\t1\t\t\t\t\t\tlasts\t1",
    };
    for (uint32_t index = 0; index < sizeof strange / sizeof strange[0]; index++) {
        CHECK(test, open_two() && ask_again());
        put_table(USED);
        limits_bench_text(strange[index], strlen(strange[index]));
        limits_bench_text("\n", 1);
        limits_bench_end(LINES + 1);
        CHECK(test, limits_bench_store(limits_bench_book()->run.number, PROC_STREAM_STDOUT));
        CHECK(test, is_lost_table());
    }
}

static void t_a_table_of_another_run_or_stream_is_not_read(ctest_t *test) {
    uint64_t run;
    CHECK(test, open_two() && limits_bench_ask());
    run = limits_bench_book()->run.number;
    put_table(USED);
    limits_bench_end(LINES);
    CHECK(test, limits_bench_store(run + 1, PROC_STREAM_STDOUT) && limits_bench_count(CREW_KIND_LIMIT_SEEN) == 0);
    CHECK(test, limits_bench_store(run, PROC_STREAM_STDERR) && limits_bench_count(CREW_KIND_LIMIT_SEEN) == 0);
    CHECK(test, limits_bench_store(run, PROC_STREAM_STDOUT) && limits_bench_count(CREW_KIND_LIMIT_SEEN) == LINES);
    CHECK_EQ_U64(test, limits_bench_book()->lost_tables, 0);
}

static bool store_and_count(uint16_t kind, uint32_t count) {
    return limits_bench_store(limits_bench_book()->run.number, PROC_STREAM_STDOUT) && limits_bench_count(kind) == count;
}

static void t_a_second_part_is_not_read(ctest_t *test) {
    CHECK(test, open_two() && limits_bench_ask());
    limits_bench_text("en", 2);
    CHECK(test, store_and_count(CREW_KIND_PROC_KILL_WANTED, 1));
    CHECK(test, store_and_count(CREW_KIND_PROC_KILL_WANTED, 0) && limits_bench_outputs() == 0);
    CHECK(test, limits_bench_ask());
    put_table(USED);
    limits_bench_end(LINES);
    CHECK(test, store_and_count(CREW_KIND_LIMIT_SEEN, LINES));
    CHECK(test, store_and_count(CREW_KIND_LIMIT_SEEN, 0) && limits_bench_outputs() == 0);
    CHECK_EQ_U64(test, limits_bench_book()->lost_tables, 1);
}

static void t_the_request_names_program_folder_and_limits(ctest_t *test) {
    struct {
        proc_start_wanted wanted;
        char words[15];
    } record;
    CHECK(test, open_two() && limits_bench_ask());
    CHECK(test, limits_bench_output(CREW_KIND_PROC_START_WANTED, 0, &record, sizeof record.wanted + sizeof record.words));
    CHECK_EQ_MEM(test, record.words, sizeof record.words, "crew-usageusage", 15);
    CHECK_EQ_U64(test, record.wanted.starts, 1);
    CHECK_EQ_U64(test, record.wanted.program_bytes, 10);
    CHECK_EQ_U64(test, record.wanted.cwd_bytes, 5);
    CHECK_EQ_U64(test, record.wanted.stream_mask, PROC_STREAM_STDOUT);
    CHECK(test, record.wanted.wall_limit_ms > 0 && record.wanted.wall_limit_ms < LIMITS_ASK_S * 1000);
}

static void t_it_asks_every_ten_minutes_also_after_a_restart(ctest_t *test) {
    CHECK(test, open_two() && limits_bench_tick());
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_PROC_START_WANTED), 1);
    limits_bench_pass(LIMITS_ASK_S - 1);
    CHECK(test, limits_bench_restart() && limits_bench_tick());
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_PROC_START_WANTED), 0);
    limits_bench_pass(1);
    CHECK(test, limits_bench_tick());
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_PROC_START_WANTED), 1);
    limits_bench_lose_time();
    CHECK(test, limits_bench_restart() && limits_bench_tick());
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_PROC_START_WANTED), 0);
    CHECK(test, limits_bench_folds_again());
}

CTEST_SUITE("limits_table",
            {"a_broken_table_changes_nothing", t_a_broken_table_changes_nothing},
            {"a_whole_table_is_not_counted_as_lost", t_a_whole_table_is_not_counted_as_lost},
            {"a_strange_line_spoils_the_table", t_a_strange_line_spoils_the_table},
            {"only_the_right_end_ends_a_table", t_only_the_right_end_ends_a_table},
            {"a_run_without_a_table_is_counted", t_a_run_without_a_table_is_counted},
            {"a_second_part_is_not_read", t_a_second_part_is_not_read},
            {"a_table_of_another_run_or_stream_is_not_read", t_a_table_of_another_run_or_stream_is_not_read},
            {"the_request_names_program_folder_and_limits", t_the_request_names_program_folder_and_limits},
            {"it_asks_every_ten_minutes_also_after_a_restart", t_it_asks_every_ten_minutes_also_after_a_restart})
