#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/kerntables/kerntables.h"


typedef bool (*kerntables_cut_reader)(kernrows *rows, uint64_t *last);

static const char cut_stat[] =
    "cpu  30 32 34 36 38 40 42 44 46 480\n"
    "cpu0 1 2 3 4 5 6 7 8 9 1000\n"
    "cpu1 1 2 3 4 5 6 7 8 9 2000\n";

static const char cut_disks[] =
    "   8       0 sda 100 2 3000 40 500 6 7000 80 0 480 120\n"
    " 259       1 nvme0n1p1 101 2 3001 41 501 6 7001 81 0 1000 121 1 2 3 4 5 6\n"
    " 259       2 nvme0n1p2 101 2 3001 41 501 6 7001 81 0 2000 121\n";

static const char cut_cards[] =
    "    lo:    1000 10 0 0 0 0 0 0      480 20 0 0 0 0 0 0\n"
    "eth0:3000000000 11 0 0 0 0 0 0 1000 21 0 0 0 0 0 0\n"
    "eth1:3000000000 11 0 0 0 0 0 0 2000 21 0 0 0 0 0 0\n";

static const char cut_groups[] =
    "8:0 rbytes=4096 wbytes=8192 rios=10 wios=480\n"
    "8:32 8:16 rbytes=4096 wbytes=8192 rios=10 wios=1000\n"
    "8:48 rbytes=4096 wbytes=8192 rios=10 wios=2000\n";

static bool kerntables_cut_cpu(kernrows *rows, uint64_t *last) {
    kerncpu_row row = {0};
    bool read = kerntables_cpu(rows, &row);
    *last = row.ticks[KERNCPU_GUEST_NICE];
    return read;
}

static bool kerntables_cut_disk(kernrows *rows, uint64_t *last) {
    kerndisk_row row = {0};
    bool read = kerntables_disk(rows, &row);
    *last = row.busy_ms;
    return read;
}

static bool kerntables_cut_card(kernrows *rows, uint64_t *last) {
    kerncard_row row = {0};
    bool read = kerntables_card(rows, &row);
    *last = row.out_bytes;
    return read;
}

static bool kerntables_cut_group(kernrows *rows, uint64_t *last) {
    kerngroup_row row = {0};
    bool read = kerntables_group(rows, &row);
    *last = row.write_ops;
    return read;
}

static uint64_t kerntables_cut_lines(core_str_t text) {
    uint64_t lines = 0;
    for (size_t index = 0; index < text.len; index++) {
        lines += text.ptr[index] == '\n' ? 1u : 0u;
    }
    return lines;
}

static void kerntables_cut_everywhere(ctest_t *test, core_str_t whole, kerntables_cut_reader reader) {
    static const uint64_t wanted[] = {480, 1000, 2000};
    for (size_t length = 0; length <= whole.len; length++) {
        core_str_t text = {whole.ptr, length};
        bool at_row_end = length == 0u || whole.ptr[length - 1u] == '\n';
        kernrows rows;
        uint64_t last = 0;
        uint64_t count = 0;
        kerntables_open(&rows, text);
        while (count < 3u && reader(&rows, &last)) {
            CHECK_EQ_U64(test, last, wanted[count]);
            count++;
        }
        CHECK(test, !reader(&rows, &last));
        CHECK_EQ_U64(test, count, kerntables_cut_lines(text));
        CHECK_EQ_U64(test, rows.broken, !at_row_end);
    }
}

static void kerntables_cut_stat_text(ctest_t *test) {
    kerntables_cut_everywhere(test, core_str_from_cstr(cut_stat), kerntables_cut_cpu);
}

static void kerntables_cut_disk_text(ctest_t *test) {
    kerntables_cut_everywhere(test, core_str_from_cstr(cut_disks), kerntables_cut_disk);
}

static void kerntables_cut_card_text(ctest_t *test) {
    kerntables_cut_everywhere(test, core_str_from_cstr(cut_cards), kerntables_cut_card);
}

static void kerntables_cut_group_text(ctest_t *test) {
    kerntables_cut_everywhere(test, core_str_from_cstr(cut_groups), kerntables_cut_group);
}

CTEST_SUITE(
    "kerntables_cut",
    {"stat", kerntables_cut_stat_text},
    {"disks", kerntables_cut_disk_text},
    {"cards", kerntables_cut_card_text},
    {"groups", kerntables_cut_group_text})
