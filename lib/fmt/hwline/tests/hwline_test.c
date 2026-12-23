#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/hwline/hwline.h"

static char test_room[HWLINE_LONGEST];
static char test_text[HWLINE_LONGEST + 1];
static hwline test_line;
static hwline test_parsed;
static hwline test_zero;
static core_buf_t test_buf;

static const char test_header[] =
    "at_ms,span_ms,fold,seen,machine,"
    "cpu_size,cpu_ours,cpu_others,cpu_free,cpu_ours_limit,cpu_ours_held,"
    "mem_size,mem_ours,mem_others,mem_free,mem_ours_limit,mem_cache,mem_tmpfs,mem_tmpfs_ours,"
    "swap_size,swap_ours,swap_others,swap_free,"
    "cpu_wait,cpu_wait_ours,mem_wait,mem_wait_ours,io_wait,io_wait_ours,"
    "read_ops,read_ops_ours,write_ops,write_ops_ours,read_kib,read_kib_ours,write_kib,write_kib_ours,"
    "net_size_kib,net_in_kib,net_out_kib,cpu_heat,self_cpu_us,lost,bent,"
    "disk0_size_kib,disk0_free_kib,disk0_busy,disk0_write_wait_us,disk0_read_kib,disk0_write_kib,disk0_heat,"
    "disk1_size_kib,disk1_free_kib,disk1_busy,disk1_write_wait_us,disk1_read_kib,disk1_write_kib,disk1_heat,"
    "whole\n";

static const char test_counted[] =
    "1700000000123,1000,one,1,box-1,"
    "1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,"
    "28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,1\n";

typedef struct hwline_swap {
    const char *from;
    const char *to;
} hwline_swap;

static const hwline_swap test_refused[] = {
    {"1700000000123,", "01700000000123,"},
    {"1700000000123,", ","},
    {"1700000000123,", "-1,"},
    {"1700000000123,", "9223372036854775808,"},
    {",1000,", ",01000,"},
    {",1000,", ",4294967296,"},
    {",1000,", ",+1000,"},
    {",one,1,", ",one,01,"},
    {",one,1,", ",one,,"},
    {",one,", ",One,"},
    {",one,", ",,"},
    {",one,", ",ones,"},
    {",box-1,", ",,"},
    {",box-1,", ",Box-1,"},
    {",box-1,", ",box_1,"},
    {",box-1,", ",aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa,"},
    {",box-1,1,", ",box-1,01,"},
    {",box-1,1,", ",box-1,-1,"},
    {",box-1,1,", ",box-1, 1,"},
    {",box-1,1,", ",box-1,"},
    {",box-1,1,", ",box-1,1,1,"},
    {",52,53,1\n", ",52,00,1\n"},
    {",52,53,1\n", ",52,053,1\n"},
    {",52,53,1\n", ",52,9223372036854775808,1\n"},
    {",52,53,1\n", ",52,18446744073709551616,1\n"},
    {",52,53,1\n", ",52,53,0\n"},
    {",52,53,1\n", ",52,53,\n"},
    {",52,53,1\n", ",52,53,01\n"},
    {",52,53,1\n", ",52,53,1"},
    {",52,53,1\n", ",52,53,1\r\n"},
    {",52,53,1\n", ",52,53,1\n\n"},
    {",52,53,1\n", ",52,53,1,\n"},
};

static void hwline_test_fill(hwline *line) {
    memset(line, 0, sizeof *line);
    line->at_ms = 1700000000123;
    line->span_ms = 1000;
    line->seen = 1;
    line->fold = HWLINE_FOLD_ONE;
    line->machine_len = 5;
    memcpy(line->machine, "box-1", 5);
    for (uint32_t column = 0; column < HWLINE_VALUES; column++) {
        line->value[column] = (int64_t)column + 1;
    }
}

static size_t hwline_test_count(core_str_t text, char wanted) {
    size_t count = 0;
    for (size_t index = 0; index < text.len; index++) {
        count += text.ptr[index] == wanted ? 1u : 0u;
    }
    return count;
}

static void hwline_test_roundtrip(ctest_t *test) {
    core_str_t written;
    CHECK(test, core_buf_init(&test_buf, test_room, sizeof test_room));
    CHECK(test, hwline_write(&test_buf, &test_line));
    written = core_buf_str(&test_buf);
    CHECK_EQ_U64(test, hwline_test_count(written, ','), HWLINE_COLUMNS - 1);
    CHECK_EQ_U64(test, hwline_test_count(written, '\n'), 1);
    memset(&test_parsed, 0x5A, sizeof test_parsed);
    CHECK(test, hwline_read(written, &test_parsed));
    CHECK(test, memcmp(&test_line, &test_parsed, sizeof test_line) == 0);
}

