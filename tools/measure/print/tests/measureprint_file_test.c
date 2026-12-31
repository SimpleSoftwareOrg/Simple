#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/measure/print/tests/measureprint_kit.h"

enum {
    CUT_FULL_BYTES = 864,
    CUT_GROUP_ONE = 448,
    CUT_GROUP_TWO = 712,
    LARGE_RAW_BYTES = 65480,
    LARGE_MACHINE_LAST = 816,
    LARGE_OUTPUT_FLOOR = 262144
};

static const int64_t real_noon_ms = INT64_C(1767268800000);

static char file_full[4096];
static measurefile file_writer;

static uint32_t count_lines(const char *text) {
    uint32_t count = 0;
    for (size_t index = 0; text[index] != '\0'; index++) {
        if (text[index] == '\n') count++;
    }
    return count;
}

static void add_step(uint32_t source, uint64_t number) {
    measure_step step = {.source = source, .system = 1, .steps = 1};
    measureprint_kit_add(&measure_step_entry, number, &step);
}

static void build_three_groups(void) {
    measureprint_kit_begin();
    measureprint_kit_source(7, 1, core_str_from_cstr("hub"));
    add_step(7, 2);
    add_step(7, 3);
    measureprint_kit_commit();
    add_step(7, 4);
    add_step(7, 5);
    measureprint_kit_commit();
    add_step(7, 6);
    measureprint_kit_commit();
}

static void t_a_record_of_an_unknown_source_is_an_error(ctest_t *test) {
    const char *text;
    measureprint_kit_begin();
    measureprint_kit_source(7, 1, core_str_from_cstr("hub"));
    add_step(7, 2);
    add_step(8, 3);
    measureprint_kit_commit();
    CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_E_SOURCE);
    text = measureprint_kit_text();
    CHECK_EQ_U64(test, count_lines(text), 2);
    CHECK(test, strstr(text, "\t7\t") != NULL);
    CHECK(test, strstr(text, "\t8\t") == NULL);
}

static void t_a_source_told_too_late_is_unknown(ctest_t *test) {
    measureprint_kit_begin();
    add_step(7, 1);
    measureprint_kit_source(7, 2, core_str_from_cstr("hub"));
    measureprint_kit_commit();
    CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_E_SOURCE);
    CHECK_EQ_U64(test, count_lines(measureprint_kit_text()), 1);
}

static void t_another_kind_does_not_disturb(ctest_t *test) {
    measure_wire wire = {.source = 8, .connection = 1, .line = 1, .system = 1, .way = 1};
    measureprint_kit_begin();
    measureprint_kit_source(7, 1, core_str_from_cstr("hub"));
    measureprint_kit_add(&measure_wire_entry, 2, &wire);
    add_step(7, 3);
    measureprint_kit_commit();
    CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_GOOD);
    CHECK_EQ_U64(test, count_lines(measureprint_kit_text()), 2);
}

static void check_cut(ctest_t *test, uint64_t bytes) {
    measureprint_rc result;
    const char *text;
    measureprint_kit_cut(bytes);
    result = measureprint_kit_run("step", 0);
    text = measureprint_kit_text();
    if (bytes < RAWFILE_HEADER_BYTES) {
        CHECK_EQ_I64(test, result, MEASUREPRINT_E_FILE);
        CHECK_EQ_STR(test, text, "");
        return;
    }
    CHECK_EQ_I64(test, result, MEASUREPRINT_GOOD);
    CHECK(test, strncmp(text, file_full, strlen(text)) == 0);
    if (bytes < CUT_GROUP_ONE) CHECK_EQ_U64(test, count_lines(text), 1);
    if (bytes >= CUT_GROUP_ONE && bytes < CUT_GROUP_TWO) CHECK_EQ_U64(test, count_lines(text), 3);
    if (bytes >= CUT_GROUP_TWO) CHECK_EQ_U64(test, count_lines(text), 5);
}

static void t_a_cut_file_gives_the_beginning(ctest_t *test) {
    build_three_groups();
    CHECK_EQ_U64(test, measureprint_kit_size(), CUT_FULL_BYTES);
    CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_GOOD);
    CHECK_EQ_U64(test, count_lines(measureprint_kit_text()), 6);
    CHECK(test, strlen(measureprint_kit_text()) < sizeof file_full);
    strcpy(file_full, measureprint_kit_text());
    for (uint64_t bytes = CUT_FULL_BYTES; bytes > 0u; bytes--) {
        check_cut(test, bytes - 1u);
    }
}

