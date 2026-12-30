#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwwarn/tests/hwwarn_kit.h"

static char wear_room[2048];

static const char *const wear_calm_empty = "look-1\thwwarn\t1800000000000\t0\n";
static const char *const wear_missing_barn =
    "look-1\thwwarn\t1800000000000\t1\n"
    "alarm-1\twear-unknown\tbarn disks 2027-01-15\t1799971200000\t\t\t"
    "barn disks: wear is not known\tNo used life is known from the last two days. Not known is not the same as fine.\n";
static const char *const wear_missing_nvme =
    "look-1\thwwarn\t1800000000000\t1\n"
    "alarm-1\twear-unknown\tnvme0 2027-01-15\t1799971200000\t\t\t"
    "nvme0: wear is not known\tNo used life is known from the last two days. Not known is not the same as fine.\n";
static const char *const wear_used_out =
    "look-1\thwwarn\t1800000000000\t1\n"
    "alarm-1\tdisk-wears-out\tnvme0\t1799996400000\t\t\t"
    "nvme0 wears out\t90% or more of its rated life is used.\n";
static const char *const wear_spare_bad =
    "look-1\thwwarn\t1800000000000\t1\n"
    "alarm-1\tdisk-failing\tnvme0\t1799996400000\t\t\t"
    "nvme0 is failing\tIts spare blocks are used up.\n";
static const char *const wear_errors_bad =
    "look-1\thwwarn\t1800000000000\t1\n"
    "alarm-1\tdisk-failing\tnvme0\t1800000000000\t\t\t"
    "nvme0 is failing\tIts errors grew twice within seven days.\n";

static void run_wear(ctest_t *test, const char *wear_text, const char *wanted) {
    core_buf_t look;
    hwwarn_kit_warn.wear_text = core_str_from_cstr(wear_text);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    CHECK(test, core_str_eq(core_buf_str(&look), core_str_from_cstr(wanted)));
}

static void hwwarn_wear_missing(ctest_t *test) {
    hwwarn_kit_reset("");
    hwwarn_kit_series(HWWARN_KIT_MINUTES, 0, HWWARN_KIT_CALM_FREE_KIB);
    run_wear(test, "", wear_missing_barn);
    run_wear(test, "x\n", wear_missing_barn);
    CHECK_EQ_U64(test, hwwarn_kit_warn.counts.odd_wear, 1);
    run_wear(test, "disk nvme0 1799999000 - - - -\n", wear_missing_nvme);
    run_wear(test, "disk nvme0 1798000000 5 100 10 0\ndisk nvme0 1799999000 - - - -\n", wear_missing_nvme);
    run_wear(test, "disk nvme0 1798000000 5 100 10 0\ndisk nvme0 1799999000 - 100 10 0\n", wear_missing_nvme);
    run_wear(test, "disk nvme0 1799827200 5 100 10 0\ndisk nvme0 1799999000 - - - -\n", wear_calm_empty);
}

static void hwwarn_wear_two_days(ctest_t *test) {
    hwwarn_kit_reset("");
    hwwarn_kit_series(HWWARN_KIT_MINUTES, 0, HWWARN_KIT_CALM_FREE_KIB);
    run_wear(test, "disk nvme0 1799827200 5 100 10 0\n", wear_calm_empty);
    run_wear(test, "disk nvme0 1799827199 5 100 10 0\n", wear_missing_nvme);
}

static void hwwarn_wear_used_life(ctest_t *test) {
    hwwarn_kit_reset("");
    hwwarn_kit_series(HWWARN_KIT_MINUTES, 0, HWWARN_KIT_CALM_FREE_KIB);
    run_wear(test, "disk nvme0 1799999000 89 100 10 0\n", wear_calm_empty);
    run_wear(test, "disk nvme0 1799999000 90 100 10 0\n", wear_used_out);
}

static void hwwarn_wear_spare(ctest_t *test) {
    hwwarn_kit_reset("");
    hwwarn_kit_series(HWWARN_KIT_MINUTES, 0, HWWARN_KIT_CALM_FREE_KIB);
    run_wear(test, "disk nvme0 1799999000 5 11 10 0\n", wear_calm_empty);
    run_wear(test, "disk nvme0 1799999000 5 10 10 0\n", wear_spare_bad);
}

