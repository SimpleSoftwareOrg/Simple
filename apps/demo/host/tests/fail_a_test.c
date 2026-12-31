#include <stdint.h>

#include "apps/demo/host/tests/harm_shares.h"
#include "ctest/ctest.h"

static void check_fail(ctest_t *test, uint32_t first) {
    CHECK_EQ_STR(test, harm_fail(first), "right");
}

static void t_fail_00(ctest_t *test) { check_fail(test, 0); }
static void t_fail_01(ctest_t *test) { check_fail(test, 1); }
static void t_fail_02(ctest_t *test) { check_fail(test, 2); }
static void t_fail_03(ctest_t *test) { check_fail(test, 3); }
static void t_fail_04(ctest_t *test) { check_fail(test, 4); }
static void t_fail_05(ctest_t *test) { check_fail(test, 5); }
static void t_fail_06(ctest_t *test) { check_fail(test, 6); }
static void t_fail_07(ctest_t *test) { check_fail(test, 7); }
static void t_fail_08(ctest_t *test) { check_fail(test, 8); }
static void t_fail_09(ctest_t *test) { check_fail(test, 9); }
static void t_fail_10(ctest_t *test) { check_fail(test, 10); }
static void t_fail_11(ctest_t *test) { check_fail(test, 11); }
static void t_fail_12(ctest_t *test) { check_fail(test, 12); }
static void t_fail_13(ctest_t *test) { check_fail(test, 13); }
static void t_fail_14(ctest_t *test) { check_fail(test, 14); }
static void t_fail_15(ctest_t *test) { check_fail(test, 15); }
static void t_fail_16(ctest_t *test) { check_fail(test, 16); }
static void t_fail_17(ctest_t *test) { check_fail(test, 17); }
static void t_fail_18(ctest_t *test) { check_fail(test, 18); }
static void t_fail_19(ctest_t *test) { check_fail(test, 19); }
static void t_fail_20(ctest_t *test) { check_fail(test, 20); }
static void t_fail_21(ctest_t *test) { check_fail(test, 21); }
static void t_fail_22(ctest_t *test) { check_fail(test, 22); }
static void t_fail_23(ctest_t *test) { check_fail(test, 23); }
static void t_fail_24(ctest_t *test) { check_fail(test, 24); }
static void t_fail_25(ctest_t *test) { check_fail(test, 25); }
static void t_fail_26(ctest_t *test) { check_fail(test, 26); }
static void t_fail_27(ctest_t *test) { check_fail(test, 27); }
static void t_fail_28(ctest_t *test) { check_fail(test, 28); }
static void t_fail_29(ctest_t *test) { check_fail(test, 29); }
static void t_fail_30(ctest_t *test) { check_fail(test, 30); }
static void t_fail_31(ctest_t *test) { check_fail(test, 31); }
static void t_fail_32(ctest_t *test) { check_fail(test, 32); }
static void t_fail_33(ctest_t *test) { check_fail(test, 33); }
static void t_fail_34(ctest_t *test) { check_fail(test, 34); }
static void t_fail_35(ctest_t *test) { check_fail(test, 35); }
static void t_fail_36(ctest_t *test) { check_fail(test, 36); }
static void t_fail_37(ctest_t *test) { check_fail(test, 37); }
static void t_fail_38(ctest_t *test) { check_fail(test, 38); }
static void t_fail_39(ctest_t *test) { check_fail(test, 39); }
static void t_fail_40(ctest_t *test) { check_fail(test, 40); }
static void t_fail_41(ctest_t *test) { check_fail(test, 41); }
static void t_fail_42(ctest_t *test) { check_fail(test, 42); }
static void t_fail_43(ctest_t *test) { check_fail(test, 43); }
static void t_fail_44(ctest_t *test) { check_fail(test, 44); }
static void t_fail_45(ctest_t *test) { check_fail(test, 45); }
static void t_fail_46(ctest_t *test) { check_fail(test, 46); }
static void t_fail_47(ctest_t *test) { check_fail(test, 47); }
static void t_fail_48(ctest_t *test) { check_fail(test, 48); }
static void t_fail_49(ctest_t *test) { check_fail(test, 49); }
static void t_fail_50(ctest_t *test) { check_fail(test, 50); }
static void t_fail_51(ctest_t *test) { check_fail(test, 51); }
static void t_fail_52(ctest_t *test) { check_fail(test, 52); }
static void t_fail_53(ctest_t *test) { check_fail(test, 53); }
static void t_fail_54(ctest_t *test) { check_fail(test, 54); }
static void t_fail_55(ctest_t *test) { check_fail(test, 55); }
static void t_fail_56(ctest_t *test) { check_fail(test, 56); }
static void t_fail_57(ctest_t *test) { check_fail(test, 57); }
static void t_fail_58(ctest_t *test) { check_fail(test, 58); }
static void t_fail_59(ctest_t *test) { check_fail(test, 59); }
static void t_fail_60(ctest_t *test) { check_fail(test, 60); }
static void t_fail_61(ctest_t *test) { check_fail(test, 61); }
static void t_fail_62(ctest_t *test) { check_fail(test, 62); }
static void t_fail_63(ctest_t *test) { check_fail(test, 63); }
static void t_fail_64(ctest_t *test) { check_fail(test, 64); }
static void t_fail_65(ctest_t *test) { check_fail(test, 65); }
static void t_fail_66(ctest_t *test) { check_fail(test, 66); }
static void t_fail_67(ctest_t *test) { check_fail(test, 67); }
static void t_fail_68(ctest_t *test) { check_fail(test, 68); }
static void t_fail_69(ctest_t *test) { check_fail(test, 69); }
static void t_fail_70(ctest_t *test) { check_fail(test, 70); }
static void t_fail_71(ctest_t *test) { check_fail(test, 71); }
static void t_fail_72(ctest_t *test) { check_fail(test, 72); }
static void t_fail_73(ctest_t *test) { check_fail(test, 73); }
static void t_fail_74(ctest_t *test) { check_fail(test, 74); }
static void t_fail_75(ctest_t *test) { check_fail(test, 75); }
static void t_fail_76(ctest_t *test) { check_fail(test, 76); }
static void t_fail_77(ctest_t *test) { check_fail(test, 77); }
static void t_fail_78(ctest_t *test) { check_fail(test, 78); }
static void t_fail_79(ctest_t *test) { check_fail(test, 79); }
static void t_fail_80(ctest_t *test) { check_fail(test, 80); }
static void t_fail_81(ctest_t *test) { check_fail(test, 81); }
static void t_fail_82(ctest_t *test) { check_fail(test, 82); }
static void t_fail_83(ctest_t *test) { check_fail(test, 83); }
static void t_fail_84(ctest_t *test) { check_fail(test, 84); }
static void t_fail_85(ctest_t *test) { check_fail(test, 85); }
static void t_fail_86(ctest_t *test) { check_fail(test, 86); }
static void t_fail_87(ctest_t *test) { check_fail(test, 87); }
static void t_fail_88(ctest_t *test) { check_fail(test, 88); }
static void t_fail_89(ctest_t *test) { check_fail(test, 89); }
static void t_fail_90(ctest_t *test) { check_fail(test, 90); }
static void t_fail_91(ctest_t *test) { check_fail(test, 91); }
static void t_fail_92(ctest_t *test) { check_fail(test, 92); }
static void t_fail_93(ctest_t *test) { check_fail(test, 93); }
static void t_fail_94(ctest_t *test) { check_fail(test, 94); }
static void t_fail_95(ctest_t *test) { check_fail(test, 95); }