static void t_a_flipped_bit_is_no_row(ctest_t *test) {
    build_three_groups();
    measureprint_kit_flip(100);
    CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_E_FILE);
    CHECK_EQ_STR(test, measureprint_kit_text(), "");
    build_three_groups();
    measureprint_kit_flip(500);
    CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_E_FILE);
    CHECK_EQ_STR(test, measureprint_kit_text(), "");
}

static void t_rows_after_a_number(ctest_t *test) {
    static const uint64_t afters[] = {0, 3, 4, 9, UINT64_MAX};
    static const uint32_t lines[] = {5, 3, 3, 1, 1};
    measureprint_kit_begin();
    measureprint_kit_source(7, 1, core_str_from_cstr("hub"));
    add_step(7, 2);
    add_step(7, 3);
    add_step(7, 5);
    add_step(7, 9);
    measureprint_kit_commit();
    for (size_t index = 0; index < sizeof afters / sizeof afters[0]; index++) {
        CHECK_EQ_I64(test, measureprint_kit_run("step", afters[index]), MEASUREPRINT_GOOD);
        CHECK_EQ_U64(test, count_lines(measureprint_kit_text()), lines[index]);
    }
}

static void t_the_file_s_own_loss_is_always_told(ctest_t *test) {
    measure_lost lost = {.source = 7, .stage = 1, .dropped = 1, .total = 1};
    measureprint_kit_begin();
    measureprint_kit_source(7, 100, core_str_from_cstr("hub"));
    measureprint_kit_add(&measure_lost_entry, 101, &lost);
    measureprint_kit_put(MEASUREFILE_OWN, MEASUREFILE_FIRST_KIND + 9u, 1, (ev_bytes){(const unsigned char *)&lost, sizeof lost, 0});
    measureprint_kit_commit();
    CHECK_EQ_I64(test, measureprint_kit_run("lost", 101), MEASUREPRINT_GOOD);
    CHECK_EQ_U64(test, count_lines(measureprint_kit_text()), 2);
    CHECK(test, strstr(measureprint_kit_text(), "\n5\t2\t1\t") != NULL);
}

static void t_a_closed_file_counts_its_own_numbers(ctest_t *test) {
    measure_closed closed = {.source = 7, .records = 2};
    measureprint_kit_begin();
    measureprint_kit_source(7, 100, core_str_from_cstr("hub"));
    measureprint_kit_add(&measure_closed_entry, 4, &closed);
    measureprint_kit_commit();
    CHECK_EQ_I64(test, measureprint_kit_run("closed", 3), MEASUREPRINT_GOOD);
    CHECK_EQ_U64(test, count_lines(measureprint_kit_text()), 2);
    CHECK_EQ_I64(test, measureprint_kit_run("closed", 4), MEASUREPRINT_GOOD);
    CHECK_EQ_U64(test, count_lines(measureprint_kit_text()), 1);
}

static void t_a_foreign_file_is_refused(ctest_t *test) {
    static const uint16_t systems[] = {3, 1, 1, 1};
    static const uint16_t kinds[] = {MEASUREFILE_FIRST_KIND + 2u, 1, MEASUREFILE_FIRST_KIND - 1u, MEASUREFILE_FIRST_KIND + EV_SCOPE_KINDS};
    measure_step step = {.source = 7, .system = 1, .steps = 1};
    for (size_t index = 0; index < sizeof systems / sizeof systems[0]; index++) {
        measureprint_kit_begin();
        measureprint_kit_source(7, 1, core_str_from_cstr("hub"));
        measureprint_kit_put(systems[index], kinds[index], 2, (ev_bytes){(const unsigned char *)&step, sizeof step, 0});
        measureprint_kit_commit();
        CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_E_DAMAGED);
    }
}

static void t_a_kind_of_tomorrow_is_passed_over(ctest_t *test) {
    unsigned char zero[8] = {0};
    measureprint_kit_begin();
    measureprint_kit_source(7, 1, core_str_from_cstr("hub"));
    measureprint_kit_put(MEASUREFILE_SAID, MEASUREFILE_FIRST_KIND + 11u, 2, (ev_bytes){zero, sizeof zero, 0});
    add_step(7, 3);
    measureprint_kit_commit();
    CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_GOOD);
    CHECK_EQ_U64(test, count_lines(measureprint_kit_text()), 2);
}

