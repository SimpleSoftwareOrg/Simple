#include <string.h>

#include "apps/demo/file/demo_b_so_bytes.h"
#include "apps/demo/host/tests/harm_kit.h"
#include "apps/demo/host/tests/life.h"
#include "ctest/ctest.h"

enum { SHARES = 96, STEPS_LEAST = 40, RANDOM_KILLS = 4, RANDOM_CALLS = 1500, READING_CALLS = 60, RANDOM_US = 400000 };

static life_answer answer;

static void check_steps(ctest_t *test, uint32_t first) {
    const steps_order order = {.after_exchange = HARM_AFTER_EXCHANGE, .files_before = HARM_FILES_BEFORE, .from_its_opening = true};
    CHECK_EQ_STR(test, harm_over((harm_share){.order = order, .first = first, .shares = SHARES, .least = STEPS_LEAST}), "right");
}

static void t_a_kill_at_a_random_call(ctest_t *test) {
    CHECK(test, harm_lay_more());
    for (uint32_t seed = 1; seed <= RANDOM_KILLS; seed++) {
        steps_seen steps = {.calls = 0};
        steps_order order = {.harm_at = harm_drawn(seed, RANDOM_CALLS), .after_exchange = HARM_AFTER_EXCHANGE, .every_call = true};
        CHECK_EQ_STR(test, harm_at(order, &steps), "right");
    }
}

static void t_a_kill_while_the_file_is_read(ctest_t *test) {
    CHECK(test, harm_lay_more());
    for (uint32_t seed = 1; seed <= RANDOM_KILLS; seed++) {
        steps_seen steps = {.calls = 0};
        steps_order order = {.harm_at = harm_drawn(seed, READING_CALLS), .after_exchange = HARM_AFTER_EXCHANGE,
                             .files_before = HARM_FILES_BEFORE, .every_call = true};
        CHECK_EQ_STR(test, harm_at(order, &steps), "right");
    }
}

static void t_a_kill_at_a_random_moment(ctest_t *test) {
    CHECK(test, harm_lay_more());
    for (uint32_t seed = 1; seed <= RANDOM_KILLS; seed++) {
        CHECK(test, life_restore() && life_start() && harm_client_begins());
        life_pause(harm_drawn(seed + RANDOM_KILLS, RANDOM_US));
        life_kill();
        CHECK(test, harm_client_ends());
        CHECK_EQ_STR(test, harm_holds(true) ? "right" : harm_problem(), "right");
    }
}

static bool the_first_one_answers(void) {
    return life_serves() && life_ask(life_hello, &answer) && strstr(answer.text, "\"0.1.0\"") != NULL;
}

static bool the_second_one_answers(void) {
    return life_serves() && life_ask(life_hello, &answer) && strstr(answer.text, "\"0.2.0\"") != NULL;
}

static void t_two_kills_and_the_first_one_stays(ctest_t *test) {
    CHECK(test, harm_lay((order_kit_file){.bytes = demo_b_so_bytes, .size = demo_b_so_bytes_len, .number = 2}));
    CHECK(test, life_start() && life_said("exchanged; requests waited"));
    life_kill();
    CHECK(test, life_start() && the_second_one_answers());
    life_kill();
    CHECK(test, life_start() && life_said("the program ended twice with this application") && the_first_one_answers());
    CHECK_EQ_I64(test, life_stop(), 0);
}

