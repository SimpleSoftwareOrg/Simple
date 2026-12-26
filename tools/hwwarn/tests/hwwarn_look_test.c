#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwwarn/tests/hwwarn_kit.h"

static const char *const look_empty = "look-1\thwwarn\t1800000000000\t0\n";
static const char *const look_falling =
    "look-1\thwwarn\t1800000000000\t1\n"
    "alarm-1\tdisk-fills\tbarn disk 0\t1799978400000\t1800024000000\t\t"
    "barn disk 0 is filling up\tAt the pace of now no space is left at the time given.\n";
static const char *const look_falling_short =
    "look-1\thwwarn\t1800000000000\t1\n"
    "alarm-1\tdisk-fills\tbarn disk 0\t1799996400000\t1800024000000\t\t"
    "barn disk 0 is filling up\tAt the pace of now no space is left at the time given.\n";
static const char *const look_falling_slowly =
    "look-1\thwwarn\t1800000000000\t1\n"
    "alarm-1\tdisk-fills\tbarn disk 0\t1799974800000\t1849999800000\t\t"
    "barn disk 0 is filling up\tAt the pace of now no space is left at the time given.\n";
static const char *const look_stopped_near =
    "look-1\thwwarn\t1800000000000\t1\n"
    "alarm-1\tdisk-fills\tbarn disk 0\t1799974800000\t\t\t"
    "barn disk 0 was about to be full\tAt the pace of now no time can be given, but the warning is not over yet.\n";
static const char *const look_stopped_far =
    "look-1\thwwarn\t1800000000000\t1\n"
    "alarm-1\tdisk-fills\tbarn disk 0\t1799996400000\t\t\t"
    "barn disk 0 was about to be full\tAt the pace of now no time can be given, but the warning is not over yet.\n";
static const char *const look_low =
    "look-1\thwwarn\t1800000000000\t1\n"
    "alarm-1\tdisk-low\tbarn disk 0\t1799974800000\t\t\t"
    "barn disk 0 is almost full\tLess space is free than its floor of 50 GB.\n";
static const char *const look_second_low =
    "look-1\thwwarn\t1800000000000\t1\n"
    "alarm-1\tdisk-low\tbarn disk 1\t1800000000000\t\t\t"
    "barn disk 1 is almost full\tLess space is free than its floor of 50 GB.\n";
static const char *const look_small_low =
    "look-1\thwwarn\t1800000000000\t1\n"
    "alarm-1\tdisk-low\tbarn disk 0\t1800000000000\t\t\t"
    "barn disk 0 is almost full\tLess space is free than its floor of 499 MB.\n";
static const char *const look_cpu_hot =
    "look-1\thwwarn\t1800000000000\t1\n"
    "alarm-1\tprocessor-hot\tbarn processor\t1800000000000\t\t\t"
    "barn processor is too hot\tIt is above 90 degrees for five minutes or longer.\n";
static const char *const look_disk_hot =
    "look-1\thwwarn\t1800000000000\t1\n"
    "alarm-1\tdisk-hot\tbarn disk 0\t1800000000000\t\t\t"
    "barn disk 0 is too hot\tIt is above 70 degrees for five minutes or longer.\n";

static char look_scratch[HWLINE_LONGEST];

static void check_text(ctest_t *test, const core_buf_t *look, const char *wanted) {
    CHECK(test, core_str_eq(core_buf_str(look), core_str_from_cstr(wanted)));
}

static void hwwarn_look_nothing_wrong(ctest_t *test) {
    core_buf_t look;
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_series(HWWARN_KIT_MINUTES, 0, HWWARN_KIT_CALM_FREE_KIB);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    check_text(test, &look, look_empty);
    CHECK_EQ_U64(test, hwwarn_kit_warn.counts.used, 421);
    CHECK_EQ_U64(test, hwwarn_kit_warn.counts.alarms, 0);
}

static void hwwarn_look_disk_fills(ctest_t *test) {
    core_buf_t look;
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_falling(HWWARN_KIT_MINUTES, 0, 0);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    check_text(test, &look, look_falling);
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_falling(HWWARN_KIT_MINUTES, 0, 500000);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    check_text(test, &look, look_falling);
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_falling(60, 0, 0);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    check_text(test, &look, look_falling_short);
}

static void hwwarn_look_no_longer_fills(ctest_t *test) {
    core_buf_t look;
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    for (int64_t ago = HWWARN_KIT_MINUTES; ago > 240; ago--) hwwarn_kit_minute(ago, 50000000 + (ago - 240) * 200000);
    hwwarn_kit_series(240, 0, 50000000);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    check_text(test, &look, look_stopped_near);
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_series(HWWARN_KIT_MINUTES, 51, HWWARN_KIT_CALM_FREE_KIB);
    for (int64_t ago = 50; ago > 20; ago--) hwwarn_kit_minute(ago, 550000000 + (ago - 20) * 5000000);
    hwwarn_kit_series(20, 0, 550000000);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    check_text(test, &look, look_stopped_far);
}

