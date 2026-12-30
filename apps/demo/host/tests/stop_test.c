#include <stdint.h>

#include "apps/demo/host/tests/harm_kit.h"
#include "ctest/ctest.h"

enum { SHARES = 96, LEAST = 40, ENDS_WITHIN_MS = 5000 };

static void check_stop(ctest_t *test, uint32_t first) {
    const steps_order order = {.harm = STEPS_STOP, .runs_on_ms = ENDS_WITHIN_MS, .after_exchange = HARM_AFTER_EXCHANGE, .files_before = HARM_FILES_BEFORE,
                               .from_its_opening = true};
    CHECK_EQ_STR(test, harm_over((harm_share){.order = order, .first = first, .shares = SHARES, .least = LEAST}), "right");
}

static void t_stop_00(ctest_t *test) { check_stop(test, 0); }
static void t_stop_01(ctest_t *test) { check_stop(test, 1); }
static void t_stop_02(ctest_t *test) { check_stop(test, 2); }
static void t_stop_03(ctest_t *test) { check_stop(test, 3); }
static void t_stop_04(ctest_t *test) { check_stop(test, 4); }
static void t_stop_05(ctest_t *test) { check_stop(test, 5); }
static void t_stop_06(ctest_t *test) { check_stop(test, 6); }
static void t_stop_07(ctest_t *test) { check_stop(test, 7); }
static void t_stop_08(ctest_t *test) { check_stop(test, 8); }
static void t_stop_09(ctest_t *test) { check_stop(test, 9); }
static void t_stop_10(ctest_t *test) { check_stop(test, 10); }
static void t_stop_11(ctest_t *test) { check_stop(test, 11); }
static void t_stop_12(ctest_t *test) { check_stop(test, 12); }
static void t_stop_13(ctest_t *test) { check_stop(test, 13); }
static void t_stop_14(ctest_t *test) { check_stop(test, 14); }
static void t_stop_15(ctest_t *test) { check_stop(test, 15); }
static void t_stop_16(ctest_t *test) { check_stop(test, 16); }
static void t_stop_17(ctest_t *test) { check_stop(test, 17); }
static void t_stop_18(ctest_t *test) { check_stop(test, 18); }
static void t_stop_19(ctest_t *test) { check_stop(test, 19); }
static void t_stop_20(ctest_t *test) { check_stop(test, 20); }
static void t_stop_21(ctest_t *test) { check_stop(test, 21); }
static void t_stop_22(ctest_t *test) { check_stop(test, 22); }
static void t_stop_23(ctest_t *test) { check_stop(test, 23); }
static void t_stop_24(ctest_t *test) { check_stop(test, 24); }
static void t_stop_25(ctest_t *test) { check_stop(test, 25); }
static void t_stop_26(ctest_t *test) { check_stop(test, 26); }
static void t_stop_27(ctest_t *test) { check_stop(test, 27); }
static void t_stop_28(ctest_t *test) { check_stop(test, 28); }
static void t_stop_29(ctest_t *test) { check_stop(test, 29); }
static void t_stop_30(ctest_t *test) { check_stop(test, 30); }
static void t_stop_31(ctest_t *test) { check_stop(test, 31); }
static void t_stop_32(ctest_t *test) { check_stop(test, 32); }
static void t_stop_33(ctest_t *test) { check_stop(test, 33); }
static void t_stop_34(ctest_t *test) { check_stop(test, 34); }
static void t_stop_35(ctest_t *test) { check_stop(test, 35); }
static void t_stop_36(ctest_t *test) { check_stop(test, 36); }
static void t_stop_37(ctest_t *test) { check_stop(test, 37); }
static void t_stop_38(ctest_t *test) { check_stop(test, 38); }
static void t_stop_39(ctest_t *test) { check_stop(test, 39); }
static void t_stop_40(ctest_t *test) { check_stop(test, 40); }
static void t_stop_41(ctest_t *test) { check_stop(test, 41); }
static void t_stop_42(ctest_t *test) { check_stop(test, 42); }
static void t_stop_43(ctest_t *test) { check_stop(test, 43); }
static void t_stop_44(ctest_t *test) { check_stop(test, 44); }
static void t_stop_45(ctest_t *test) { check_stop(test, 45); }
static void t_stop_46(ctest_t *test) { check_stop(test, 46); }
static void t_stop_47(ctest_t *test) { check_stop(test, 47); }
static void t_stop_48(ctest_t *test) { check_stop(test, 48); }
static void t_stop_49(ctest_t *test) { check_stop(test, 49); }
static void t_stop_50(ctest_t *test) { check_stop(test, 50); }
static void t_stop_51(ctest_t *test) { check_stop(test, 51); }
static void t_stop_52(ctest_t *test) { check_stop(test, 52); }
static void t_stop_53(ctest_t *test) { check_stop(test, 53); }
static void t_stop_54(ctest_t *test) { check_stop(test, 54); }
static void t_stop_55(ctest_t *test) { check_stop(test, 55); }
static void t_stop_56(ctest_t *test) { check_stop(test, 56); }
static void t_stop_57(ctest_t *test) { check_stop(test, 57); }
static void t_stop_58(ctest_t *test) { check_stop(test, 58); }
static void t_stop_59(ctest_t *test) { check_stop(test, 59); }
static void t_stop_60(ctest_t *test) { check_stop(test, 60); }
static void t_stop_61(ctest_t *test) { check_stop(test, 61); }
static void t_stop_62(ctest_t *test) { check_stop(test, 62); }
static void t_stop_63(ctest_t *test) { check_stop(test, 63); }
static void t_stop_64(ctest_t *test) { check_stop(test, 64); }
static void t_stop_65(ctest_t *test) { check_stop(test, 65); }
static void t_stop_66(ctest_t *test) { check_stop(test, 66); }
static void t_stop_67(ctest_t *test) { check_stop(test, 67); }
static void t_stop_68(ctest_t *test) { check_stop(test, 68); }
static void t_stop_69(ctest_t *test) { check_stop(test, 69); }
static void t_stop_70(ctest_t *test) { check_stop(test, 70); }
static void t_stop_71(ctest_t *test) { check_stop(test, 71); }
static void t_stop_72(ctest_t *test) { check_stop(test, 72); }
static void t_stop_73(ctest_t *test) { check_stop(test, 73); }
static void t_stop_74(ctest_t *test) { check_stop(test, 74); }
static void t_stop_75(ctest_t *test) { check_stop(test, 75); }
static void t_stop_76(ctest_t *test) { check_stop(test, 76); }
static void t_stop_77(ctest_t *test) { check_stop(test, 77); }
static void t_stop_78(ctest_t *test) { check_stop(test, 78); }
static void t_stop_79(ctest_t *test) { check_stop(test, 79); }
static void t_stop_80(ctest_t *test) { check_stop(test, 80); }
static void t_stop_81(ctest_t *test) { check_stop(test, 81); }
static void t_stop_82(ctest_t *test) { check_stop(test, 82); }
static void t_stop_83(ctest_t *test) { check_stop(test, 83); }
static void t_stop_84(ctest_t *test) { check_stop(test, 84); }
static void t_stop_85(ctest_t *test) { check_stop(test, 85); }
static void t_stop_86(ctest_t *test) { check_stop(test, 86); }
static void t_stop_87(ctest_t *test) { check_stop(test, 87); }
static void t_stop_88(ctest_t *test) { check_stop(test, 88); }
static void t_stop_89(ctest_t *test) { check_stop(test, 89); }
static void t_stop_90(ctest_t *test) { check_stop(test, 90); }
static void t_stop_91(ctest_t *test) { check_stop(test, 91); }
static void t_stop_92(ctest_t *test) { check_stop(test, 92); }
static void t_stop_93(ctest_t *test) { check_stop(test, 93); }
static void t_stop_94(ctest_t *test) { check_stop(test, 94); }
static void t_stop_95(ctest_t *test) { check_stop(test, 95); }

