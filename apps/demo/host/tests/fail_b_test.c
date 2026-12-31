#include <stdint.h>

#include "apps/demo/host/tests/harm_shares.h"
#include "ctest/ctest.h"

static void check_back(ctest_t *test, uint32_t first) {
    CHECK_EQ_STR(test, harm_fail_and_give_way(first), "right");
}

static void t_back_00(ctest_t *test) { check_back(test, 0); }
static void t_back_01(ctest_t *test) { check_back(test, 1); }
static void t_back_02(ctest_t *test) { check_back(test, 2); }
static void t_back_03(ctest_t *test) { check_back(test, 3); }
static void t_back_04(ctest_t *test) { check_back(test, 4); }
static void t_back_05(ctest_t *test) { check_back(test, 5); }
static void t_back_06(ctest_t *test) { check_back(test, 6); }
static void t_back_07(ctest_t *test) { check_back(test, 7); }
static void t_back_08(ctest_t *test) { check_back(test, 8); }
static void t_back_09(ctest_t *test) { check_back(test, 9); }
static void t_back_10(ctest_t *test) { check_back(test, 10); }
static void t_back_11(ctest_t *test) { check_back(test, 11); }
static void t_back_12(ctest_t *test) { check_back(test, 12); }
static void t_back_13(ctest_t *test) { check_back(test, 13); }
static void t_back_14(ctest_t *test) { check_back(test, 14); }
static void t_back_15(ctest_t *test) { check_back(test, 15); }
static void t_back_16(ctest_t *test) { check_back(test, 16); }
static void t_back_17(ctest_t *test) { check_back(test, 17); }
static void t_back_18(ctest_t *test) { check_back(test, 18); }
static void t_back_19(ctest_t *test) { check_back(test, 19); }
static void t_back_20(ctest_t *test) { check_back(test, 20); }
static void t_back_21(ctest_t *test) { check_back(test, 21); }
static void t_back_22(ctest_t *test) { check_back(test, 22); }
static void t_back_23(ctest_t *test) { check_back(test, 23); }
static void t_back_24(ctest_t *test) { check_back(test, 24); }
static void t_back_25(ctest_t *test) { check_back(test, 25); }
static void t_back_26(ctest_t *test) { check_back(test, 26); }
static void t_back_27(ctest_t *test) { check_back(test, 27); }
static void t_back_28(ctest_t *test) { check_back(test, 28); }
static void t_back_29(ctest_t *test) { check_back(test, 29); }
static void t_back_30(ctest_t *test) { check_back(test, 30); }
static void t_back_31(ctest_t *test) { check_back(test, 31); }
static void t_back_32(ctest_t *test) { check_back(test, 32); }
static void t_back_33(ctest_t *test) { check_back(test, 33); }
static void t_back_34(ctest_t *test) { check_back(test, 34); }
static void t_back_35(ctest_t *test) { check_back(test, 35); }
static void t_back_36(ctest_t *test) { check_back(test, 36); }
static void t_back_37(ctest_t *test) { check_back(test, 37); }
static void t_back_38(ctest_t *test) { check_back(test, 38); }
static void t_back_39(ctest_t *test) { check_back(test, 39); }
static void t_back_40(ctest_t *test) { check_back(test, 40); }
static void t_back_41(ctest_t *test) { check_back(test, 41); }
static void t_back_42(ctest_t *test) { check_back(test, 42); }
static void t_back_43(ctest_t *test) { check_back(test, 43); }
static void t_back_44(ctest_t *test) { check_back(test, 44); }
static void t_back_45(ctest_t *test) { check_back(test, 45); }
static void t_back_46(ctest_t *test) { check_back(test, 46); }
static void t_back_47(ctest_t *test) { check_back(test, 47); }
static void t_back_48(ctest_t *test) { check_back(test, 48); }
static void t_back_49(ctest_t *test) { check_back(test, 49); }
static void t_back_50(ctest_t *test) { check_back(test, 50); }
static void t_back_51(ctest_t *test) { check_back(test, 51); }
static void t_back_52(ctest_t *test) { check_back(test, 52); }
static void t_back_53(ctest_t *test) { check_back(test, 53); }
static void t_back_54(ctest_t *test) { check_back(test, 54); }
static void t_back_55(ctest_t *test) { check_back(test, 55); }
static void t_back_56(ctest_t *test) { check_back(test, 56); }
static void t_back_57(ctest_t *test) { check_back(test, 57); }
static void t_back_58(ctest_t *test) { check_back(test, 58); }
static void t_back_59(ctest_t *test) { check_back(test, 59); }
static void t_back_60(ctest_t *test) { check_back(test, 60); }
static void t_back_61(ctest_t *test) { check_back(test, 61); }
static void t_back_62(ctest_t *test) { check_back(test, 62); }
static void t_back_63(ctest_t *test) { check_back(test, 63); }
static void t_back_64(ctest_t *test) { check_back(test, 64); }
static void t_back_65(ctest_t *test) { check_back(test, 65); }
static void t_back_66(ctest_t *test) { check_back(test, 66); }
static void t_back_67(ctest_t *test) { check_back(test, 67); }
static void t_back_68(ctest_t *test) { check_back(test, 68); }
static void t_back_69(ctest_t *test) { check_back(test, 69); }
static void t_back_70(ctest_t *test) { check_back(test, 70); }
static void t_back_71(ctest_t *test) { check_back(test, 71); }
static void t_back_72(ctest_t *test) { check_back(test, 72); }
static void t_back_73(ctest_t *test) { check_back(test, 73); }
static void t_back_74(ctest_t *test) { check_back(test, 74); }
static void t_back_75(ctest_t *test) { check_back(test, 75); }
static void t_back_76(ctest_t *test) { check_back(test, 76); }
static void t_back_77(ctest_t *test) { check_back(test, 77); }
static void t_back_78(ctest_t *test) { check_back(test, 78); }
static void t_back_79(ctest_t *test) { check_back(test, 79); }
static void t_back_80(ctest_t *test) { check_back(test, 80); }
static void t_back_81(ctest_t *test) { check_back(test, 81); }
static void t_back_82(ctest_t *test) { check_back(test, 82); }
static void t_back_83(ctest_t *test) { check_back(test, 83); }
static void t_back_84(ctest_t *test) { check_back(test, 84); }
static void t_back_85(ctest_t *test) { check_back(test, 85); }
static void t_back_86(ctest_t *test) { check_back(test, 86); }
static void t_back_87(ctest_t *test) { check_back(test, 87); }
static void t_back_88(ctest_t *test) { check_back(test, 88); }
static void t_back_89(ctest_t *test) { check_back(test, 89); }
static void t_back_90(ctest_t *test) { check_back(test, 90); }
static void t_back_91(ctest_t *test) { check_back(test, 91); }
static void t_back_92(ctest_t *test) { check_back(test, 92); }
static void t_back_93(ctest_t *test) { check_back(test, 93); }
static void t_back_94(ctest_t *test) { check_back(test, 94); }
static void t_back_95(ctest_t *test) { check_back(test, 95); }