static void t_steps_00(ctest_t *test) { check_steps(test, 0); }
static void t_steps_01(ctest_t *test) { check_steps(test, 1); }
static void t_steps_02(ctest_t *test) { check_steps(test, 2); }
static void t_steps_03(ctest_t *test) { check_steps(test, 3); }
static void t_steps_04(ctest_t *test) { check_steps(test, 4); }
static void t_steps_05(ctest_t *test) { check_steps(test, 5); }
static void t_steps_06(ctest_t *test) { check_steps(test, 6); }
static void t_steps_07(ctest_t *test) { check_steps(test, 7); }
static void t_steps_08(ctest_t *test) { check_steps(test, 8); }
static void t_steps_09(ctest_t *test) { check_steps(test, 9); }
static void t_steps_10(ctest_t *test) { check_steps(test, 10); }
static void t_steps_11(ctest_t *test) { check_steps(test, 11); }
static void t_steps_12(ctest_t *test) { check_steps(test, 12); }
static void t_steps_13(ctest_t *test) { check_steps(test, 13); }
static void t_steps_14(ctest_t *test) { check_steps(test, 14); }
static void t_steps_15(ctest_t *test) { check_steps(test, 15); }
static void t_steps_16(ctest_t *test) { check_steps(test, 16); }
static void t_steps_17(ctest_t *test) { check_steps(test, 17); }
static void t_steps_18(ctest_t *test) { check_steps(test, 18); }
static void t_steps_19(ctest_t *test) { check_steps(test, 19); }
static void t_steps_20(ctest_t *test) { check_steps(test, 20); }
static void t_steps_21(ctest_t *test) { check_steps(test, 21); }
static void t_steps_22(ctest_t *test) { check_steps(test, 22); }
static void t_steps_23(ctest_t *test) { check_steps(test, 23); }
static void t_steps_24(ctest_t *test) { check_steps(test, 24); }
static void t_steps_25(ctest_t *test) { check_steps(test, 25); }
static void t_steps_26(ctest_t *test) { check_steps(test, 26); }
static void t_steps_27(ctest_t *test) { check_steps(test, 27); }
static void t_steps_28(ctest_t *test) { check_steps(test, 28); }
static void t_steps_29(ctest_t *test) { check_steps(test, 29); }
static void t_steps_30(ctest_t *test) { check_steps(test, 30); }
static void t_steps_31(ctest_t *test) { check_steps(test, 31); }
static void t_steps_32(ctest_t *test) { check_steps(test, 32); }
static void t_steps_33(ctest_t *test) { check_steps(test, 33); }
static void t_steps_34(ctest_t *test) { check_steps(test, 34); }
static void t_steps_35(ctest_t *test) { check_steps(test, 35); }
static void t_steps_36(ctest_t *test) { check_steps(test, 36); }
static void t_steps_37(ctest_t *test) { check_steps(test, 37); }
static void t_steps_38(ctest_t *test) { check_steps(test, 38); }
static void t_steps_39(ctest_t *test) { check_steps(test, 39); }
static void t_steps_40(ctest_t *test) { check_steps(test, 40); }
static void t_steps_41(ctest_t *test) { check_steps(test, 41); }
static void t_steps_42(ctest_t *test) { check_steps(test, 42); }
static void t_steps_43(ctest_t *test) { check_steps(test, 43); }
static void t_steps_44(ctest_t *test) { check_steps(test, 44); }
static void t_steps_45(ctest_t *test) { check_steps(test, 45); }
static void t_steps_46(ctest_t *test) { check_steps(test, 46); }
static void t_steps_47(ctest_t *test) { check_steps(test, 47); }
static void t_steps_48(ctest_t *test) { check_steps(test, 48); }
static void t_steps_49(ctest_t *test) { check_steps(test, 49); }
static void t_steps_50(ctest_t *test) { check_steps(test, 50); }
static void t_steps_51(ctest_t *test) { check_steps(test, 51); }
static void t_steps_52(ctest_t *test) { check_steps(test, 52); }
static void t_steps_53(ctest_t *test) { check_steps(test, 53); }
static void t_steps_54(ctest_t *test) { check_steps(test, 54); }
static void t_steps_55(ctest_t *test) { check_steps(test, 55); }
static void t_steps_56(ctest_t *test) { check_steps(test, 56); }
static void t_steps_57(ctest_t *test) { check_steps(test, 57); }
static void t_steps_58(ctest_t *test) { check_steps(test, 58); }
static void t_steps_59(ctest_t *test) { check_steps(test, 59); }
static void t_steps_60(ctest_t *test) { check_steps(test, 60); }
static void t_steps_61(ctest_t *test) { check_steps(test, 61); }
static void t_steps_62(ctest_t *test) { check_steps(test, 62); }
static void t_steps_63(ctest_t *test) { check_steps(test, 63); }
static void t_steps_64(ctest_t *test) { check_steps(test, 64); }
static void t_steps_65(ctest_t *test) { check_steps(test, 65); }
static void t_steps_66(ctest_t *test) { check_steps(test, 66); }
static void t_steps_67(ctest_t *test) { check_steps(test, 67); }
static void t_steps_68(ctest_t *test) { check_steps(test, 68); }
static void t_steps_69(ctest_t *test) { check_steps(test, 69); }
static void t_steps_70(ctest_t *test) { check_steps(test, 70); }
static void t_steps_71(ctest_t *test) { check_steps(test, 71); }
static void t_steps_72(ctest_t *test) { check_steps(test, 72); }
static void t_steps_73(ctest_t *test) { check_steps(test, 73); }
static void t_steps_74(ctest_t *test) { check_steps(test, 74); }
static void t_steps_75(ctest_t *test) { check_steps(test, 75); }
static void t_steps_76(ctest_t *test) { check_steps(test, 76); }
static void t_steps_77(ctest_t *test) { check_steps(test, 77); }
static void t_steps_78(ctest_t *test) { check_steps(test, 78); }
static void t_steps_79(ctest_t *test) { check_steps(test, 79); }
static void t_steps_80(ctest_t *test) { check_steps(test, 80); }
static void t_steps_81(ctest_t *test) { check_steps(test, 81); }
static void t_steps_82(ctest_t *test) { check_steps(test, 82); }
static void t_steps_83(ctest_t *test) { check_steps(test, 83); }
static void t_steps_84(ctest_t *test) { check_steps(test, 84); }
static void t_steps_85(ctest_t *test) { check_steps(test, 85); }
static void t_steps_86(ctest_t *test) { check_steps(test, 86); }
static void t_steps_87(ctest_t *test) { check_steps(test, 87); }
static void t_steps_88(ctest_t *test) { check_steps(test, 88); }
static void t_steps_89(ctest_t *test) { check_steps(test, 89); }
static void t_steps_90(ctest_t *test) { check_steps(test, 90); }
static void t_steps_91(ctest_t *test) { check_steps(test, 91); }
static void t_steps_92(ctest_t *test) { check_steps(test, 92); }
static void t_steps_93(ctest_t *test) { check_steps(test, 93); }
static void t_steps_94(ctest_t *test) { check_steps(test, 94); }
static void t_steps_95(ctest_t *test) { check_steps(test, 95); }

