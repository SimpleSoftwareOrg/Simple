#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/factory/disk_rows/disk_rows.h"
#include "ctest/ctest.h"

static const disk_rows_spec base_spec = {.disk = "/srv/bin/factory-disk", .work = "/srv/work", .roots = NULL};
static const char marker[] = "zzqxmarker";
static disk_rows rows;
static disk_watch_args_t parsed;
static char list_buf[1024];
static char long_setting[DISK_ROWS_ROOTS_MAX + 2];
static char work_buf[DISK_WATCH_PATH_MAX + 2];
static char beside_buf[64];
static char prog_word[] = "factory-disk";
static char sec_word[] = "60";
static char *argv_buf[16];
static char word_copies[DISK_ROWS_TEMPLATES_MAX][DISK_ROWS_ROOTS_MAX + 1];

static bool parse_row_with(const procd_program *row, char *sec_text, char *list_text) {
    int32_t count = 1;
    argv_buf[0] = prog_word;
    for (uint32_t idx = 0; idx < row->template_count; idx++) {
        if (row->templates[idx].slot == PROCD_SLOT_UINT) {
            argv_buf[count] = sec_text;
        } else if (row->templates[idx].slot == PROCD_SLOT_IDENT) {
            argv_buf[count] = list_text;
        } else {
            size_t len = strlen(row->templates[idx].prefix);
            memcpy(word_copies[idx], row->templates[idx].prefix, len + 1u);
            argv_buf[count] = word_copies[idx];
        }
        count++;
    }
    return disk_watch_cli_parse(count, argv_buf, &parsed);
}

static bool refusal_is_clean(disk_rows_err err, const char *needle) {
    const char *text = disk_rows_refusal_text(err);
    if (text == NULL || strstr(text, "FACTORY_DISK_ROOTS") == NULL) {
        return false;
    }
    return strstr(text, needle) == NULL;
}

static bool refusal_hides_value(const char *roots) {
    disk_rows_spec spec = base_spec;
    spec.roots = roots;
    if (disk_rows_build(&spec, &rows) || rows.row.template_count != 0u) {
        return false;
    }
    return refusal_is_clean(rows.err, marker);
}

static void build_list_of_32(void) {
    size_t pos = 0;
    for (uint32_t idx = 0; idx < DISK_WATCH_ITEM_MAX; idx++) {
        int wrote;
        if (idx > 0u) {
            list_buf[pos] = '.';
            pos++;
        }
        wrote = snprintf(list_buf + pos, sizeof list_buf - pos, "%u-%016x-60",
                         (unsigned)(idx % DISK_WATCH_ROOT_MAX), (unsigned)(idx + 1u));
        pos += (size_t)wrote;
    }
    list_buf[pos] = '\0';
}

static void fill_setting_len(size_t target_len) {
    size_t pos = 0;
    const char head[] = "/srv/disk:50:1";
    size_t head_len = sizeof head - 1u;
    memcpy(long_setting, head, head_len);
    pos = head_len;
    for (uint32_t idx = 0; idx < 15u; idx++) {
        long_setting[pos] = ':';
        long_setting[pos + 1u] = '-';
        memset(long_setting + pos + 2u, 'a', DISK_WATCH_NAME_MAX);
        long_setting[pos + 2u] = (char)('a' + (int)idx);
        pos += 2u + DISK_WATCH_NAME_MAX;
    }
    long_setting[pos] = ':';
    long_setting[pos + 1u] = '-';
    pos += 2u;
    memset(long_setting + pos, 'z', target_len - pos);
    long_setting[target_len] = '\0';
}

static bool own_roots_match(const procd_program *row) {
    return strcmp(row->templates[0].prefix, "watch") == 0 &&
           row->templates[1].slot == PROCD_SLOT_UINT &&
           row->templates[2].slot == PROCD_SLOT_IDENT &&
           strcmp(row->templates[3].prefix, "/srv/work:0:1") == 0 &&
           strcmp(row->templates[4].prefix, "/srv/work/runs:0:1") == 0 &&
           strcmp(row->templates[5].prefix, "/srv/work/cache:0:1") == 0;
}

static uint32_t request_slot_count(const procd_program *row) {
    uint32_t from_req = 0;
    for (uint32_t idx = 0; idx < row->template_count; idx++) {
        if (row->templates[idx].source != PROCD_FROM_REQUEST) {
            return UINT32_MAX;
        }
        if (row->templates[idx].slot != PROCD_SLOT_NONE) {
            from_req++;
        }
    }
    return from_req;
}

