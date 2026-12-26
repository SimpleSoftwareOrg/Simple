#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "tools/lake/placegrow/tests/placegrow_kit.h"

static const char base_machines_text[] =
    "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n"
    "alpha\t8000\t1000\t4000000\t8000000\t\t\t60\n"
    "beta\t16000\t900\t6000000\t9000000\t100\t200\t30\n";

static const char choices_head[] = "choice\tchange\tvalue\n";

static char text_buf[16384];
static placereplay_machines many_base;

static uint32_t parse(const char *text, const placereplay_machines *base) {
    return placegrow_read_choices(core_str_from_cstr(text), base, placegrow_kit_choices());
}

static void check_refused(ctest_t *test, const char *text, uint32_t wanted_line, placegrow_refuse wanted_reason) {
    const placereplay_machines *base = placegrow_kit_machines(base_machines_text);
    CHECK_EQ_U64(test, parse(text, base), wanted_line);
    CHECK_EQ_U64(test, placegrow_kit_choices()->refuse, wanted_reason);
    CHECK(test, strlen(placegrow_refuse_text(wanted_reason)) > 0);
}

static void t_an_unknown_machine_in_a_choice_is_refused(ctest_t *test) {
    static const char text[] =
        "choice\tchange\tvalue\n"
        "grow_mem\tmemory\talpha\t2\n"
        "bad_ref\tmemory\tghost\t2\n";
    check_refused(test, text, 3, PLACEGROW_REFUSE_UNKNOWN_MACHINE);
}

static void put_machine_row(core_buf_t *buf, uint32_t number) {
    core_buf_put_char(buf, 'm');
    core_buf_put_u64(buf, number);
    core_buf_put_str(buf, core_str_from_cstr("\t4000\t1000\t1000000\t2000000\t\t\t10\n"));
}

static void make_base_machines(uint32_t count) {
    core_buf_t buf;
    placegrow_kit_require(core_buf_init(&buf, text_buf, sizeof text_buf));
    core_buf_put_str(&buf, core_str_from_cstr("name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n"));
    for (uint32_t index = 1; index <= count; index++) put_machine_row(&buf, index);
    placegrow_kit_require(!core_buf_overflow(&buf));
    placegrow_kit_require(placereplay_read_machines(core_buf_str(&buf), &many_base) == 0);
}

static void t_more_than_24_machines_is_refused(ctest_t *test) {
    static const char add_one[] =
        "choice\tchange\tvalue\n"
        "extra\tadd\textra1\t4000\t1000\t1000000\t2000000\t\t\t10\n";
    static const char add_two[] =
        "choice\tchange\tvalue\n"
        "extra\tadd\textra1\t4000\t1000\t1000000\t2000000\t\t\t10\n"
        "extra\tadd\textra2\t4000\t1000\t1000000\t2000000\t\t\t10\n";
    make_base_machines(PLACEREPLAY_MACHINES - 1u);
    CHECK_EQ_U64(test, parse(add_one, &many_base), 0);
    CHECK_EQ_U64(test, placegrow_kit_choices()->built[0].count, PLACEREPLAY_MACHINES);
    CHECK_EQ_U64(test, parse(add_two, &many_base), 3);
    CHECK_EQ_U64(test, placegrow_kit_choices()->refuse, PLACEGROW_REFUSE_TOO_MANY_MACHINES);
    make_base_machines(PLACEREPLAY_MACHINES);
    CHECK_EQ_U64(test, parse(add_one, &many_base), 2);
    CHECK_EQ_U64(test, placegrow_kit_choices()->refuse, PLACEGROW_REFUSE_TOO_MANY_MACHINES);
    many_base.count = PLACEREPLAY_MACHINES + 1u;
    CHECK_EQ_U64(test, parse(choices_head, &many_base), 1);
    CHECK_EQ_U64(test, placegrow_kit_choices()->refuse, PLACEGROW_REFUSE_TOO_MANY_MACHINES);
}

static void t_disk_choice_and_multi_line_choice_work(ctest_t *test) {
    static const char text[] =
        "choice\tchange\tvalue\n"
        "combo\tadd\tgamma\t12000\t1000\t5000000\t6000000\t\t\t20\n"
        "disk_up\tdisk\tbeta\t3\n"
        "combo\tmemory\talpha\t2\n"
        "combo\tprocessors\tgamma\t2\n";
    const placereplay_machines *base = placegrow_kit_machines(base_machines_text);
    const placegrow_choices *choices = placegrow_kit_choices();
    CHECK_EQ_U64(test, parse(text, base), 0);
    CHECK_EQ_U64(test, choices->choice_count, 2);
    CHECK_EQ_U64(test, choices->change_count, 4);
    CHECK_EQ_U64(test, choices->built[0].count, 3);
    CHECK_EQ_U64(test, choices->built[0].rows[0].size.memory_kib, 8000000);
    CHECK_EQ_U64(test, choices->built[0].rows[2].size.processor_milli, 24000);
    CHECK(test, core_str_eq(choices->built[0].rows[2].name, core_str_from_cstr("gamma")));
    CHECK_EQ_U64(test, choices->built[1].count, 2);
    CHECK_EQ_U64(test, choices->built[1].rows[1].size.space_kib, 27000000);
    CHECK_EQ_U64(test, choices->built[1].rows[1].size.disk_operations_per_s, 100);
}