static const ctest_case_t cases[] = {
    {"fail_00", t_fail_00}, {"fail_01", t_fail_01}, {"fail_02", t_fail_02}, {"fail_03", t_fail_03},
    {"fail_04", t_fail_04}, {"fail_05", t_fail_05}, {"fail_06", t_fail_06}, {"fail_07", t_fail_07},
    {"fail_08", t_fail_08}, {"fail_09", t_fail_09}, {"fail_10", t_fail_10}, {"fail_11", t_fail_11},
    {"fail_12", t_fail_12}, {"fail_13", t_fail_13}, {"fail_14", t_fail_14}, {"fail_15", t_fail_15},
    {"fail_16", t_fail_16}, {"fail_17", t_fail_17}, {"fail_18", t_fail_18}, {"fail_19", t_fail_19},
    {"fail_20", t_fail_20}, {"fail_21", t_fail_21}, {"fail_22", t_fail_22}, {"fail_23", t_fail_23},
    {"fail_24", t_fail_24}, {"fail_25", t_fail_25}, {"fail_26", t_fail_26}, {"fail_27", t_fail_27},
    {"fail_28", t_fail_28}, {"fail_29", t_fail_29}, {"fail_30", t_fail_30}, {"fail_31", t_fail_31},
    {"fail_32", t_fail_32}, {"fail_33", t_fail_33}, {"fail_34", t_fail_34}, {"fail_35", t_fail_35},
    {"fail_36", t_fail_36}, {"fail_37", t_fail_37}, {"fail_38", t_fail_38}, {"fail_39", t_fail_39},
    {"fail_40", t_fail_40}, {"fail_41", t_fail_41}, {"fail_42", t_fail_42}, {"fail_43", t_fail_43},
    {"fail_44", t_fail_44}, {"fail_45", t_fail_45}, {"fail_46", t_fail_46}, {"fail_47", t_fail_47},
    {"fail_48", t_fail_48}, {"fail_49", t_fail_49}, {"fail_50", t_fail_50}, {"fail_51", t_fail_51},
    {"fail_52", t_fail_52}, {"fail_53", t_fail_53}, {"fail_54", t_fail_54}, {"fail_55", t_fail_55},
    {"fail_56", t_fail_56}, {"fail_57", t_fail_57}, {"fail_58", t_fail_58}, {"fail_59", t_fail_59},
    {"fail_60", t_fail_60}, {"fail_61", t_fail_61}, {"fail_62", t_fail_62}, {"fail_63", t_fail_63},
    {"fail_64", t_fail_64}, {"fail_65", t_fail_65}, {"fail_66", t_fail_66}, {"fail_67", t_fail_67},
    {"fail_68", t_fail_68}, {"fail_69", t_fail_69}, {"fail_70", t_fail_70}, {"fail_71", t_fail_71},
    {"fail_72", t_fail_72}, {"fail_73", t_fail_73}, {"fail_74", t_fail_74}, {"fail_75", t_fail_75},
    {"fail_76", t_fail_76}, {"fail_77", t_fail_77}, {"fail_78", t_fail_78}, {"fail_79", t_fail_79},
    {"fail_80", t_fail_80}, {"fail_81", t_fail_81}, {"fail_82", t_fail_82}, {"fail_83", t_fail_83},
    {"fail_84", t_fail_84}, {"fail_85", t_fail_85}, {"fail_86", t_fail_86}, {"fail_87", t_fail_87},
    {"fail_88", t_fail_88}, {"fail_89", t_fail_89}, {"fail_90", t_fail_90}, {"fail_91", t_fail_91},
    {"fail_92", t_fail_92}, {"fail_93", t_fail_93}, {"fail_94", t_fail_94}, {"fail_95", t_fail_95},
};

int main(int count, char **words) {
    return ctest_run(count, words, "fail_a", cases, sizeof cases / sizeof cases[0]);
}