static void hwwarn_wear_errors(ctest_t *test) {
    static const char *const flat =
        "disk nvme0 1799827200 5 100 10 5\n"
        "disk nvme0 1799913600 5 100 10 5\n"
        "disk nvme0 1800000000 5 100 10 5\n";
    static const char *const growing =
        "disk nvme0 1799827200 5 100 10 5\n"
        "disk nvme0 1799913600 5 100 10 6\n"
        "disk nvme0 1800000000 5 100 10 7\n";
    hwwarn_kit_reset("");
    hwwarn_kit_series(HWWARN_KIT_MINUTES, 0, HWWARN_KIT_CALM_FREE_KIB);
    run_wear(test, flat, wear_calm_empty);
    run_wear(test, growing, wear_errors_bad);
}

static void hwwarn_wear_old_failure(ctest_t *test) {
    static const char *const expected =
        "look-1\thwwarn\t1800000000000\t1\n"
        "alarm-1\tdisk-failing\tnvme0\t1798999200000\t\t\t"
        "nvme0 is failing\tIts spare blocks are used up.\n";
    hwwarn_kit_reset("");
    hwwarn_kit_series(HWWARN_KIT_MINUTES, 0, HWWARN_KIT_CALM_FREE_KIB);
    run_wear(test, "disk nvme0 1799000000 5 10 10 0\n", expected);
}

static void hwwarn_wear_odd_lines(ctest_t *test) {
    static const char *const odd =
        "disk nvme0 1799999000 5 100 10 0\n"
        "Disk nvme0 1799999000 5 100 10 0\n"
        "disk Nvme0 1799999000 5 100 10 0\n"
        "disk aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa 1799999000 5 100 10 0\n"
        "disk nvme0 1799999000 5 100 10\n"
        "disk nvme0 1799999000 5 100 10 0 0\n"
        "disk nvme0 - 5 100 10 0\n"
        "disk nvme0 1800000001 5 100 10 0\n"
        "disk nvme0 1799998999 5 100 10 0\n"
        "disk nvme0 1799999100 5 100 10 0";
    hwwarn_kit_reset("");
    hwwarn_kit_series(HWWARN_KIT_MINUTES, 0, HWWARN_KIT_CALM_FREE_KIB);
    run_wear(test, odd, wear_calm_empty);
    CHECK_EQ_U64(test, hwwarn_kit_warn.counts.odd_wear, 9);
    run_wear(test, "disk nvme0 1799999000 - - - -\ndisk nvme0 1799998999 5 100 10 0\n", wear_missing_nvme);
    CHECK_EQ_U64(test, hwwarn_kit_warn.counts.odd_wear, 1);
}

static void hwwarn_wear_sixteen(ctest_t *test) {
    core_buf_t into;
    core_buf_t look;
    alarmline_look parsed;
    (void)core_buf_init(&into, wear_room, sizeof wear_room);
    for (uint32_t place = 0; place < 17u; place++) {
        core_buf_put_str(&into, core_str_from_cstr("disk d"));
        core_buf_put_u64(&into, place);
        core_buf_put_str(&into, core_str_from_cstr(" 1799999000 90 100 10 0\n"));
    }
    hwwarn_kit_reset("");
    hwwarn_kit_series(HWWARN_KIT_MINUTES, 0, HWWARN_KIT_CALM_FREE_KIB);
    hwwarn_kit_warn.wear_text = core_buf_str(&into);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    CHECK_EQ_U64(test, hwwarn_kit_warn.counts.alarms, 16);
    CHECK_EQ_U64(test, hwwarn_kit_warn.counts.odd_wear, 1);
    CHECK(test, alarmline_read_look(core_buf_str(&look), &parsed));
    CHECK_EQ_U64(test, parsed.count, 16);
}

CTEST_SUITE(
    "hwwarn_wear",
    {"missing_wear_is_not_fine", hwwarn_wear_missing},
    {"two_days_and_no_more", hwwarn_wear_two_days},
    {"used_life", hwwarn_wear_used_life},
    {"spare_blocks", hwwarn_wear_spare},
    {"growing_errors", hwwarn_wear_errors},
    {"an_old_failure_stays", hwwarn_wear_old_failure},
    {"odd_lines_are_counted", hwwarn_wear_odd_lines},
    {"sixteen_disks_and_no_more", hwwarn_wear_sixteen})
