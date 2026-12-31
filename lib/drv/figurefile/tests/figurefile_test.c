#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/figurefile/tests/figurefilekit.h"

static const char table_alpha[] = "account\tused\nnora\t5\n";
static const char table_bravo[] = "account\tused\nnora\t8\n";
static const char table_carol[] = "account\tused\nnora\t8\nomar\t9\n";
static const char table_head[] = "account\tused\n";
static const char table_half[] = "account\tused\nnora\t5";
static const char table_carriage[] = "account\tused\r\nnora\t5\r\n";
static const int64_t wall_start_ms = (int64_t)FIGUREFILEKIT_WALL_S * 1000;

static char scratch_text[FIGUREFILEKIT_TEXT];
static char long_name[FIGUREFILE_NAME_BYTES + 2];
static char long_address[FIGUREFILE_ADDRESS_BYTES + 2];

static ports_wall_err_t unsynced_now(void *ctx, ports_wall_time_t *out) {
    (void)ctx;
    (void)out;
    return PORTS_WALL_E_UNSYNCED;
}

static const ports_wall_ops_t unsynced_ops = {.now_utc = unsynced_now};

static void fill_many_rows(char *dest, uint32_t rows) {
    size_t used = sizeof table_head - 1u;
    memcpy(dest, table_head, used);
    for (uint32_t row = 0; row < rows; row++) {
        memcpy(dest + used, "a\t1\n", 4u);
        used += 4u;
    }
    dest[used] = '\0';
}

static void fill_long_line(char *dest, size_t line_len) {
    size_t used = sizeof table_head - 1u;
    memcpy(dest, table_head, used);
    memset(dest + used, 'x', line_len - 2u);
    used += line_len - 2u;
    memcpy(dest + used, "\t1\n", 3u);
    dest[used + 3u] = '\0';
}

static void fill_too_big(char *dest, size_t total) {
    memset(dest, 'a', total);
    dest[total] = '\0';
}

static void check_kept_alpha(ctest_t *test, figurefile_refusal refusal, uint32_t line, uint64_t age_ms) {
    figurefile_report report = figurefilekit_report(0);
    CHECK_EQ_U64(test, (uint64_t)report.state, (uint64_t)FIGUREFILE_REFUSED);
    CHECK_EQ_U64(test, (uint64_t)report.fault.refusal, (uint64_t)refusal);
    CHECK_EQ_U64(test, report.fault.line, line);
    CHECK_EQ_U64(test, figurefilekit_last.count, 1u);
    CHECK(test, report.has_rows);
    CHECK_EQ_U64(test, report.rows, 1u);
    CHECK_EQ_I64(test, report.written_ms, wall_start_ms);
    CHECK(test, report.age_known);
    CHECK_EQ_U64(test, report.age_ms, age_ms);
}

static void t_a_whole_file_is_given_once(ctest_t *test) {
    figurefile_report report;
    CHECK(test, figurefilekit_begin(1));
    figurefilekit_move(0, table_alpha);
    figurefilekit_looks(1);
    report = figurefilekit_report(0);
    CHECK_EQ_U64(test, figurefilekit_last.count, 0u);
    CHECK_EQ_U64(test, (uint64_t)report.state, (uint64_t)FIGUREFILE_NOT_KNOWN);
    CHECK(test, !report.has_rows && !report.age_known);
    figurefilekit_looks(1);
    report = figurefilekit_report(0);
    CHECK_EQ_U64(test, figurefilekit_last.count, 1u);
    CHECK_EQ_U64(test, (uint64_t)report.state, (uint64_t)FIGUREFILE_GOOD);
    CHECK(test, report.has_rows && report.rows == 1u);
    CHECK_EQ_U64(test, figurefilekit_last.rows, 1u);
    CHECK_EQ_U64(test, figurefilekit_last.columns, 2u);
    CHECK_EQ_STR(test, figurefilekit_last.first, "nora");
    CHECK_EQ_I64(test, report.written_ms, wall_start_ms);
    CHECK_EQ_I64(test, figurefilekit_last.written_ms, wall_start_ms);
    figurefilekit_looks(10);
    CHECK_EQ_U64(test, figurefilekit_last.count, 1u);
    CHECK_EQ_U64(test, figurefilekit_reads, 1u);
}