static void hwline_test_refused(ctest_t *test, core_str_t text) {
    memset(&test_parsed, 0x5A, sizeof test_parsed);
    CHECK(test, !hwline_read(text, &test_parsed));
    CHECK(test, memcmp(&test_parsed, &test_zero, sizeof test_parsed) == 0);
}

static void hwline_test_header_names(ctest_t *test) {
    CHECK(test, core_buf_init(&test_buf, test_room, sizeof test_room));
    CHECK(test, hwline_write_header(&test_buf));
    CHECK_EQ_STR(test, core_buf_cstr(&test_buf), test_header);
    CHECK_EQ_U64(test, hwline_test_count(core_buf_str(&test_buf), ','), HWLINE_COLUMNS - 1);
    CHECK(test, core_buf_len(&test_buf) < HWLINE_LONGEST);
}

static core_str_t hwline_test_next_name(core_str_t *rest) {
    core_str_t name = {rest->ptr, 0};
    while (name.len < rest->len && rest->ptr[name.len] != ',' && rest->ptr[name.len] != '\n') {
        name.len++;
    }
    rest->ptr += name.len + 1u;
    rest->len -= name.len + 1u;
    return name;
}

static void hwline_test_header_names_differ(ctest_t *test) {
    core_str_t rest;
    uint32_t names = 0;
    CHECK(test, core_buf_init(&test_buf, test_room, sizeof test_room));
    CHECK(test, hwline_write_header(&test_buf));
    rest = core_buf_str(&test_buf);
    while (rest.len > 0u) {
        core_str_t name = hwline_test_next_name(&rest);
        core_str_t others = rest;
        CHECK(test, name.len > 0u);
        while (others.len > 0u) {
            CHECK(test, !core_str_eq(name, hwline_test_next_name(&others)));
        }
        names++;
    }
    CHECK_EQ_U64(test, names, 59);
}

static void hwline_test_columns_in_order(ctest_t *test) {
    hwline_test_fill(&test_line);
    hwline_test_roundtrip(test);
    CHECK_EQ_STR(test, core_buf_cstr(&test_buf), test_counted);
    CHECK_EQ_I64(test, test_parsed.value[HWLINE_CPU_SIZE], 1);
    CHECK_EQ_I64(test, test_parsed.value[HWLINE_MEM_SIZE], 7);
    CHECK_EQ_I64(test, test_parsed.value[HWLINE_NET_OUT_KIB], 35);
    CHECK_EQ_I64(test, test_parsed.value[HWLINE_DISK1_HEAT], 53);
}

static void hwline_test_unknown_is_not_zero(ctest_t *test) {
    hwline_test_fill(&test_line);
    test_line.value[HWLINE_CPU_SIZE] = HWLINE_UNKNOWN;
    test_line.value[HWLINE_CPU_OURS] = 0;
    test_line.value[HWLINE_DISK1_HEAT] = HWLINE_UNKNOWN;
    hwline_test_roundtrip(test);
    CHECK(test, core_str_find(core_buf_str(&test_buf), core_str_from_cstr(",box-1,,0,3,")) != CORE_NPOS);
    CHECK(test, core_str_find(core_buf_str(&test_buf), core_str_from_cstr(",52,,1\n")) != CORE_NPOS);
    CHECK_EQ_I64(test, test_parsed.value[HWLINE_CPU_SIZE], HWLINE_UNKNOWN);
    CHECK_EQ_I64(test, test_parsed.value[HWLINE_CPU_OURS], 0);
}

static void hwline_test_all_unknown(ctest_t *test) {
    hwline_test_fill(&test_line);
    for (uint32_t column = 0; column < HWLINE_VALUES; column++) {
        test_line.value[column] = HWLINE_UNKNOWN;
    }
    hwline_test_roundtrip(test);
}

static void hwline_test_longest(ctest_t *test) {
    hwline_test_fill(&test_line);
    test_line.at_ms = INT64_MAX;
    test_line.span_ms = UINT32_MAX;
    test_line.seen = UINT32_MAX;
    test_line.fold = HWLINE_FOLD_MEAN;
    test_line.machine_len = HWLINE_MACHINE_MAX;
    memset(test_line.machine, 'z', sizeof test_line.machine);
    for (uint32_t column = 0; column < HWLINE_VALUES; column++) {
        test_line.value[column] = INT64_MAX;
    }
    hwline_test_roundtrip(test);
    CHECK_EQ_U64(test, core_buf_len(&test_buf), HWLINE_WORST);
}