static void hwwarn_look_fills_slowly(ctest_t *test) {
    core_buf_t look;
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    for (int64_t ago = HWWARN_KIT_MINUTES; ago > 240; ago--) hwwarn_kit_minute(ago, 50014400 + (ago - 240) * 200000);
    for (int64_t ago = 240; ago >= 0; ago--) hwwarn_kit_minute(ago, 50000000 + ago * 60);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    check_text(test, &look, look_falling_slowly);
}

static void hwwarn_look_disk_low(ctest_t *test) {
    core_buf_t look;
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_series(HWWARN_KIT_MINUTES, 0, 48828124);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    check_text(test, &look, look_low);
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_series(HWWARN_KIT_MINUTES, 0, 48828125);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    check_text(test, &look, look_empty);
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_raw("1800000000000,60000,mean,60,barn,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,4882812,400000,,,,,,,,,,,,,1\n");
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    check_text(test, &look, look_small_low);
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_raw("1800000000000,60000,mean,60,barn,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,976562500,48828124,,,,,,1\n");
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    check_text(test, &look, look_second_low);
}

static void hwwarn_look_stopped(ctest_t *test) {
    core_buf_t look;
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_series(HWWARN_KIT_MINUTES, 5, HWWARN_KIT_CALM_FREE_KIB);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    hwwarn_kit_warn.now_ms = HWWARN_KIT_NOW_MS + 1u;
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_OLD);
    CHECK_EQ_U64(test, core_buf_len(&look), 0);
    hwwarn_kit_reset_plain(hwwarn_kit_usual_wear);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_OLD);
    CHECK_EQ_U64(test, core_buf_len(&look), 0);
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_minute(-1, HWWARN_KIT_CALM_FREE_KIB);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_OLD);
    CHECK_EQ_U64(test, hwwarn_kit_warn.counts.ahead, 1);
    CHECK_EQ_U64(test, core_buf_len(&look), 0);
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_minute(0, HWWARN_KIT_CALM_FREE_KIB);
    hwwarn_kit_minute(6, HWWARN_KIT_CALM_FREE_KIB);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    CHECK_EQ_U64(test, hwwarn_kit_warn.newest_ms, HWWARN_KIT_NOW_MS);
}

typedef struct heat_case {
    int64_t first;
    int64_t cpu_heat;
    int64_t disk_heat;
    const char *wanted;
} heat_case;

static void hwwarn_look_heat_case(ctest_t *test, const heat_case *spec) {
    core_buf_t look;
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_series(HWWARN_KIT_MINUTES, spec->first + 1, HWWARN_KIT_CALM_FREE_KIB);
    for (int64_t ago = spec->first; ago >= 0; ago--) hwwarn_kit_minute_heat(ago, spec->cpu_heat, spec->disk_heat);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    check_text(test, &look, spec->wanted);
}

static void hwwarn_look_heat(ctest_t *test) {
    heat_case hot_cpu = {5, 91, HWWARN_KIT_DISK_HEAT, look_cpu_hot};
    heat_case short_cpu = {4, 91, HWWARN_KIT_DISK_HEAT, look_empty};
    heat_case edge_cpu = {HWWARN_KIT_MINUTES, 90, HWWARN_KIT_DISK_HEAT, look_empty};
    heat_case hot_disk = {5, HWWARN_KIT_CPU_HEAT, 71, look_disk_hot};
    hwwarn_look_heat_case(test, &hot_cpu);
    hwwarn_look_heat_case(test, &short_cpu);
    hwwarn_look_heat_case(test, &edge_cpu);
    hwwarn_look_heat_case(test, &hot_disk);
}

static void put_broken_middle(void) {
    core_str_t good = hwwarn_kit_line(HWLINE_FOLD_MEAN, 200, "barn", HWWARN_KIT_CALM_FREE_KIB);
    core_str_t head = hwwarn_kit_header_str();
    size_t cut_len = good.len - 4u;
    size_t last_comma = good.len - 1u;
    memcpy(look_scratch, good.ptr, cut_len);
    look_scratch[cut_len] = '\n';
    hwwarn_kit_raw_len(look_scratch, cut_len + 1u);
    while (last_comma > 0u && good.ptr[last_comma] != ',') last_comma--;
    memcpy(look_scratch, good.ptr, last_comma);
    look_scratch[last_comma] = '\n';
    hwwarn_kit_raw_len(look_scratch, last_comma + 1u);
    memcpy(look_scratch, head.ptr, head.len);
    for (size_t place = 0; place + 5u <= head.len; place++) {
        if (memcmp(look_scratch + place, "whole", 5u) == 0) memcpy(look_scratch + place, "whale", 5u);
    }
    hwwarn_kit_raw_len(look_scratch, head.len);
}