static void check_changing_every_look(ctest_t *test) {
    CHECK(test, figurefilekit_begin(1));
    figurefilekit_move(0, table_alpha);
    figurefilekit_looks(2);
    CHECK_EQ_U64(test, figurefilekit_last.count, 1u);
    figurefilekit_write(0, table_bravo);
    figurefilekit_looks(1);
    CHECK_EQ_U64(test, figurefilekit_last.count, 1u);
    CHECK_EQ_U64(test, (uint64_t)figurefilekit_report(0).state, (uint64_t)FIGUREFILE_GOOD);
    figurefilekit_write(0, table_carol);
    figurefilekit_looks(1);
    CHECK_EQ_U64(test, figurefilekit_last.count, 1u);
    figurefilekit_looks(1);
    CHECK_EQ_U64(test, figurefilekit_last.count, 2u);
    CHECK_EQ_U64(test, figurefilekit_last.rows, 2u);
}

static void t_a_half_written_file_is_never_shown(ctest_t *test) {
    check_changing_every_look(test);
    CHECK(test, figurefilekit_begin(1));
    figurefilekit_move(0, table_alpha);
    figurefilekit_looks(1);
    figurefilekit_while_read = table_bravo;
    figurefilekit_looks(1);
    CHECK_EQ_U64(test, figurefilekit_reads, 1u);
    CHECK_EQ_U64(test, figurefilekit_last.count, 0u);
    figurefilekit_looks(1);
    CHECK_EQ_U64(test, figurefilekit_last.count, 1u);
    CHECK(test, figurefilekit_begin(1));
    figurefilekit_move(0, table_alpha);
    figurefilekit_looks(1);
    figurefilekit_cut = 7u;
    figurefilekit_looks(1);
    CHECK_EQ_U64(test, figurefilekit_last.count, 0u);
    figurefilekit_looks(1);
    CHECK_EQ_U64(test, figurefilekit_last.count, 1u);
    CHECK_EQ_U64(test, figurefilekit_last.rows, 1u);
}

static void t_a_half_line_waits(ctest_t *test) {
    figurefile_report report;
    CHECK(test, figurefilekit_begin(1));
    figurefilekit_move(0, table_half);
    figurefilekit_looks(2);
    report = figurefilekit_report(0);
    CHECK_EQ_U64(test, figurefilekit_last.count, 0u);
    CHECK_EQ_U64(test, (uint64_t)report.state, (uint64_t)FIGUREFILE_REFUSED);
    CHECK_EQ_U64(test, (uint64_t)report.fault.refusal, (uint64_t)FIGUREFILE_HALF_LINE);
    CHECK_EQ_U64(test, report.fault.line, 2u);
    figurefilekit_looks(3);
    CHECK_EQ_U64(test, figurefilekit_reads, 1u);
    figurefilekit_write(0, table_alpha);
    figurefilekit_looks(1);
    CHECK_EQ_U64(test, figurefilekit_last.count, 0u);
    figurefilekit_looks(1);
    report = figurefilekit_report(0);
    CHECK_EQ_U64(test, figurefilekit_last.count, 1u);
    CHECK_EQ_U64(test, (uint64_t)report.state, (uint64_t)FIGUREFILE_GOOD);
    CHECK_EQ_U64(test, (uint64_t)report.fault.refusal, (uint64_t)FIGUREFILE_FINE);
}

static void t_gone_is_not_empty(ctest_t *test) {
    figurefile_report report;
    CHECK(test, figurefilekit_begin(1));
    figurefilekit_looks(1);
    report = figurefilekit_report(0);
    CHECK_EQ_U64(test, (uint64_t)report.state, (uint64_t)FIGUREFILE_GONE);
    CHECK(test, !report.has_rows);
    figurefilekit_move(0, table_head);
    figurefilekit_looks(2);
    report = figurefilekit_report(0);
    CHECK_EQ_U64(test, (uint64_t)report.state, (uint64_t)FIGUREFILE_GOOD);
    CHECK(test, report.has_rows && report.rows == 0u);
    CHECK_EQ_U64(test, figurefilekit_last.count, 1u);
    figurefilekit_move(0, table_alpha);
    figurefilekit_looks(2);
    CHECK_EQ_U64(test, figurefilekit_last.count, 2u);
    figurefilekit_remove(0);
    figurefilekit_looks(1);
    report = figurefilekit_report(0);
    CHECK_EQ_U64(test, (uint64_t)report.state, (uint64_t)FIGUREFILE_GONE);
    CHECK(test, report.has_rows && report.rows == 1u);
    CHECK_EQ_I64(test, report.written_ms, wall_start_ms + 15000);
    CHECK(test, report.age_known);
    CHECK_EQ_U64(test, report.age_ms, 15000u);
}

