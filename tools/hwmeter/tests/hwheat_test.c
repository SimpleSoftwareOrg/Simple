#include <errno.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwmeter/hwheat.h"
#include "tools/hwmeter/tests/hwtree.h"

static hwread test_reader = {.ops = &hwtree_ops};
static hwheat test_heat;
static hwdisk_shot test_disks;
static hwline test_line;
static const char test_first_disk[] = "/sys/dev/block/259:0/device/hwmon3/temp1_input";
static const char test_other_disk[] = "/sys/dev/block/259:5/device/hwmon4/temp1_input";
static const char test_processor[] = "/sys/class/hwmon/hwmon2/temp1_input";

static void hwheat_test_open(void) {
    hwtree_host();
    memset(&test_heat, 0, sizeof test_heat);
    memset(&test_disks, 0, sizeof test_disks);
    test_disks.folder[0].has_disk = true;
    test_disks.folder[0].disk.device = (kerndevice){259, 0};
    hwtree_put(test_first_disk, "41850\n");
    hwtree_put(test_other_disk, "52000\n");
    hwtree_put("/sys/class/hwmon/hwmon0/name", "acpitz\n");
    hwtree_put("/sys/class/hwmon/hwmon0/temp1_input", "90000\n");
    hwtree_put("/sys/class/hwmon/hwmon2/name", "k10temp\n");
    hwtree_put(test_processor, "63999\n");
    hwtree_put("/sys/class/hwmon/hwmon3/name", "nvme\n");
    hwtree_put("/sys/class/hwmon/hwmon3/temp1_input", "41850\n");
    hwtree_put("/sys/class/hwmon/hwmon4/name", "nvme\n");
    hwtree_put("/sys/class/hwmon/hwmon4/temp1_input", "52000\n");
}

static void hwheat_test_at(ctest_t *test, int64_t steady_ms, int64_t cpu, int64_t disk) {
    hwheat_read(&test_reader, &test_disks, steady_ms, &test_heat);
    memset(test_line.value, UINT8_MAX, sizeof test_line.value);
    hwheat_fill(&test_heat, &test_line);
    CHECK_EQ_I64(test, test_line.value[HWLINE_CPU_HEAT], cpu);
    CHECK_EQ_I64(test, test_line.value[HWLINE_DISK0_HEAT], disk);
    CHECK_EQ_I64(test, test_line.value[HWLINE_DISK1_HEAT], HWLINE_UNKNOWN);
}

static void hwheat_test_unwatched_disk(ctest_t *test) {
    hwheat_test_open();
    hwheat_test_at(test, 5000, 63, 41);
    hwheat_test_at(test, 65000, 63, 41);
    CHECK_EQ_U64(test, hwtree_reads(test_first_disk), 2);
    CHECK_EQ_U64(test, hwtree_reads(test_other_disk), 0);
    CHECK_EQ_U64(test, hwtree_reads("/sys/class/hwmon/hwmon3/temp1_input"), 0);
    CHECK_EQ_U64(test, hwtree_reads("/sys/class/hwmon/hwmon4/temp1_input"), 0);
    CHECK_EQ_U64(test, hwtree_reads("/sys/class/hwmon/hwmon0/temp1_input"), 0);
}

static void hwheat_test_once_a_minute(ctest_t *test) {
    hwheat_test_open();
    hwheat_test_at(test, 5000, 63, 41);
    hwtree_put(test_processor, "70000\n");
    hwtree_put(test_first_disk, "50000\n");
    hwheat_test_at(test, 6000, 63, 41);
    hwheat_test_at(test, 64999, 63, 41);
    CHECK_EQ_U64(test, hwtree_reads(test_processor), 0);
    hwheat_test_at(test, 65000, 70, 50);
    CHECK_EQ_U64(test, hwtree_reads(test_processor), 1);
    CHECK_EQ_U64(test, hwtree_reads("/sys/class/hwmon/hwmon2/name"), 1);
}

static void hwheat_test_found_again(ctest_t *test) {
    hwheat_test_open();
    hwheat_test_at(test, 0, 63, 41);
    hwtree_drop("/sys/class/hwmon/hwmon2");
    hwtree_drop(test_first_disk);
    hwtree_put("/sys/class/hwmon/hwmon31/name", "coretemp\n");
    hwtree_put("/sys/class/hwmon/hwmon31/temp1_input", "55000\n");
    hwtree_put("/sys/class/hwmon/hwmon9/name", "zenpower\n");
    hwtree_put("/sys/class/hwmon/hwmon9/temp1_input", "44000\n");
    hwtree_put("/sys/dev/block/259:0/device/hwmon/hwmon31/temp1_input", "0\n");
    hwheat_test_at(test, 60000, 55, 0);
}

static void hwheat_test_empty(ctest_t *test) {
    hwheat_test_open();
    hwtree_put("/sys/class/hwmon/hwmon2/name", "unheard-of\n");
    hwtree_drop(test_first_disk);
    hwheat_test_at(test, 0, HWLINE_UNKNOWN, HWLINE_UNKNOWN);
    hwheat_test_open();
    hwtree_fail(test_processor, EIO);
    hwtree_put(test_first_disk, "warm\n");
    hwheat_test_at(test, 0, HWLINE_UNKNOWN, HWLINE_UNKNOWN);
    hwheat_test_open();
    hwtree_put(test_processor, "-5000\n");
    hwtree_put(test_first_disk, "");
    hwheat_test_at(test, 0, HWLINE_UNKNOWN, HWLINE_UNKNOWN);
    hwheat_test_open();
    hwtree_drop("/sys/class/hwmon");
    test_disks.folder[0].disk.device = (kerndevice){253, 0};
    hwheat_test_at(test, 0, HWLINE_UNKNOWN, HWLINE_UNKNOWN);
    hwheat_test_open();
    test_disks.folder[0].has_disk = false;
    hwheat_test_at(test, 0, 63, HWLINE_UNKNOWN);
    CHECK_EQ_U64(test, hwtree_reads(test_first_disk), 0);
}

CTEST_SUITE(
    "hwheat",
    {"unwatched_disk", hwheat_test_unwatched_disk},
    {"once_a_minute", hwheat_test_once_a_minute},
    {"found_again", hwheat_test_found_again},
    {"empty", hwheat_test_empty})