static void t_the_words_without_a_setting_and_with_two_roots(ctest_t *test) {
    disk_rows_spec spec = base_spec;
    CHECK_EQ_U64(test, DISK_ROWS_ROOT_WORK, 0u);
    CHECK_EQ_U64(test, DISK_ROWS_ROOT_RUNS, 1u);
    CHECK_EQ_U64(test, DISK_ROWS_ROOT_CACHE, 2u);
    CHECK(test, disk_rows_build(&spec, &rows));
    CHECK_EQ_STR(test, rows.row.name, "factory-disk-watch");
    CHECK_EQ_STR(test, rows.row.path, "/srv/bin/factory-disk");
    CHECK_EQ_U64(test, rows.row.env_count, 1u);
    CHECK_EQ_STR(test, rows.row.environment[0], "LC_ALL=C");
    CHECK_EQ_U64(test, rows.row.template_count, 6u);
    CHECK(test, own_roots_match(&rows.row));
    CHECK_EQ_U64(test, request_slot_count(&rows.row), 2u);
    spec.roots = "";
    CHECK(test, disk_rows_build(&spec, &rows));
    CHECK_EQ_U64(test, rows.row.template_count, 6u);
    spec.roots = "/srv/disk:50:1:mount:-private,/srv/other:20:0";
    CHECK(test, disk_rows_build(&spec, &rows));
    CHECK_EQ_U64(test, rows.row.template_count, 8u);
    CHECK_EQ_STR(test, rows.row.templates[6].prefix, "/srv/disk:50:1:mount:-private");
    CHECK_EQ_STR(test, rows.row.templates[7].prefix, "/srv/other:20:0");
    CHECK_EQ_U64(test, request_slot_count(&rows.row), 2u);
}

static void t_cli_parse_takes_the_row_with_32_items(ctest_t *test) {
    disk_rows_spec spec = base_spec;
    spec.roots = "/srv/r3:1:0,/srv/r4:2:0,/srv/r5:3:0,/srv/r6:4:0,/srv/r7:5:0";
    build_list_of_32();
    CHECK(test, disk_rows_build(&spec, &rows));
    CHECK_EQ_U64(test, rows.row.template_count, 11u);
    CHECK(test, parse_row_with(&rows.row, sec_word, list_buf));
    CHECK_EQ_U64(test, parsed.item_count, 32u);
    CHECK_EQ_U64(test, parsed.root_count, 8u);
}

static void t_a_left_out_folder_reaches_the_program_unchanged(ctest_t *test) {
    disk_rows_spec spec = base_spec;
    static char none_word[] = "none";
    spec.roots = "/srv/disk:50:1:!private";
    CHECK(test, disk_rows_build(&spec, &rows));
    CHECK_EQ_STR(test, rows.row.templates[6].prefix, "/srv/disk:50:1:!private");
    CHECK(test, parse_row_with(&rows.row, sec_word, none_word));
    CHECK(test, disk_watch_is_left_out(&parsed, 3u, "private", 7u));
    CHECK(test, !disk_watch_is_hidden(&parsed, 3u, "private", 7u));
}

static void t_five_roots_taken_and_six_refused(ctest_t *test) {
    disk_rows_spec spec = base_spec;
    spec.roots = "/srv/r3:1:0,/srv/r4:2:0,/srv/r5:3:0,/srv/r6:4:0,/srv/r7:5:0";
    CHECK(test, disk_rows_build(&spec, &rows));
    CHECK_EQ_U64(test, rows.row.template_count, 11u);
    CHECK(test, refusal_hides_value("/srv/zzqxmarker-1:1:0,/srv/r4:2:0,/srv/r5:3:0,/srv/r6:4:0,/srv/r7:5:0,/srv/r8:6:0"));
    CHECK_EQ_U64(test, rows.err, DISK_ROWS_ERR_ROOTS_COUNT);
}

static bool bad_case_matches(const char *roots, disk_rows_err expected) {
    return refusal_hides_value(roots) && rows.err == expected;
}

static void t_bad_settings_are_refused_without_echo(ctest_t *test) {
    static const char *const empty_cases[] = {"/srv/zzqxmarker:1:0,,/srv/other:1:0", ",/srv/zzqxmarker:1:0",
                                              "/srv/zzqxmarker:1:0,", ","};
    static const char *const word_cases[] = {"zzqxmarker/rel:1:0", "/srv/zzqxmarker:1:2",
                                             "/srv/zzqxmarker:1:0:bogus", "/srv/zzqx\tmarker:1:0"};
    static const char *const dup_cases[] = {"/srv/zzqxmarker:1:0,/srv/zzqxmarker:2:1", "/srv/work:0:1",
                                            "/srv/work/runs:0:1", "/srv/work/cache:0:1"};
    disk_rows_spec spec = base_spec;
    for (uint32_t idx = 0; idx < sizeof empty_cases / sizeof empty_cases[0]; idx++) {
        CHECK(test, bad_case_matches(empty_cases[idx], DISK_ROWS_ERR_ROOTS_EMPTY));
    }
    for (uint32_t idx = 0; idx < sizeof word_cases / sizeof word_cases[0]; idx++) {
        CHECK(test, bad_case_matches(word_cases[idx], DISK_ROWS_ERR_ROOTS_WORD));
    }
    for (uint32_t idx = 0; idx < sizeof dup_cases / sizeof dup_cases[0]; idx++) {
        CHECK(test, bad_case_matches(dup_cases[idx], DISK_ROWS_ERR_ROOTS_DUP));
    }
    CHECK(test, !disk_rows_build(NULL, &rows));
    CHECK(test, !disk_rows_build(&spec, NULL));
    spec.disk = "factory-disk";
    CHECK(test, !disk_rows_build(&spec, &rows));
}