static void t_the_same_file_comes_back(ctest_t *test) {
    CHECK(test, figurefilekit_begin(1));
    figurefilekit_move(0, table_alpha);
    figurefilekit_looks(2);
    CHECK_EQ_U64(test, figurefilekit_last.count, 1u);
    figurefilekit_remove(0);
    figurefilekit_looks(1);
    CHECK_EQ_U64(test, (uint64_t)figurefilekit_report(0).state, (uint64_t)FIGUREFILE_GONE);
    figurefilekit_put_back(0);
    figurefilekit_looks(1);
    CHECK_EQ_U64(test, figurefilekit_last.count, 1u);
    CHECK_EQ_U64(test, (uint64_t)figurefilekit_report(0).state, (uint64_t)FIGUREFILE_GONE);
    figurefilekit_looks(1);
    CHECK_EQ_U64(test, figurefilekit_last.count, 2u);
    CHECK_EQ_U64(test, (uint64_t)figurefilekit_report(0).state, (uint64_t)FIGUREFILE_GOOD);
}

static void check_unsynced_wall(ctest_t *test) {
    figurefile_config config;
    figurefile_report report;
    figurefilekit_reset();
    config = figurefilekit_config(1);
    config.wall = (ports_wall_t){.ops = &unsynced_ops, .ctx = NULL};
    CHECK(test, figurefile_init(&figurefilekit_files, &config));
    figurefilekit_move(0, table_alpha);
    figurefilekit_looks(2);
    report = figurefilekit_report(0);
    CHECK_EQ_U64(test, figurefilekit_last.count, 1u);
    CHECK(test, report.has_rows && !report.age_known && report.age_ms == 0u);
}

static void t_an_old_file_has_its_age(ctest_t *test) {
    figurefile_report report;
    CHECK(test, figurefilekit_begin(1));
    figurefilekit_move(0, table_alpha);
    figurefilekit_looks(2);
    report = figurefilekit_report(0);
    CHECK(test, report.age_known && report.age_ms == 10000u);
    CHECK_EQ_I64(test, report.written_ms, wall_start_ms);
    figurefilekit_pass(3590000u);
    report = figurefilekit_report(0);
    CHECK(test, report.age_known && report.age_ms == 3600000u);
    CHECK_EQ_I64(test, report.written_ms, wall_start_ms);
    figurefilekit_wall_set(1799999940);
    report = figurefilekit_report(0);
    CHECK(test, report.age_known && report.age_ms == 0u);
    CHECK_EQ_I64(test, report.written_ms, wall_start_ms);
    check_unsynced_wall(test);
}

static void t_what_is_refused_leaves_the_last_rows(ctest_t *test) {
    uint32_t reads_before;
    CHECK(test, figurefilekit_begin(1));
    figurefilekit_move(0, table_alpha);
    figurefilekit_looks(2);
    fill_many_rows(scratch_text, FIGUREFILE_ROWS + 1u);
    figurefilekit_move(0, scratch_text);
    figurefilekit_looks(2);
    check_kept_alpha(test, FIGUREFILE_MANY_ROWS, 258u, 20000u);
    fill_long_line(scratch_text, FIGUREFILE_LINE_BYTES + 1u);
    figurefilekit_move(0, scratch_text);
    figurefilekit_looks(2);
    check_kept_alpha(test, FIGUREFILE_LONG_LINE, 2u, 30000u);
    reads_before = figurefilekit_reads;
    fill_too_big(scratch_text, FIGUREFILE_BYTES + 1u);
    figurefilekit_move(0, scratch_text);
    figurefilekit_looks(2);
    CHECK_EQ_U64(test, figurefilekit_reads, reads_before);
    check_kept_alpha(test, FIGUREFILE_TOO_BIG, 0u, 40000u);
    figurefilekit_link(0);
    figurefilekit_looks(2);
    check_kept_alpha(test, FIGUREFILE_NOT_PLAIN, 0u, 50000u);
    figurefilekit_move(0, table_carriage);
    figurefilekit_looks(2);
    check_kept_alpha(test, FIGUREFILE_BAD_BYTE, 1u, 60000u);
    figurefilekit_move(0, table_bravo);
    figurefilekit_looks(2);
    CHECK_EQ_U64(test, (uint64_t)figurefilekit_report(0).state, (uint64_t)FIGUREFILE_GOOD);
    CHECK_EQ_U64(test, figurefilekit_last.count, 2u);
}