static void put_choice_line(core_buf_t *buf, uint32_t choice_num) {
    core_buf_put_str(buf, core_str_from_cstr("opt"));
    core_buf_put_u64(buf, choice_num);
    core_buf_put_str(buf, core_str_from_cstr("\tmemory\talpha\t1\n"));
}

static void t_choice_limits_at_and_above_the_bound(ctest_t *test) {
    const placereplay_machines *base = placegrow_kit_machines(base_machines_text);
    core_buf_t buf;
    placegrow_kit_require(core_buf_init(&buf, text_buf, sizeof text_buf));
    core_buf_put_str(&buf, core_str_from_cstr(choices_head));
    for (uint32_t index = 1; index <= PLACEGROW_CHOICES; index++) put_choice_line(&buf, index);
    CHECK_EQ_U64(test, parse(core_buf_cstr(&buf), base), 0);
    put_choice_line(&buf, PLACEGROW_CHOICES + 1u);
    CHECK_EQ_U64(test, parse(core_buf_cstr(&buf), base), PLACEGROW_CHOICES + 2u);
    CHECK_EQ_U64(test, placegrow_kit_choices()->refuse, PLACEGROW_REFUSE_TOO_MANY_CHOICES);
    placegrow_kit_require(core_buf_init(&buf, text_buf, sizeof text_buf));
    core_buf_put_str(&buf, core_str_from_cstr(choices_head));
    for (uint32_t index = 1; index <= PLACEGROW_CHANGES; index++) put_choice_line(&buf, 1);
    CHECK_EQ_U64(test, parse(core_buf_cstr(&buf), base), 0);
    put_choice_line(&buf, 1);
    CHECK_EQ_U64(test, parse(core_buf_cstr(&buf), base), PLACEGROW_CHANGES + 2u);
    CHECK_EQ_U64(test, placegrow_kit_choices()->refuse, PLACEGROW_REFUSE_TOO_MANY_CHANGES);
}

static void t_each_bad_choice_line_is_refused_with_its_number(ctest_t *test) {
    check_refused(test, "bad\theader\n", 1, PLACEGROW_REFUSE_SYNTAX);
    check_refused(test, "choice\tchange\tvalue", 1, PLACEGROW_REFUSE_SYNTAX);
    check_refused(test, "choice\tchange\tvalue\nno_end\tmemory\talpha\t2", 2, PLACEGROW_REFUSE_SYNTAX);
    check_refused(test, "choice\tchange\tvalue\n\tmemory\talpha\t2\n", 2, PLACEGROW_REFUSE_NAME);
    check_refused(test, "choice\tchange\tvalue\nbad name\tmemory\talpha\t2\n", 2, PLACEGROW_REFUSE_NAME);
    check_refused(test, "choice\tchange\tvalue\ntoday\tmemory\talpha\t2\n", 2, PLACEGROW_REFUSE_RESERVED);
    check_refused(test, "choice\tchange\tvalue\none\tspeed\talpha\t2\n", 2, PLACEGROW_REFUSE_CHANGE);
    check_refused(test, "choice\tchange\tvalue\none\tadd\talpha\t4000\t1000\t1000\t1000\t\t\t10\n", 2,
                  PLACEGROW_REFUSE_DUPLICATE_MACHINE);
    check_refused(test, "choice\tchange\tvalue\none\tadd\tbad\t0\t1000\t1000\t1000\t\t\t10\n", 2, PLACEGROW_REFUSE_SYNTAX);
    check_refused(test, "choice\tchange\tvalue\none\tadd\tbad\t4000\t1000\t1000\t1000\t\t\t10\textra\n", 2, PLACEGROW_REFUSE_SYNTAX);
    check_refused(test, "choice\tchange\tvalue\none\tmemory\talpha\t0\n", 2, PLACEGROW_REFUSE_FACTOR);
    check_refused(test, "choice\tchange\tvalue\none\tmemory\talpha\t02\n", 2, PLACEGROW_REFUSE_FACTOR);
    check_refused(test, "choice\tchange\tvalue\none\tmemory\talpha\t2\textra\n", 2, PLACEGROW_REFUSE_SYNTAX);
    check_refused(test, "choice\tchange\tvalue\none\tmemory\talpha\n", 2, PLACEGROW_REFUSE_SYNTAX);
    check_refused(test, "choice\tchange\tvalue\none\tmemory\talpha\t2000\n", 2, PLACEGROW_REFUSE_OVERFLOW);
}