CTEST_SUITE("stop",
            {"stop_00", t_stop_00}, {"stop_01", t_stop_01}, {"stop_02", t_stop_02}, {"stop_03", t_stop_03}, {"stop_04", t_stop_04},
            {"stop_05", t_stop_05}, {"stop_06", t_stop_06}, {"stop_07", t_stop_07}, {"stop_08", t_stop_08}, {"stop_09", t_stop_09},
            {"stop_10", t_stop_10}, {"stop_11", t_stop_11}, {"stop_12", t_stop_12}, {"stop_13", t_stop_13}, {"stop_14", t_stop_14},
            {"stop_15", t_stop_15}, {"stop_16", t_stop_16}, {"stop_17", t_stop_17}, {"stop_18", t_stop_18}, {"stop_19", t_stop_19},
            {"stop_20", t_stop_20}, {"stop_21", t_stop_21}, {"stop_22", t_stop_22}, {"stop_23", t_stop_23}, {"stop_24", t_stop_24},
            {"stop_25", t_stop_25}, {"stop_26", t_stop_26}, {"stop_27", t_stop_27}, {"stop_28", t_stop_28}, {"stop_29", t_stop_29},
            {"stop_30", t_stop_30}, {"stop_31", t_stop_31}, {"stop_32", t_stop_32}, {"stop_33", t_stop_33}, {"stop_34", t_stop_34},
            {"stop_35", t_stop_35}, {"stop_36", t_stop_36}, {"stop_37", t_stop_37}, {"stop_38", t_stop_38}, {"stop_39", t_stop_39},
            {"stop_40", t_stop_40}, {"stop_41", t_stop_41}, {"stop_42", t_stop_42}, {"stop_43", t_stop_43}, {"stop_44", t_stop_44},
            {"stop_45", t_stop_45}, {"stop_46", t_stop_46}, {"stop_47", t_stop_47}, {"stop_48", t_stop_48}, {"stop_49", t_stop_49},
            {"stop_50", t_stop_50}, {"stop_51", t_stop_51}, {"stop_52", t_stop_52}, {"stop_53", t_stop_53}, {"stop_54", t_stop_54},
            {"stop_55", t_stop_55}, {"stop_56", t_stop_56}, {"stop_57", t_stop_57}, {"stop_58", t_stop_58}, {"stop_59", t_stop_59},
            {"stop_60", t_stop_60}, {"stop_61", t_stop_61}, {"stop_62", t_stop_62}, {"stop_63", t_stop_63}, {"stop_64", t_stop_64},
            {"stop_65", t_stop_65}, {"stop_66", t_stop_66}, {"stop_67", t_stop_67}, {"stop_68", t_stop_68}, {"stop_69", t_stop_69},
            {"stop_70", t_stop_70}, {"stop_71", t_stop_71}, {"stop_72", t_stop_72}, {"stop_73", t_stop_73}, {"stop_74", t_stop_74},
            {"stop_75", t_stop_75}, {"stop_76", t_stop_76}, {"stop_77", t_stop_77}, {"stop_78", t_stop_78}, {"stop_79", t_stop_79},
            {"stop_80", t_stop_80}, {"stop_81", t_stop_81}, {"stop_82", t_stop_82}, {"stop_83", t_stop_83}, {"stop_84", t_stop_84},
            {"stop_85", t_stop_85}, {"stop_86", t_stop_86}, {"stop_87", t_stop_87}, {"stop_88", t_stop_88}, {"stop_89", t_stop_89},
            {"stop_90", t_stop_90}, {"stop_91", t_stop_91}, {"stop_92", t_stop_92}, {"stop_93", t_stop_93}, {"stop_94", t_stop_94},
            {"stop_95", t_stop_95})
