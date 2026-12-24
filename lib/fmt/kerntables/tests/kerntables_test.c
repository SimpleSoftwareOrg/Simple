#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/kerntables/kerntables.h"

static const char test_stat[] =
    "cpu  30 32 34 36 38 40 42 44 46 48\n"
    "cpu0 1 2 3 4 5 6 7 8 9 10\n"
    "cpu11 29 30 31 32 33 34 35 36 37 18446744073709551615\n"
    "intr 5000 1 2 3\n"
    "cpu12 1 2 3 4 5 6 7 8 9 10\n";

static const char test_disks[] =
    "   8       0 sda 100 2 3000 40 500 6 7000 80 0 90 120\n"
    " 259       1 nvme0n1p1 101 2 3001 4294967295 501 6 7001 81 0 91 121 1 2 3 4 5 6\n"
    " 253       0 dm-0 9 0 8 7 6 0 5 4 0 3 11 0 0 0 0\n";

static const char test_cards[] =
    "Inter-|   Receive                                                |  Transmit\n"
    " face |bytes    packets errs drop fifo frame compressed multicast|bytes    packets errs drop fifo colls carrier compressed\n"
    "    lo:    1000      10    0    0    0     0          0         0     2000      20    0    0    0     0       0          0\n"
    "eth0:3000000000 11 0 0 0 0 0 0 4000000000 21 0 0 0 0 0 0\n";

static const char test_groups[] =
    "7:0 \n"
    "7:1\n"
    "8:0 rbytes=4096 wbytes=8192 rios=1 wios=2 dbytes=0 dios=0\n"
    "8:32 8:16 259:3 wios=6 rios=5 cost.usage=12 wbytes=4 rbytes=3\n"
    "8:48 cost.vrate=100.00\n";

static void kerntables_test_ends(ctest_t *test, const kernrows *rows) {
    kernrows copy = *rows;
    kerncard_row card = {.in_bytes = 77};
    CHECK(test, !rows->broken);
    CHECK_EQ_U64(test, rows->rest.len, 0);
    CHECK(test, !kerntables_card(&copy, &card));
    CHECK_EQ_U64(test, card.in_bytes, 77);
}

static void kerntables_test_cpu(ctest_t *test) {
    kernrows rows;
    kerncpu_row row = {0};
    kerntables_open(&rows, core_str_from_cstr(test_stat));
    CHECK(test, kerntables_cpu(&rows, &row));
    CHECK(test, row.all);
    CHECK_EQ_U64(test, row.ticks[KERNCPU_USER], 30);
    CHECK_EQ_U64(test, row.ticks[KERNCPU_GUEST_NICE], 48);
    CHECK(test, kerntables_cpu(&rows, &row));
    CHECK(test, !row.all);
    CHECK_EQ_U64(test, row.cpu, 0);
    for (uint32_t tick = 0; tick < KERNCPU_TICKS; tick++) {
        CHECK_EQ_U64(test, row.ticks[tick], tick + 1u);
    }
    CHECK(test, kerntables_cpu(&rows, &row));
    CHECK_EQ_U64(test, row.cpu, 11);
    CHECK_EQ_U64(test, row.ticks[KERNCPU_GUEST_NICE], UINT64_MAX);
    CHECK(test, !kerntables_cpu(&rows, &row));
    CHECK(test, !kerntables_cpu(&rows, &row));
    CHECK_EQ_U64(test, row.cpu, 11);
    CHECK(test, !rows.broken);
}

static void kerntables_test_disk(ctest_t *test) {
    kernrows rows;
    kerndisk_row row = {0};
    kerntables_open(&rows, core_str_from_cstr(test_disks));
    CHECK(test, kerntables_disk(&rows, &row));
    CHECK_EQ_U64(test, row.device.major, 8);
    CHECK_EQ_U64(test, row.device.minor, 0);
    CHECK(test, core_str_eq(row.name, core_str_from_cstr("sda")));
    CHECK_EQ_U64(test, row.read_ops, 100);
    CHECK_EQ_U64(test, row.read_sectors, 3000);
    CHECK_EQ_U64(test, row.read_ms, 40);
    CHECK_EQ_U64(test, row.write_ops, 500);
    CHECK_EQ_U64(test, row.write_sectors, 7000);
    CHECK_EQ_U64(test, row.write_ms, 80);
    CHECK_EQ_U64(test, row.busy_ms, 90);
    CHECK(test, kerntables_disk(&rows, &row));
    CHECK_EQ_U64(test, row.device.major, 259);
    CHECK_EQ_U64(test, row.device.minor, 1);
    CHECK(test, core_str_eq(row.name, core_str_from_cstr("nvme0n1p1")));
    CHECK_EQ_U64(test, row.read_ms, UINT32_MAX);
    CHECK_EQ_U64(test, row.busy_ms, 91);
    CHECK(test, kerntables_disk(&rows, &row));
    CHECK(test, core_str_eq(row.name, core_str_from_cstr("dm-0")));
    CHECK(test, !kerntables_disk(&rows, &row));
    kerntables_test_ends(test, &rows);
}