static void t_name_and_factor_limits_at_and_above_the_bound(ctest_t *test) {
    static const char unit_machine[] =
        "name\tcpu_milli\tspeed\tmemory_kib\tspace_kib\tdisk_ops\tnet_kib\theld_s\n"
        "unit\t2147483647\t1000\t1\t1431655765\t\t\t60\n";
    const placereplay_machines *base = placegrow_kit_machines(base_machines_text);
    const placegrow_choices *choices = placegrow_kit_choices();
    CHECK_EQ_U64(test, parse("choice\tchange\tvalue\nabcdefghijabcdefghijabcdefghijab\tmemory\talpha\t2\n", base), 0);
    CHECK_EQ_U64(test, choices->names[0].len, PLACEREPLAY_NAME_BYTES);
    check_refused(test, "choice\tchange\tvalue\nabcdefghijabcdefghijabcdefghijabc\tmemory\talpha\t2\n", 2, PLACEGROW_REFUSE_NAME);
    base = placegrow_kit_machines(unit_machine);
    CHECK_EQ_U64(test, parse("choice\tchange\tvalue\none\tmemory\tunit\t4294967294\n", base), 0);
    CHECK_EQ_U64(test, choices->built[0].rows[0].size.memory_kib, DEMAND_LARGEST);
    CHECK_EQ_U64(test, parse("choice\tchange\tvalue\none\tmemory\tunit\t4294967295\n", base), 2);
    CHECK_EQ_U64(test, choices->refuse, PLACEGROW_REFUSE_FACTOR);
    CHECK_EQ_U64(test, parse("choice\tchange\tvalue\none\tprocessors\tunit\t2\n", base), 0);
    CHECK_EQ_U64(test, choices->built[0].rows[0].size.processor_milli, DEMAND_LARGEST);
    CHECK_EQ_U64(test, parse("choice\tchange\tvalue\none\tdisk\tunit\t3\n", base), 2);
    CHECK_EQ_U64(test, choices->refuse, PLACEGROW_REFUSE_OVERFLOW);
}

static void t_empty_choices_file_is_accepted(ctest_t *test) {
    const placereplay_machines *base = placegrow_kit_machines(base_machines_text);
    CHECK_EQ_U64(test, parse(choices_head, base), 0);
    CHECK_EQ_U64(test, placegrow_kit_choices()->choice_count, 0);
    CHECK_EQ_U64(test, placegrow_kit_choices()->change_count, 0);
}

static void t_same_machine_name_in_different_choices_is_allowed(ctest_t *test) {
    static const char text[] =
        "choice\tchange\tvalue\n"
        "first\tadd\textra\t4000\t1000\t1000000\t2000000\t\t\t10\n"
        "second\tadd\textra\t8000\t1000\t2000000\t2000000\t\t\t10\n";
    const placereplay_machines *base = placegrow_kit_machines(base_machines_text);
    CHECK_EQ_U64(test, parse(text, base), 0);
    CHECK_EQ_U64(test, placegrow_kit_choices()->choice_count, 2);
    CHECK_EQ_U64(test, placegrow_kit_choices()->built[0].rows[2].size.processor_milli, 4000);
    CHECK_EQ_U64(test, placegrow_kit_choices()->built[1].rows[2].size.processor_milli, 8000);
}

CTEST_SUITE("placegrow_choices",
            {"an_unknown_machine_in_a_choice_is_refused", t_an_unknown_machine_in_a_choice_is_refused},
            {"more_than_24_machines_is_refused", t_more_than_24_machines_is_refused},
            {"disk_choice_and_multi_line_choice_work", t_disk_choice_and_multi_line_choice_work},
            {"choice_limits_at_and_above_the_bound", t_choice_limits_at_and_above_the_bound},
            {"name_and_factor_limits_at_and_above_the_bound", t_name_and_factor_limits_at_and_above_the_bound},
            {"each_bad_choice_line_is_refused_with_its_number", t_each_bad_choice_line_is_refused_with_its_number},
            {"empty_choices_file_is_accepted", t_empty_choices_file_is_accepted},
            {"same_machine_name_in_different_choices_is_allowed", t_same_machine_name_in_different_choices_is_allowed})