static void hwline_test_folds(ctest_t *test) {
    static const char *const words[] = {",one,", ",mean,", ",min,", ",max,"};
    for (hwline_fold fold = HWLINE_FOLD_ONE; fold <= HWLINE_FOLD_MAX; fold++) {
        hwline_test_fill(&test_line);
        test_line.fold = fold;
        hwline_test_roundtrip(test);
        CHECK(test, core_str_find(core_buf_str(&test_buf), core_str_from_cstr(words[fold - HWLINE_FOLD_ONE])) != CORE_NPOS);
    }
}

static void hwline_test_cut_everywhere(ctest_t *test) {
    core_str_t whole = {test_counted, sizeof test_counted - 1u};
    CHECK(test, hwline_read(whole, &test_parsed));
    for (size_t length = 0; length < whole.len; length++) {
        hwline_test_refused(test, (core_str_t){whole.ptr, length});
    }
}

static void hwline_test_refused_table(ctest_t *test) {
    core_str_t whole = {test_counted, sizeof test_counted - 1u};
    for (size_t index = 0; index < sizeof test_refused / sizeof test_refused[0]; index++) {
        core_str_t head;
        core_str_t tail;
        CHECK(test, core_str_split_once(whole, core_str_from_cstr(test_refused[index].from), &head, &tail));
        CHECK(test, core_buf_init(&test_buf, test_text, sizeof test_text));
        core_buf_put_str(&test_buf, head);
        core_buf_put_str(&test_buf, core_str_from_cstr(test_refused[index].to));
        core_buf_put_str(&test_buf, tail);
        hwline_test_refused(test, core_buf_str(&test_buf));
    }
    hwline_test_refused(test, (core_str_t){NULL, 0});
    hwline_test_refused(test, core_str_from_cstr(test_header));
    CHECK(test, !hwline_read(whole, NULL));
}

static void hwline_test_not_written(ctest_t *test) {
    CHECK(test, core_buf_init(&test_buf, test_room, sizeof test_room));
    core_buf_put_str(&test_buf, core_str_from_cstr("kept"));
    CHECK(test, !hwline_write(&test_buf, &test_line));
    CHECK_EQ_STR(test, core_buf_cstr(&test_buf), "kept");
    CHECK(test, !core_buf_overflow(&test_buf));
}

static void hwline_test_writer_refuses(ctest_t *test) {
    hwline_test_fill(&test_line);
    test_line.value[HWLINE_DISK1_HEAT] = -2;
    hwline_test_not_written(test);
    hwline_test_fill(&test_line);
    test_line.at_ms = -1;
    hwline_test_not_written(test);
    hwline_test_fill(&test_line);
    test_line.fold = HWLINE_FOLD_NONE;
    hwline_test_not_written(test);
    hwline_test_fill(&test_line);
    test_line.machine_len = 0;
    hwline_test_not_written(test);
    test_line.machine_len = HWLINE_MACHINE_MAX + 1;
    hwline_test_not_written(test);
    hwline_test_fill(&test_line);
    test_line.machine[4] = ',';
    hwline_test_not_written(test);
    CHECK(test, !hwline_write(&test_buf, NULL));
    CHECK(test, !hwline_write(NULL, &test_line));
    CHECK(test, !hwline_write_header(NULL));
}

static void hwline_test_room_short(ctest_t *test) {
    size_t line_length = sizeof test_counted - 1u;
    hwline_test_fill(&test_line);
    for (size_t room = 0; room <= line_length; room++) {
        CHECK(test, core_buf_init(&test_buf, test_room, room));
        CHECK(test, !hwline_write(&test_buf, &test_line));
        CHECK(test, !hwline_write_header(&test_buf));
        CHECK_EQ_STR(test, core_buf_cstr(&test_buf), "");
        CHECK(test, !core_buf_overflow(&test_buf));
    }
    CHECK(test, core_buf_init(&test_buf, test_room, line_length + 1u));
    CHECK(test, hwline_write(&test_buf, &test_line));
    CHECK(test, !hwline_write(&test_buf, &test_line));
    CHECK_EQ_STR(test, core_buf_cstr(&test_buf), test_counted);
}

CTEST_SUITE(
    "hwline",
    {"header_names", hwline_test_header_names},
    {"header_names_differ", hwline_test_header_names_differ},
    {"columns_in_order", hwline_test_columns_in_order},
    {"unknown_is_not_zero", hwline_test_unknown_is_not_zero},
    {"all_unknown", hwline_test_all_unknown},
    {"longest", hwline_test_longest},
    {"folds", hwline_test_folds},
    {"cut_everywhere", hwline_test_cut_everywhere},
    {"refused_table", hwline_test_refused_table},
    {"writer_refuses", hwline_test_writer_refuses},
    {"room_short", hwline_test_room_short})