static void t_the_setting_length_boundary(ctest_t *test) {
    disk_rows_spec spec = base_spec;
    fill_setting_len(DISK_ROWS_ROOTS_MAX);
    spec.roots = long_setting;
    CHECK(test, disk_rows_build(&spec, &rows));
    fill_setting_len(DISK_ROWS_ROOTS_MAX + 1u);
    spec.roots = long_setting;
    CHECK(test, !disk_rows_build(&spec, &rows));
    CHECK_EQ_U64(test, rows.err, DISK_ROWS_ERR_ROOTS_LEN);
    CHECK(test, refusal_is_clean(rows.err, "zzzzz"));
}

static void t_the_work_dir_length_boundary(ctest_t *test) {
    static char none_word[] = "none";
    disk_rows_spec spec = base_spec;
    const char *text;
    memset(work_buf, 'w', DISK_ROWS_WORK_MAX);
    work_buf[0] = '/';
    work_buf[DISK_ROWS_WORK_MAX] = '\0';
    spec.work = work_buf;
    spec.roots = "/srv/disk:50:1";
    CHECK(test, disk_rows_build(&spec, &rows));
    spec.roots = NULL;
    work_buf[DISK_ROWS_WORK_MAX] = 'w';
    work_buf[DISK_ROWS_WORK_MAX + 1u] = '\0';
    CHECK(test, disk_rows_build(&spec, &rows));
    CHECK_EQ_U64(test, rows.row.template_count, DISK_ROWS_FIXED_HEAD);
    CHECK(test, !parse_row_with(&rows.row, sec_word, none_word));
    spec.roots = "/srv/disk:50:1";
    CHECK(test, !disk_rows_build(&spec, &rows));
    CHECK_EQ_U64(test, rows.err, DISK_ROWS_ERR_WORK_LEN);
    text = disk_rows_refusal_text(rows.err);
    CHECK(test, text != NULL && strstr(text, "--dir") != NULL && strstr(text, "53") != NULL);
}

static void t_beside_finds_factory_disk(ctest_t *test) {
    char exact[sizeof "/srv/bin/factory-disk"];
    CHECK(test, disk_rows_beside("/srv/bin/factory-scan", beside_buf, sizeof beside_buf));
    CHECK_EQ_STR(test, beside_buf, "/srv/bin/factory-disk");
    CHECK(test, disk_rows_beside("/factory-scan", beside_buf, sizeof beside_buf));
    CHECK_EQ_STR(test, beside_buf, "/factory-disk");
    CHECK(test, !disk_rows_beside("factory-scan", beside_buf, sizeof beside_buf));
    CHECK(test, !disk_rows_beside(NULL, beside_buf, sizeof beside_buf));
    CHECK(test, !disk_rows_beside("/srv/bin/factory-scan", NULL, sizeof beside_buf));
    CHECK(test, !disk_rows_beside("/srv/bin/factory-scan", exact, sizeof exact - 1u));
    CHECK(test, disk_rows_beside("/srv/bin/factory-scan", exact, sizeof exact));
    CHECK_EQ_STR(test, exact, "/srv/bin/factory-disk");
}

CTEST_SUITE("disk_rows",
            {"the_words_without_a_setting_and_with_two_roots", t_the_words_without_a_setting_and_with_two_roots},
            {"cli_parse_takes_the_row_with_32_items", t_cli_parse_takes_the_row_with_32_items},
            {"a_left_out_folder_reaches_the_program_unchanged", t_a_left_out_folder_reaches_the_program_unchanged},
            {"five_roots_taken_and_six_refused", t_five_roots_taken_and_six_refused},
            {"bad_settings_are_refused_without_echo", t_bad_settings_are_refused_without_echo},
            {"the_setting_length_boundary", t_the_setting_length_boundary},
            {"the_work_dir_length_boundary", t_the_work_dir_length_boundary},
            {"beside_finds_factory_disk", t_beside_finds_factory_disk})