static void t_what_cannot_be_opened_is_tried_again(ctest_t *test) {
    figurefile_report report;
    CHECK(test, figurefilekit_begin(1));
    figurefilekit_move(0, table_alpha);
    figurefilekit_refuse_read(0, -EIO);
    figurefilekit_looks(4);
    report = figurefilekit_report(0);
    CHECK_EQ_U64(test, figurefilekit_reads, 2u);
    CHECK_EQ_U64(test, (uint64_t)report.state, (uint64_t)FIGUREFILE_REFUSED);
    CHECK_EQ_U64(test, (uint64_t)report.fault.refusal, (uint64_t)FIGUREFILE_CANNOT_OPEN);
    figurefilekit_refuse_read(0, 0);
    figurefilekit_looks(2);
    CHECK_EQ_U64(test, figurefilekit_reads, 3u);
    CHECK_EQ_U64(test, figurefilekit_last.count, 1u);
    CHECK_EQ_U64(test, (uint64_t)figurefilekit_report(0).state, (uint64_t)FIGUREFILE_GOOD);
}

static void t_it_looks_every_five_seconds(ctest_t *test) {
    drv driver;
    CHECK(test, figurefilekit_begin(1));
    figurefilekit_move(0, table_alpha);
    driver = figurefile_driver(&figurefilekit_files);
    CHECK_EQ_U64(test, driver.ops->idle_ms(driver.self), 0u);
    driver.ops->turn(driver.self, NULL);
    CHECK_EQ_U64(test, driver.ops->idle_ms(driver.self), 5000u);
    figurefilekit_pass(4999u);
    driver.ops->turn(driver.self, NULL);
    CHECK_EQ_U64(test, driver.ops->idle_ms(driver.self), 1u);
    CHECK_EQ_U64(test, figurefilekit_reads, 0u);
    figurefilekit_pass(1u);
    CHECK_EQ_U64(test, driver.ops->idle_ms(driver.self), 0u);
    driver.ops->turn(driver.self, NULL);
    CHECK_EQ_U64(test, figurefilekit_reads, 1u);
    CHECK_EQ_U64(test, figurefilekit_last.count, 1u);
}

static figurefile_state expected_eight_state(uint32_t file) {
    if (file == 3u) return FIGUREFILE_GONE;
    if (file == 5u) return FIGUREFILE_REFUSED;
    return FIGUREFILE_GOOD;
}

static void check_out_of_range_report(ctest_t *test) {
    figurefile_report report = figurefilekit_report(FIGUREFILE_FILES);
    CHECK_EQ_U64(test, (uint64_t)report.state, (uint64_t)FIGUREFILE_NOT_KNOWN);
    CHECK_EQ_U64(test, (uint64_t)report.fault.refusal, (uint64_t)FIGUREFILE_FINE);
    CHECK_EQ_U64(test, report.fault.line, 0u);
    CHECK(test, report.rows == 0u && !report.has_rows && !report.age_known);
    CHECK(test, report.written_ms == 0 && report.age_ms == 0u);
}

static void t_eight_files_each_for_itself(ctest_t *test) {
    CHECK(test, figurefilekit_begin(FIGUREFILE_FILES));
    for (uint32_t file = 0; file < FIGUREFILE_FILES; file++) {
        if (file == 3u) continue;
        figurefilekit_move(file, file == 5u ? table_half : table_alpha);
    }
    figurefilekit_looks(2);
    CHECK_EQ_U64(test, figurefilekit_last.count, 6u);
    CHECK_EQ_U64(test, figurefilekit_last.file, 7u);
    for (uint32_t file = 0; file < FIGUREFILE_FILES; file++) {
        CHECK_EQ_U64(test, (uint64_t)figurefilekit_report(file).state, (uint64_t)expected_eight_state(file));
    }
    check_out_of_range_report(test);
}

static void check_refused_config(ctest_t *test, const figurefile_config *config) {
    CHECK(test, !figurefile_init(&figurefilekit_files, config));
    figurefile_turn(&figurefilekit_files);
    CHECK_EQ_U64(test, figurefilekit_reads, 0u);
    CHECK_EQ_U64(test, figurefilekit_last.count, 0u);
}