static void kerntables_test_card(ctest_t *test) {
    kernrows rows;
    kerncard_row row = {0};
    kerntables_open(&rows, core_str_from_cstr(test_cards));
    CHECK(test, kerntables_card(&rows, &row));
    CHECK(test, core_str_eq(row.name, core_str_from_cstr("lo")));
    CHECK_EQ_U64(test, row.in_bytes, 1000);
    CHECK_EQ_U64(test, row.out_bytes, 2000);
    CHECK(test, kerntables_card(&rows, &row));
    CHECK(test, core_str_eq(row.name, core_str_from_cstr("eth0")));
    CHECK_EQ_U64(test, row.in_bytes, 3000000000);
    CHECK_EQ_U64(test, row.out_bytes, 4000000000);
    CHECK(test, !kerntables_card(&rows, &row));
    kerntables_test_ends(test, &rows);
}

static void kerntables_test_group(ctest_t *test) {
    kernrows rows;
    kerngroup_row row = {0};
    kerntables_open(&rows, core_str_from_cstr(test_groups));
    CHECK(test, kerntables_group(&rows, &row));
    CHECK_EQ_U64(test, row.device.major, 8);
    CHECK_EQ_U64(test, row.device.minor, 0);
    CHECK_EQ_U64(test, row.read_bytes, 4096);
    CHECK_EQ_U64(test, row.write_bytes, 8192);
    CHECK_EQ_U64(test, row.read_ops, 1);
    CHECK_EQ_U64(test, row.write_ops, 2);
    CHECK(test, kerntables_group(&rows, &row));
    CHECK_EQ_U64(test, row.device.major, 259);
    CHECK_EQ_U64(test, row.device.minor, 3);
    CHECK_EQ_U64(test, row.read_bytes, 3);
    CHECK_EQ_U64(test, row.write_bytes, 4);
    CHECK_EQ_U64(test, row.read_ops, 5);
    CHECK_EQ_U64(test, row.write_ops, 6);
    CHECK(test, !kerntables_group(&rows, &row));
    kerntables_test_ends(test, &rows);
}

static void kerntables_test_group_without_values(ctest_t *test) {
    kernrows rows;
    kerngroup_row row = {.read_ops = 77};
    kerntables_open(&rows, core_str_from_cstr("8:0 \n8:16\n"));
    CHECK(test, !kerntables_group(&rows, &row));
    CHECK_EQ_U64(test, row.read_ops, 77);
    kerntables_test_ends(test, &rows);
}

static void kerntables_test_group_three_devices(ctest_t *test) {
    kernrows rows;
    kerngroup_row row = {0};
    kerntables_open(&rows, core_str_from_cstr("8:32 8:16 8:0 rbytes=1 wbytes=2 rios=3 wios=4\n"));
    CHECK(test, kerntables_group(&rows, &row));
    CHECK_EQ_U64(test, row.device.major, 8);
    CHECK_EQ_U64(test, row.device.minor, 0);
    CHECK_EQ_U64(test, row.read_bytes, 1);
    CHECK_EQ_U64(test, row.write_ops, 4);
    CHECK(test, !kerntables_group(&rows, &row));
    kerntables_test_ends(test, &rows);
}

static void kerntables_test_broken_cpu(ctest_t *test) {
    static const char *const texts[] = {
        "cpu0 1 2 3 4 5 6 7 8 9\n", "cpu0 1 2 3 4 5 6 7 8 9 10 11\n", "cpu0 1 2 3 4 5 6 7 8 9 x\n", "cpu0 1 2 3 4 5 6 7 8 9 10",
        "cpu 1 2 3 4 5 6 7 8 9 18446744073709551616\n", "cpu\n", "intr 1",
    };
    for (size_t index = 0; index < sizeof texts / sizeof texts[0]; index++) {
        kernrows rows;
        kerncpu_row row = {.cpu = 77};
        kerntables_open(&rows, core_str_from_cstr(texts[index]));
        CHECK(test, !kerntables_cpu(&rows, &row));
        CHECK(test, rows.broken);
        CHECK_EQ_U64(test, row.cpu, 77);
    }
}