CTEST_SUITE("kill",
            {"a_kill_at_a_random_call", t_a_kill_at_a_random_call},
            {"a_kill_while_the_file_is_read", t_a_kill_while_the_file_is_read},
            {"a_kill_at_a_random_moment", t_a_kill_at_a_random_moment},
            {"two_kills_and_the_first_one_stays", t_two_kills_and_the_first_one_stays},
            {"steps_00", t_steps_00}, {"steps_01", t_steps_01}, {"steps_02", t_steps_02}, {"steps_03", t_steps_03}, {"steps_04", t_steps_04},
            {"steps_05", t_steps_05}, {"steps_06", t_steps_06}, {"steps_07", t_steps_07}, {"steps_08", t_steps_08}, {"steps_09", t_steps_09},
            {"steps_10", t_steps_10}, {"steps_11", t_steps_11}, {"steps_12", t_steps_12}, {"steps_13", t_steps_13}, {"steps_14", t_steps_14},
            {"steps_15", t_steps_15}, {"steps_16", t_steps_16}, {"steps_17", t_steps_17}, {"steps_18", t_steps_18}, {"steps_19", t_steps_19},
            {"steps_20", t_steps_20}, {"steps_21", t_steps_21}, {"steps_22", t_steps_22}, {"steps_23", t_steps_23}, {"steps_24", t_steps_24},
            {"steps_25", t_steps_25}, {"steps_26", t_steps_26}, {"steps_27", t_steps_27}, {"steps_28", t_steps_28}, {"steps_29", t_steps_29},
            {"steps_30", t_steps_30}, {"steps_31", t_steps_31}, {"steps_32", t_steps_32}, {"steps_33", t_steps_33}, {"steps_34", t_steps_34},
            {"steps_35", t_steps_35}, {"steps_36", t_steps_36}, {"steps_37", t_steps_37}, {"steps_38", t_steps_38}, {"steps_39", t_steps_39},
            {"steps_40", t_steps_40}, {"steps_41", t_steps_41}, {"steps_42", t_steps_42}, {"steps_43", t_steps_43}, {"steps_44", t_steps_44},
            {"steps_45", t_steps_45}, {"steps_46", t_steps_46}, {"steps_47", t_steps_47}, {"steps_48", t_steps_48}, {"steps_49", t_steps_49},
            {"steps_50", t_steps_50}, {"steps_51", t_steps_51}, {"steps_52", t_steps_52}, {"steps_53", t_steps_53}, {"steps_54", t_steps_54},
            {"steps_55", t_steps_55}, {"steps_56", t_steps_56}, {"steps_57", t_steps_57}, {"steps_58", t_steps_58}, {"steps_59", t_steps_59},
            {"steps_60", t_steps_60}, {"steps_61", t_steps_61}, {"steps_62", t_steps_62}, {"steps_63", t_steps_63}, {"steps_64", t_steps_64},
            {"steps_65", t_steps_65}, {"steps_66", t_steps_66}, {"steps_67", t_steps_67}, {"steps_68", t_steps_68}, {"steps_69", t_steps_69},
            {"steps_70", t_steps_70}, {"steps_71", t_steps_71}, {"steps_72", t_steps_72}, {"steps_73", t_steps_73}, {"steps_74", t_steps_74},
            {"steps_75", t_steps_75}, {"steps_76", t_steps_76}, {"steps_77", t_steps_77}, {"steps_78", t_steps_78}, {"steps_79", t_steps_79},
            {"steps_80", t_steps_80}, {"steps_81", t_steps_81}, {"steps_82", t_steps_82}, {"steps_83", t_steps_83}, {"steps_84", t_steps_84},
            {"steps_85", t_steps_85}, {"steps_86", t_steps_86}, {"steps_87", t_steps_87}, {"steps_88", t_steps_88}, {"steps_89", t_steps_89},
            {"steps_90", t_steps_90}, {"steps_91", t_steps_91}, {"steps_92", t_steps_92}, {"steps_93", t_steps_93}, {"steps_94", t_steps_94},
            {"steps_95", t_steps_95})