static const ctest_case_t cases[] = {
    {"back_00", t_back_00}, {"back_01", t_back_01}, {"back_02", t_back_02}, {"back_03", t_back_03},
    {"back_04", t_back_04}, {"back_05", t_back_05}, {"back_06", t_back_06}, {"back_07", t_back_07},
    {"back_08", t_back_08}, {"back_09", t_back_09}, {"back_10", t_back_10}, {"back_11", t_back_11},
    {"back_12", t_back_12}, {"back_13", t_back_13}, {"back_14", t_back_14}, {"back_15", t_back_15},
    {"back_16", t_back_16}, {"back_17", t_back_17}, {"back_18", t_back_18}, {"back_19", t_back_19},
    {"back_20", t_back_20}, {"back_21", t_back_21}, {"back_22", t_back_22}, {"back_23", t_back_23},
    {"back_24", t_back_24}, {"back_25", t_back_25}, {"back_26", t_back_26}, {"back_27", t_back_27},
    {"back_28", t_back_28}, {"back_29", t_back_29}, {"back_30", t_back_30}, {"back_31", t_back_31},
    {"back_32", t_back_32}, {"back_33", t_back_33}, {"back_34", t_back_34}, {"back_35", t_back_35},
    {"back_36", t_back_36}, {"back_37", t_back_37}, {"back_38", t_back_38}, {"back_39", t_back_39},
    {"back_40", t_back_40}, {"back_41", t_back_41}, {"back_42", t_back_42}, {"back_43", t_back_43},
    {"back_44", t_back_44}, {"back_45", t_back_45}, {"back_46", t_back_46}, {"back_47", t_back_47},
    {"back_48", t_back_48}, {"back_49", t_back_49}, {"back_50", t_back_50}, {"back_51", t_back_51},
    {"back_52", t_back_52}, {"back_53", t_back_53}, {"back_54", t_back_54}, {"back_55", t_back_55},
    {"back_56", t_back_56}, {"back_57", t_back_57}, {"back_58", t_back_58}, {"back_59", t_back_59},
    {"back_60", t_back_60}, {"back_61", t_back_61}, {"back_62", t_back_62}, {"back_63", t_back_63},
    {"back_64", t_back_64}, {"back_65", t_back_65}, {"back_66", t_back_66}, {"back_67", t_back_67},
    {"back_68", t_back_68}, {"back_69", t_back_69}, {"back_70", t_back_70}, {"back_71", t_back_71},
    {"back_72", t_back_72}, {"back_73", t_back_73}, {"back_74", t_back_74}, {"back_75", t_back_75},
    {"back_76", t_back_76}, {"back_77", t_back_77}, {"back_78", t_back_78}, {"back_79", t_back_79},
    {"back_80", t_back_80}, {"back_81", t_back_81}, {"back_82", t_back_82}, {"back_83", t_back_83},
    {"back_84", t_back_84}, {"back_85", t_back_85}, {"back_86", t_back_86}, {"back_87", t_back_87},
    {"back_88", t_back_88}, {"back_89", t_back_89}, {"back_90", t_back_90}, {"back_91", t_back_91},
    {"back_92", t_back_92}, {"back_93", t_back_93}, {"back_94", t_back_94}, {"back_95", t_back_95},
};

int main(int count, char **words) {
    return ctest_run(count, words, "fail_b", cases, sizeof cases / sizeof cases[0]);
}