static void t_a_bad_value_is_an_error(ctest_t *test) {
    measure_step bad = {.source = 7, .system = 1, .steps = 0};
    measureprint_kit_begin();
    measureprint_kit_source(7, 1, core_str_from_cstr("hub"));
    measureprint_kit_put(MEASUREFILE_SAID, MEASUREFILE_FIRST_KIND + 2u, 2, (ev_bytes){(const unsigned char *)&bad, sizeof bad, 0});
    measureprint_kit_commit();
    CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_E_DAMAGED);
    CHECK_EQ_I64(test, measureprint_kit_run("wire", 0), MEASUREPRINT_GOOD);
    measureprint_kit_begin();
    measureprint_kit_source(7, 1, core_str_from_cstr("hub"));
    measureprint_kit_put(MEASUREFILE_SAID, MEASUREFILE_FIRST_KIND + 2u, 2, (ev_bytes){(const unsigned char *)&bad, sizeof bad - 1u, 0});
    measureprint_kit_commit();
    CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_E_DAMAGED);
    CHECK_EQ_I64(test, measureprint_kit_run("wire", 0), MEASUREPRINT_GOOD);
}

static void t_only_so_many_sources(ctest_t *test) {
    measureprint_kit_begin();
    for (uint32_t source = 1; source <= MEASUREPRINT_SOURCES; source++) {
        measureprint_kit_source(source, source, core_str_from_cstr("hub"));
        if (source % 200u == 0u) measureprint_kit_commit();
    }
    measureprint_kit_source(1, MEASUREPRINT_SOURCES + 1u, core_str_from_cstr("hub"));
    add_step(MEASUREPRINT_SOURCES, MEASUREPRINT_SOURCES + 2u);
    measureprint_kit_commit();
    CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_GOOD);
    CHECK_EQ_U64(test, count_lines(measureprint_kit_text()), 2);
    measureprint_kit_begin();
    for (uint32_t source = 1; source <= MEASUREPRINT_SOURCES; source++) {
        measureprint_kit_source(source, source, core_str_from_cstr("hub"));
        if (source % 200u == 0u) measureprint_kit_commit();
    }
    measureprint_kit_source(1, MEASUREPRINT_SOURCES + 1u, core_str_from_cstr("hub"));
    measureprint_kit_source(MEASUREPRINT_SOURCES + 1u, MEASUREPRINT_SOURCES + 2u, core_str_from_cstr("hub"));
    measureprint_kit_commit();
    CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_E_ROOM);
}

static void t_wrong_words_and_missing_files(ctest_t *test) {
    static const char *const bad_kinds[] = {"steps", "measure.step", ""};
    unsigned char zeros[RAWFILE_HEADER_BYTES] = {0};
    ports_kfs_t port;
    measureprint_kit_begin();
    measureprint_kit_commit();
    for (size_t index = 0; index < sizeof bad_kinds / sizeof bad_kinds[0]; index++) {
        CHECK_EQ_I64(test, measureprint_kit_run(bad_kinds[index], 0), MEASUREPRINT_E_KIND);
        CHECK_EQ_STR(test, measureprint_kit_text(), "");
    }
    measureprint_kit_name("n.raw");
    CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_E_FILE);
    CHECK_EQ_STR(test, measureprint_kit_text(), "");
    port = measureprint_kit_folder();
    CHECK_EQ_I64(test, port.ops->replace(port.ctx, core_str_from_cstr("z.raw"), (ports_bytes_t){zeros, sizeof zeros}, RAWFILE_FILE_MODE), PORTS_KFS_OK);
    measureprint_kit_name("z.raw");
    CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_E_FILE);
    CHECK_EQ_STR(test, measureprint_kit_text(), "");
}

static void t_a_broken_output_is_told(ctest_t *test) {
    measureprint_kit_begin();
    measureprint_kit_source(7, 1, core_str_from_cstr("hub"));
    add_step(7, 2);
    add_step(7, 3);
    measureprint_kit_commit();
    for (uint32_t write = 1; write <= 3u; write++) {
        measureprint_kit_refuse(write);
        CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_E_OUTPUT);
    }
}