static void hwwarn_look_broken(ctest_t *test) {
    core_buf_t look;
    core_str_t tail;
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_falling(HWWARN_KIT_MINUTES, 201, 0);
    put_broken_middle();
    hwwarn_kit_falling(200, 0, 0);
    tail = hwwarn_kit_line(HWLINE_FOLD_MEAN, 0, "barn", HWWARN_KIT_CALM_FREE_KIB);
    hwwarn_kit_raw_len(tail.ptr, tail.len / 2u);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    check_text(test, &look, look_falling);
    CHECK_EQ_U64(test, hwwarn_kit_warn.counts.skipped, 4);
}

static void hwwarn_look_future(ctest_t *test) {
    core_buf_t look;
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_falling(HWWARN_KIT_MINUTES, 0, 0);
    hwwarn_kit_minute(-1, 1);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    check_text(test, &look, look_falling);
    CHECK_EQ_U64(test, hwwarn_kit_warn.counts.ahead, 1);
}

static void hwwarn_look_window(ctest_t *test) {
    core_buf_t look;
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_series(422, 0, HWWARN_KIT_CALM_FREE_KIB);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    CHECK_EQ_U64(test, hwwarn_kit_warn.counts.used, 421);
}

static void hwwarn_look_renamed(ctest_t *test) {
    core_buf_t look;
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_falling(HWWARN_KIT_MINUTES, 30, 0);
    for (int64_t ago = 29; ago >= 0; ago--) hwwarn_kit_minute_machine(ago, "shed", 430000000);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    check_text(test, &look, look_empty);
    CHECK_EQ_U64(test, hwwarn_kit_warn.counts.alarms, 0);
    CHECK_EQ_U64(test, hwwarn_kit_warn.counts.renamed, 1);
}

static void hwwarn_look_all_files(ctest_t *test) {
    core_buf_t look;
    char name[PORTS_KFS_NAME_MAX + 1u];
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_falling(HWWARN_KIT_MINUTES, 200, 0);
    hwwarn_kit_set_file("hw1m-20270115T044100000.csv");
    hwwarn_kit_header();
    hwwarn_kit_falling(199, 0, 0);
    hwwarn_kit_put_file("hw1m-20270114T005959999.csv", "bad\n");
    hwwarn_kit_put_file("hw1m-20270115.csv", "bad\n");
    hwwarn_kit_put_file("hw1s-20270115T070000000.csv", "bad\n");
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    check_text(test, &look, look_falling);
    CHECK_EQ_U64(test, hwwarn_kit_warn.counts.skipped, 0);
    hwwarn_kit_reset_plain(hwwarn_kit_usual_wear);
    for (int64_t part = 0; part < 10; part++) {
        int64_t first = HWWARN_KIT_MINUTES - part * 42;
        hwwarn_kit_format_name(first, name, sizeof name);
        hwwarn_kit_set_file(name);
        hwwarn_kit_header();
        hwwarn_kit_series(first, first - 41, HWWARN_KIT_CALM_FREE_KIB);
    }
    hwwarn_kit_format_name(0, name, sizeof name);
    hwwarn_kit_set_file(name);
    hwwarn_kit_header();
    hwwarn_kit_minute(0, HWWARN_KIT_CALM_FREE_KIB);
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    CHECK_EQ_U64(test, hwwarn_kit_warn.counts.used, 421);
}

static void hwwarn_look_folder_fails(ctest_t *test) {
    core_buf_t look;
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_die();
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_INPUT);
    CHECK_EQ_U64(test, core_buf_len(&look), 0);
    hwwarn_kit_reset_plain(hwwarn_kit_usual_wear);
    hwwarn_kit_set_file(hwwarn_kit_first_file);
    hwwarn_kit_put_huge();
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_INPUT);
    CHECK_EQ_U64(test, core_buf_len(&look), 0);
}

CTEST_SUITE(
    "hwwarn_look",
    {"nothing_wrong_is_an_empty_look", hwwarn_look_nothing_wrong},
    {"a_disk_that_fills_is_one_alarm_with_a_time", hwwarn_look_disk_fills},
    {"a_disk_that_stopped_filling_gets_no_time", hwwarn_look_no_longer_fills},
    {"a_disk_that_fills_slowly_is_not_called_full_soon", hwwarn_look_fills_slowly},
    {"a_low_disk_needs_no_forecast", hwwarn_look_disk_low},
    {"a_sampler_that_stopped_gives_no_look", hwwarn_look_stopped},
    {"five_minutes_of_heat_are_an_alarm", hwwarn_look_heat},
    {"broken_lines_are_skipped_and_counted", hwwarn_look_broken},
    {"lines_of_the_future_do_not_count", hwwarn_look_future},
    {"the_window_is_seven_hours", hwwarn_look_window},
    {"another_label_begins_anew", hwwarn_look_renamed},
    {"all_files_of_the_time_are_read", hwwarn_look_all_files},
    {"a_folder_that_fails_gives_no_look", hwwarn_look_folder_fails})