static void kerntables_test_broken_disk(ctest_t *test) {
    static const char *const texts[] = {
        "8 0 sda 1 2 3 4 5 6 7 8 9 10\n", "8 0 sda 1 2 3 4 5 6 7 8 9 10 11", "8 0 1 2 3 4 5 6 7 8 9 10 11\n", "\n",
        "8 0 sda 1 2 3 4294967296 5 6 7 8 9 10 11\n", "8 0 sda 1 2 3 4 5 6 7 4294967296 9 10 11\n",
        "8 0 sda 1 2 3 4 5 6 7 8 9 4294967296 11\n", "4294967296 0 sda 1 2 3 4 5 6 7 8 9 10 11\n",
        "8 0 sda 1 2 3 4 -5 6 7 8 9 10 11\n8 1 sdb 1 2 3 4 5 6 7 8 9 10 11\n",
    };
    for (size_t index = 0; index < sizeof texts / sizeof texts[0]; index++) {
        kernrows rows;
        kerndisk_row row = {.read_ops = 77};
        kerntables_open(&rows, core_str_from_cstr(texts[index]));
        CHECK(test, !kerntables_disk(&rows, &row));
        CHECK(test, !kerntables_disk(&rows, &row));
        CHECK(test, rows.broken);
        CHECK_EQ_U64(test, row.read_ops, 77);
    }
}

static void kerntables_test_broken_card(ctest_t *test) {
    static const char *const texts[] = {
        "eth0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16\n", "eth0: 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15\n",
        "eth0: 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16", "eth0: 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17\n",
        ": 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16\n", "a b: 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16\n", "Inter-| Receive",
    };
    for (size_t index = 0; index < sizeof texts / sizeof texts[0]; index++) {
        kernrows rows;
        kerncard_row row = {.in_bytes = 77};
        kerntables_open(&rows, core_str_from_cstr(texts[index]));
        CHECK(test, !kerntables_card(&rows, &row));
        CHECK(test, rows.broken);
        CHECK_EQ_U64(test, row.in_bytes, 77);
    }
}

static void kerntables_test_broken_group(ctest_t *test) {
    static const char *const texts[] = {
        "8:0 rbytes=1 wbytes=2 rios=3\n", "8:0 rbytes=1 wbytes=2 rios=3 wios=4", "rbytes=1 wbytes=2 rios=3 wios=4\n",
        "8:0 rbytes=1 wbytes=2 rios=3 wios=4 8:16\n", "8:0 rbytes=1 rbytes=1 wbytes=2 rios=3 wios=4\n", "\n", "8:x\n", "8\n",
        "8:0 rbytes= wbytes=2 rios=3 wios=4\n", "8:0 rbytes=1 wbytes=2 rios=3 wios=18446744073709551616\n", "8:0", "8:0 =4\n",
    };
    for (size_t index = 0; index < sizeof texts / sizeof texts[0]; index++) {
        kernrows rows;
        kerngroup_row row = {.read_bytes = 77};
        kerntables_open(&rows, core_str_from_cstr(texts[index]));
        CHECK(test, !kerntables_group(&rows, &row));
        CHECK(test, rows.broken);
        CHECK_EQ_U64(test, row.read_bytes, 77);
    }
}

static void kerntables_test_nothing(ctest_t *test) {
    kernrows rows;
    kerncpu_row cpu;
    kerndisk_row disk;
    kerncard_row card;
    kerngroup_row group;
    kerntables_open(NULL, core_str_from_cstr(test_stat));
    kerntables_open(&rows, (core_str_t){NULL, 0});
    CHECK(test, !kerntables_cpu(&rows, &cpu));
    CHECK(test, !kerntables_disk(&rows, &disk));
    CHECK(test, !kerntables_card(&rows, &card));
    CHECK(test, !kerntables_group(&rows, &group));
    CHECK(test, !kerntables_cpu(&rows, NULL));
    CHECK(test, !kerntables_group(NULL, &group));
    CHECK(test, !rows.broken);
}

CTEST_SUITE(
    "kerntables",
    {"cpu", kerntables_test_cpu},
    {"disk", kerntables_test_disk},
    {"card", kerntables_test_card},
    {"group", kerntables_test_group},
    {"group_without_values", kerntables_test_group_without_values},
    {"group_three_devices", kerntables_test_group_three_devices},
    {"broken_cpu", kerntables_test_broken_cpu},
    {"broken_disk", kerntables_test_broken_disk},
    {"broken_card", kerntables_test_broken_card},
    {"broken_group", kerntables_test_broken_group},
    {"nothing", kerntables_test_nothing})