static void t_a_large_raw_file_fits_the_kit_output(ctest_t *test) {
    char label[MEASURE_LABEL_MOST] = {0};
    measure_machine machine = {.source = 7, .fold = 1};
    const char *text;
    measureprint_kit_begin();
    measureprint_kit_source(7, 1, (core_str_t){label, sizeof label});
    for (uint64_t number = 2; number <= LARGE_MACHINE_LAST; number++) {
        measureprint_kit_add(&measure_machine_entry, number, &machine);
    }
    measureprint_kit_commit();
    CHECK_EQ_U64(test, measureprint_kit_size(), LARGE_RAW_BYTES);
    CHECK_EQ_I64(test, measureprint_kit_run("machine", 0), MEASUREPRINT_GOOD);
    text = measureprint_kit_text();
    CHECK_EQ_U64(test, count_lines(text), LARGE_MACHINE_LAST);
    CHECK(test, strlen(text) > LARGE_OUTPUT_FLOOR);
}

static void t_a_file_of_the_real_writer_is_read(ctest_t *test) {
    unsigned char payload[sizeof(measure_source) + 3u];
    measure_source told = {.source = 7, .machine = 3, .starts = 5, .label_bytes = 3};
    measure_step step = {.source = 7, .system = 1, .steps = 1};
    measurefile_settings settings;
    ev_head head;
    measureprint_kit_begin();
    settings = (measurefile_settings){
        .folder = measureprint_kit_folder(), .random = measureprint_kit_random(), .hours = 48, .bytes_most = UINT64_MAX, .bytes_free = 0,
    };
    measurefile_open(&file_writer, &settings, real_noon_ms);
    measurefile_turn(&file_writer, real_noon_ms);
    memcpy(payload, &told, sizeof told);
    memcpy(payload + sizeof told, "hub", 3);
    head = (ev_head){.len = sizeof payload, .kind = measurefile_kind(&measure_source_entry), .seq = 1, .time_us = real_noon_ms * 1000LL};
    measurefile_add(&file_writer, &head, payload);
    head = (ev_head){.len = sizeof step, .kind = measurefile_kind(&measure_step_entry), .seq = 2, .time_us = real_noon_ms * 1000LL};
    measurefile_add(&file_writer, &head, (const unsigned char *)&step);
    head.seq = 3;
    measurefile_add(&file_writer, &head, (const unsigned char *)&step);
    measurefile_close(&file_writer);
    measureprint_kit_name("m-20260101T120000-1.raw");
    CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_GOOD);
    CHECK_EQ_U64(test, count_lines(measureprint_kit_text()), 3);
    CHECK_EQ_I64(test, measureprint_kit_run("closed", 0), MEASUREPRINT_GOOD);
    CHECK(test, strstr(measureprint_kit_text(), "\n5\t2\t1\t1767268800000000\t3\thub\t\t7\t3\n") != NULL);
}

CTEST_SUITE("measureprint_file",
            {"a_record_of_an_unknown_source_is_an_error", t_a_record_of_an_unknown_source_is_an_error},
            {"a_source_told_too_late_is_unknown", t_a_source_told_too_late_is_unknown},
            {"another_kind_does_not_disturb", t_another_kind_does_not_disturb},
            {"a_cut_file_gives_the_beginning", t_a_cut_file_gives_the_beginning},
            {"a_flipped_bit_is_no_row", t_a_flipped_bit_is_no_row},
            {"rows_after_a_number", t_rows_after_a_number},
            {"the_file_s_own_loss_is_always_told", t_the_file_s_own_loss_is_always_told},
            {"a_closed_file_counts_its_own_numbers", t_a_closed_file_counts_its_own_numbers},
            {"a_foreign_file_is_refused", t_a_foreign_file_is_refused},
            {"a_kind_of_tomorrow_is_passed_over", t_a_kind_of_tomorrow_is_passed_over},
            {"a_bad_value_is_an_error", t_a_bad_value_is_an_error},
            {"only_so_many_sources", t_only_so_many_sources},
            {"wrong_words_and_missing_files", t_wrong_words_and_missing_files},
            {"a_broken_output_is_told", t_a_broken_output_is_told},
            {"a_large_raw_file_fits_the_kit_output", t_a_large_raw_file_fits_the_kit_output},
            {"a_file_of_the_real_writer_is_read", t_a_file_of_the_real_writer_is_read})
