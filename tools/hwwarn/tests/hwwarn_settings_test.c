#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwwarn/src/hwwarn_parts.h"
#include "tools/hwwarn/tests/hwwarn_kit.h"

static char settings_buf[256];

static void hwwarn_settings_start(ctest_t *test) {
    hwwarn_rules rules;
    CHECK_EQ_U64(test, hwwarn_rules_read((core_str_t){NULL, 0}, core_str_from_cstr("barn"), &rules), 0);
    CHECK_EQ_U64(test, rules.floor[0], 0);
    CHECK_EQ_U64(test, rules.floor[1], 0);
    CHECK_EQ_U64(test, rules.heat[0].limit, 90);
    CHECK_EQ_U64(test, rules.heat[1].limit, 70);
    CHECK_EQ_U64(test, rules.heat[2].limit, 70);
}

static void hwwarn_settings_per_machine(ctest_t *test) {
    core_str_t text = core_str_from_cstr(
        "# ours\n\nfloor barn 0 800\nheat barn disk 60\nheat barn processor 80\nfloor shed 1 5\n");
    hwwarn_rules barn;
    hwwarn_rules shed;
    CHECK_EQ_U64(test, hwwarn_rules_read(text, core_str_from_cstr("barn"), &barn), 0);
    CHECK_EQ_U64(test, barn.floor[0], UINT64_C(800000000000));
    CHECK_EQ_U64(test, barn.floor[1], 0);
    CHECK_EQ_U64(test, barn.heat[0].limit, 80);
    CHECK_EQ_U64(test, barn.heat[1].limit, 60);
    CHECK_EQ_U64(test, barn.heat[2].limit, 60);
    CHECK_EQ_U64(test, hwwarn_rules_read(text, core_str_from_cstr("shed"), &shed), 0);
    CHECK_EQ_U64(test, shed.floor[0], 0);
    CHECK_EQ_U64(test, shed.floor[1], UINT64_C(5000000000));
    CHECK_EQ_U64(test, shed.heat[0].limit, 90);
    CHECK_EQ_U64(test, shed.heat[1].limit, 70);
    CHECK_EQ_U64(test, shed.heat[2].limit, 70);
}

static void hwwarn_settings_later_wins(ctest_t *test) {
    hwwarn_rules rules;
    core_str_t text = core_str_from_cstr("floor barn 0 5\nfloor barn 0 6\n");
    CHECK_EQ_U64(test, hwwarn_rules_read(text, core_str_from_cstr("barn"), &rules), 0);
    CHECK_EQ_U64(test, rules.floor[0], UINT64_C(6000000000));
}

static void hwwarn_settings_wrong_lines(ctest_t *test) {
    static const char *const bad_lines[] = {
        "x\n",
        "floor barn 2 5\n",
        "floor barn 0 0\n",
        "floor barn 0 1000001\n",
        "floor barn 0\n",
        "floor barn 0 5 6\n",
        "floor  barn 0 5\n",
        "floor barn 0 5 \n",
        "Floor barn 0 5\n",
        "floor barn 0 -5\n",
        "heat barn disk1 5\n",
        "heat barn disk 0\n",
        "heat barn disk 151\n",
        "floor barn 0 5",
    };
    static const char *const prefix = "floor barn 0 5\n";
    hwwarn_rules rules;
    for (size_t index = 0; index < sizeof bad_lines / sizeof bad_lines[0]; index++) {
        core_buf_t into;
        (void)core_buf_init(&into, settings_buf, sizeof settings_buf);
        core_buf_put_str(&into, core_str_from_cstr(prefix));
        core_buf_put_str(&into, core_str_from_cstr(bad_lines[index]));
        CHECK_EQ_U64(test, hwwarn_rules_read(core_buf_str(&into), core_str_from_cstr("barn"), &rules), 2);
    }
    CHECK_EQ_U64(test, hwwarn_rules_read(core_str_from_cstr("floor barn 0 5"), core_str_from_cstr("barn"), &rules), 1);
}

static void hwwarn_settings_own_floor(ctest_t *test) {
    static const char *const expected =
        "look-1\thwwarn\t1800000000000\t1\n"
        "alarm-1\tdisk-low\tbarn disk 0\t1799974800000\t\t\t"
        "barn disk 0 is almost full\tLess space is free than its floor of 800 GB.\n";
    core_buf_t look;
    hwwarn_kit_reset(hwwarn_kit_usual_wear);
    hwwarn_kit_series(HWWARN_KIT_MINUTES, 0, HWWARN_KIT_CALM_FREE_KIB);
    hwwarn_kit_warn.settings = core_str_from_cstr("floor barn 0 800\n");
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_DONE);
    CHECK(test, core_str_eq(core_buf_str(&look), core_str_from_cstr(expected)));
    hwwarn_kit_warn.settings = core_str_from_cstr("floor barn 0 800\nwrong\n");
    CHECK_EQ_U64(test, hwwarn_kit_run(&look), HWWARN_SETTINGS);
    CHECK_EQ_U64(test, hwwarn_kit_warn.counts.wrong_setting, 2);
    CHECK_EQ_U64(test, core_buf_len(&look), 0);
}

CTEST_SUITE(
    "hwwarn_settings",
    {"the_start_values", hwwarn_settings_start},
    {"each_machine_has_its_own", hwwarn_settings_per_machine},
    {"a_later_line_wins", hwwarn_settings_later_wins},
    {"each_wrong_line_is_named", hwwarn_settings_wrong_lines},
    {"a_floor_of_our_own_is_used", hwwarn_settings_own_floor})