static void check_bad_ports(ctest_t *test, const figurefile_config *base) {
    figurefile_sys bad_see = {NULL, base->sys->read};
    figurefile_sys bad_read = {base->sys->see, NULL};
    ports_clock_ops_t no_mono = {NULL};
    ports_wall_ops_t no_wall = {NULL};
    figurefile_config config = *base;
    config.sys = NULL;
    check_refused_config(test, &config);
    config = *base;
    config.sys = &bad_see;
    check_refused_config(test, &config);
    config = *base;
    config.sys = &bad_read;
    check_refused_config(test, &config);
    config = *base;
    config.take = NULL;
    check_refused_config(test, &config);
    config = *base;
    config.mono.ops = NULL;
    check_refused_config(test, &config);
    config = *base;
    config.mono.ops = &no_mono;
    check_refused_config(test, &config);
    config = *base;
    config.wall.ops = NULL;
    check_refused_config(test, &config);
    config = *base;
    config.wall.ops = &no_wall;
    check_refused_config(test, &config);
}

static void check_bad_counts(ctest_t *test, const figurefile_config *base) {
    figurefile_config config = *base;
    config.places = NULL;
    check_refused_config(test, &config);
    config = *base;
    config.count = 0u;
    check_refused_config(test, &config);
    config = *base;
    config.count = FIGUREFILE_FILES + 1u;
    check_refused_config(test, &config);
}

static void check_bad_places(ctest_t *test, const figurefile_config *base) {
    figurefile_place pair[2];
    figurefile_config config = *base;
    check_bad_counts(test, base);
    memset(long_name, 'n', sizeof long_name - 1u);
    memset(long_address, 'a', sizeof long_address - 1u);
    long_address[0] = '/';
    pair[0] = (figurefile_place){{.ptr = "", .len = 0u}, {.ptr = "/a", .len = 2u}};
    config.places = pair;
    check_refused_config(test, &config);
    pair[0].name = (core_str_t){.ptr = long_name, .len = FIGUREFILE_NAME_BYTES + 1u};
    check_refused_config(test, &config);
    pair[0] = (figurefile_place){{.ptr = "a\0b", .len = 3u}, {.ptr = "/a", .len = 2u}};
    check_refused_config(test, &config);
    pair[0] = (figurefile_place){{.ptr = "ok", .len = 2u}, {.ptr = "rel", .len = 3u}};
    check_refused_config(test, &config);
    pair[0].address = (core_str_t){.ptr = long_address, .len = FIGUREFILE_ADDRESS_BYTES + 1u};
    check_refused_config(test, &config);
    pair[0].address = (core_str_t){.ptr = "/a\0b", .len = 4u};
    check_refused_config(test, &config);
    pair[0] = (figurefile_place){{.ptr = "dup", .len = 3u}, {.ptr = "/a", .len = 2u}};
    pair[1] = (figurefile_place){{.ptr = "dup", .len = 3u}, {.ptr = "/b", .len = 2u}};
    config.count = 2u;
    check_refused_config(test, &config);
}

static void t_wrong_settings_are_refused(ctest_t *test) {
    figurefile_place edge = {{.ptr = long_name, .len = FIGUREFILE_NAME_BYTES}, {.ptr = long_address, .len = FIGUREFILE_ADDRESS_BYTES}};
    figurefile_config base;
    figurefilekit_reset();
    base = figurefilekit_config(1);
    CHECK(test, !figurefile_init(NULL, &base));
    check_refused_config(test, NULL);
    check_bad_ports(test, &base);
    check_bad_places(test, &base);
    base.places = &edge;
    CHECK(test, figurefile_init(&figurefilekit_files, &base));
}

CTEST_SUITE("figurefile",
            {"a_whole_file_is_given_once", t_a_whole_file_is_given_once},
            {"a_half_written_file_is_never_shown", t_a_half_written_file_is_never_shown},
            {"a_half_line_waits", t_a_half_line_waits},
            {"gone_is_not_empty", t_gone_is_not_empty},
            {"the_same_file_comes_back", t_the_same_file_comes_back},
            {"an_old_file_has_its_age", t_an_old_file_has_its_age},
            {"what_is_refused_leaves_the_last_rows", t_what_is_refused_leaves_the_last_rows},
            {"what_cannot_be_opened_is_tried_again", t_what_cannot_be_opened_is_tried_again},
            {"it_looks_every_five_seconds", t_it_looks_every_five_seconds},
            {"eight_files_each_for_itself", t_eight_files_each_for_itself},
            {"wrong_settings_are_refused", t_wrong_settings_are_refused})
