#include <stdint.h>

#include "apps/demo/host/tests/harm_kit.h"
#include "ctest/ctest.h"

enum { SHARES = 96, LEAST = 10, RUNS_ON = 250, RESTS_ON = 3 };

static void check(ctest_t *test, harm_share kind) {
    const steps_order order = {.harm = kind.order.harm, .runs_on = RUNS_ON, .rests_on = RESTS_ON, .after_exchange = HARM_AFTER_EXCHANGE,
                               .files_before = HARM_FILES_BEFORE, .from_its_opening = true};
    CHECK_EQ_STR(test, harm_over((harm_share){.order = order, .gives_way = kind.gives_way, .first = kind.first, .shares = SHARES, .least = LEAST}), "right");
}

static void check_fail(ctest_t *test, uint32_t first) {
    check(test, (harm_share){.order = {.harm = STEPS_FAIL}, .first = first});
}

static void check_back(ctest_t *test, uint32_t first) {
    check(test, (harm_share){.order = {.harm = STEPS_FAIL}, .gives_way = true, .first = first});
}

static void check_full(ctest_t *test, uint32_t first) {
    check(test, (harm_share){.order = {.harm = STEPS_FULL}, .first = first});
}

static void t_fail_00(ctest_t *test) { check_fail(test, 0); } static void t_fail_01(ctest_t *test) { check_fail(test, 1); }
static void t_fail_02(ctest_t *test) { check_fail(test, 2); } static void t_fail_03(ctest_t *test) { check_fail(test, 3); }
static void t_fail_04(ctest_t *test) { check_fail(test, 4); } static void t_fail_05(ctest_t *test) { check_fail(test, 5); }
static void t_fail_06(ctest_t *test) { check_fail(test, 6); } static void t_fail_07(ctest_t *test) { check_fail(test, 7); }
static void t_fail_08(ctest_t *test) { check_fail(test, 8); } static void t_fail_09(ctest_t *test) { check_fail(test, 9); }
static void t_fail_10(ctest_t *test) { check_fail(test, 10); } static void t_fail_11(ctest_t *test) { check_fail(test, 11); }
static void t_fail_12(ctest_t *test) { check_fail(test, 12); } static void t_fail_13(ctest_t *test) { check_fail(test, 13); }
static void t_fail_14(ctest_t *test) { check_fail(test, 14); } static void t_fail_15(ctest_t *test) { check_fail(test, 15); }
static void t_fail_16(ctest_t *test) { check_fail(test, 16); } static void t_fail_17(ctest_t *test) { check_fail(test, 17); }
static void t_fail_18(ctest_t *test) { check_fail(test, 18); } static void t_fail_19(ctest_t *test) { check_fail(test, 19); }
static void t_fail_20(ctest_t *test) { check_fail(test, 20); } static void t_fail_21(ctest_t *test) { check_fail(test, 21); }
static void t_fail_22(ctest_t *test) { check_fail(test, 22); } static void t_fail_23(ctest_t *test) { check_fail(test, 23); }
static void t_fail_24(ctest_t *test) { check_fail(test, 24); } static void t_fail_25(ctest_t *test) { check_fail(test, 25); }
static void t_fail_26(ctest_t *test) { check_fail(test, 26); } static void t_fail_27(ctest_t *test) { check_fail(test, 27); }
static void t_fail_28(ctest_t *test) { check_fail(test, 28); } static void t_fail_29(ctest_t *test) { check_fail(test, 29); }
static void t_fail_30(ctest_t *test) { check_fail(test, 30); } static void t_fail_31(ctest_t *test) { check_fail(test, 31); }
static void t_fail_32(ctest_t *test) { check_fail(test, 32); } static void t_fail_33(ctest_t *test) { check_fail(test, 33); }
static void t_fail_34(ctest_t *test) { check_fail(test, 34); } static void t_fail_35(ctest_t *test) { check_fail(test, 35); }
static void t_fail_36(ctest_t *test) { check_fail(test, 36); } static void t_fail_37(ctest_t *test) { check_fail(test, 37); }
static void t_fail_38(ctest_t *test) { check_fail(test, 38); } static void t_fail_39(ctest_t *test) { check_fail(test, 39); }
static void t_fail_40(ctest_t *test) { check_fail(test, 40); } static void t_fail_41(ctest_t *test) { check_fail(test, 41); }
static void t_fail_42(ctest_t *test) { check_fail(test, 42); } static void t_fail_43(ctest_t *test) { check_fail(test, 43); }
static void t_fail_44(ctest_t *test) { check_fail(test, 44); } static void t_fail_45(ctest_t *test) { check_fail(test, 45); }
static void t_fail_46(ctest_t *test) { check_fail(test, 46); } static void t_fail_47(ctest_t *test) { check_fail(test, 47); }
static void t_fail_48(ctest_t *test) { check_fail(test, 48); } static void t_fail_49(ctest_t *test) { check_fail(test, 49); }
static void t_fail_50(ctest_t *test) { check_fail(test, 50); } static void t_fail_51(ctest_t *test) { check_fail(test, 51); }
static void t_fail_52(ctest_t *test) { check_fail(test, 52); } static void t_fail_53(ctest_t *test) { check_fail(test, 53); }
static void t_fail_54(ctest_t *test) { check_fail(test, 54); } static void t_fail_55(ctest_t *test) { check_fail(test, 55); }
static void t_fail_56(ctest_t *test) { check_fail(test, 56); } static void t_fail_57(ctest_t *test) { check_fail(test, 57); }
static void t_fail_58(ctest_t *test) { check_fail(test, 58); } static void t_fail_59(ctest_t *test) { check_fail(test, 59); }
static void t_fail_60(ctest_t *test) { check_fail(test, 60); } static void t_fail_61(ctest_t *test) { check_fail(test, 61); }
static void t_fail_62(ctest_t *test) { check_fail(test, 62); } static void t_fail_63(ctest_t *test) { check_fail(test, 63); }
static void t_fail_64(ctest_t *test) { check_fail(test, 64); } static void t_fail_65(ctest_t *test) { check_fail(test, 65); }
static void t_fail_66(ctest_t *test) { check_fail(test, 66); } static void t_fail_67(ctest_t *test) { check_fail(test, 67); }
static void t_fail_68(ctest_t *test) { check_fail(test, 68); } static void t_fail_69(ctest_t *test) { check_fail(test, 69); }
static void t_fail_70(ctest_t *test) { check_fail(test, 70); } static void t_fail_71(ctest_t *test) { check_fail(test, 71); }
static void t_fail_72(ctest_t *test) { check_fail(test, 72); } static void t_fail_73(ctest_t *test) { check_fail(test, 73); }
static void t_fail_74(ctest_t *test) { check_fail(test, 74); } static void t_fail_75(ctest_t *test) { check_fail(test, 75); }
static void t_fail_76(ctest_t *test) { check_fail(test, 76); } static void t_fail_77(ctest_t *test) { check_fail(test, 77); }
static void t_fail_78(ctest_t *test) { check_fail(test, 78); } static void t_fail_79(ctest_t *test) { check_fail(test, 79); }
static void t_fail_80(ctest_t *test) { check_fail(test, 80); } static void t_fail_81(ctest_t *test) { check_fail(test, 81); }
static void t_fail_82(ctest_t *test) { check_fail(test, 82); } static void t_fail_83(ctest_t *test) { check_fail(test, 83); }
static void t_fail_84(ctest_t *test) { check_fail(test, 84); } static void t_fail_85(ctest_t *test) { check_fail(test, 85); }
static void t_fail_86(ctest_t *test) { check_fail(test, 86); } static void t_fail_87(ctest_t *test) { check_fail(test, 87); }
static void t_fail_88(ctest_t *test) { check_fail(test, 88); } static void t_fail_89(ctest_t *test) { check_fail(test, 89); }
static void t_fail_90(ctest_t *test) { check_fail(test, 90); } static void t_fail_91(ctest_t *test) { check_fail(test, 91); }
static void t_fail_92(ctest_t *test) { check_fail(test, 92); } static void t_fail_93(ctest_t *test) { check_fail(test, 93); }
static void t_fail_94(ctest_t *test) { check_fail(test, 94); } static void t_fail_95(ctest_t *test) { check_fail(test, 95); }
static void t_full_00(ctest_t *test) { check_full(test, 0); } static void t_full_01(ctest_t *test) { check_full(test, 1); }
static void t_full_02(ctest_t *test) { check_full(test, 2); } static void t_full_03(ctest_t *test) { check_full(test, 3); }
static void t_full_04(ctest_t *test) { check_full(test, 4); } static void t_full_05(ctest_t *test) { check_full(test, 5); }
static void t_full_06(ctest_t *test) { check_full(test, 6); } static void t_full_07(ctest_t *test) { check_full(test, 7); }
static void t_full_08(ctest_t *test) { check_full(test, 8); } static void t_full_09(ctest_t *test) { check_full(test, 9); }
static void t_full_10(ctest_t *test) { check_full(test, 10); } static void t_full_11(ctest_t *test) { check_full(test, 11); }
static void t_full_12(ctest_t *test) { check_full(test, 12); } static void t_full_13(ctest_t *test) { check_full(test, 13); }
static void t_full_14(ctest_t *test) { check_full(test, 14); } static void t_full_15(ctest_t *test) { check_full(test, 15); }
static void t_full_16(ctest_t *test) { check_full(test, 16); } static void t_full_17(ctest_t *test) { check_full(test, 17); }
static void t_full_18(ctest_t *test) { check_full(test, 18); } static void t_full_19(ctest_t *test) { check_full(test, 19); }
static void t_full_20(ctest_t *test) { check_full(test, 20); } static void t_full_21(ctest_t *test) { check_full(test, 21); }
static void t_full_22(ctest_t *test) { check_full(test, 22); } static void t_full_23(ctest_t *test) { check_full(test, 23); }
static void t_full_24(ctest_t *test) { check_full(test, 24); } static void t_full_25(ctest_t *test) { check_full(test, 25); }
static void t_full_26(ctest_t *test) { check_full(test, 26); } static void t_full_27(ctest_t *test) { check_full(test, 27); }
static void t_full_28(ctest_t *test) { check_full(test, 28); } static void t_full_29(ctest_t *test) { check_full(test, 29); }
static void t_full_30(ctest_t *test) { check_full(test, 30); } static void t_full_31(ctest_t *test) { check_full(test, 31); }
static void t_full_32(ctest_t *test) { check_full(test, 32); } static void t_full_33(ctest_t *test) { check_full(test, 33); }
static void t_full_34(ctest_t *test) { check_full(test, 34); } static void t_full_35(ctest_t *test) { check_full(test, 35); }
static void t_full_36(ctest_t *test) { check_full(test, 36); } static void t_full_37(ctest_t *test) { check_full(test, 37); }
static void t_full_38(ctest_t *test) { check_full(test, 38); } static void t_full_39(ctest_t *test) { check_full(test, 39); }
static void t_full_40(ctest_t *test) { check_full(test, 40); } static void t_full_41(ctest_t *test) { check_full(test, 41); }
static void t_full_42(ctest_t *test) { check_full(test, 42); } static void t_full_43(ctest_t *test) { check_full(test, 43); }
static void t_full_44(ctest_t *test) { check_full(test, 44); } static void t_full_45(ctest_t *test) { check_full(test, 45); }
static void t_full_46(ctest_t *test) { check_full(test, 46); } static void t_full_47(ctest_t *test) { check_full(test, 47); }
static void t_full_48(ctest_t *test) { check_full(test, 48); } static void t_full_49(ctest_t *test) { check_full(test, 49); }
static void t_full_50(ctest_t *test) { check_full(test, 50); } static void t_full_51(ctest_t *test) { check_full(test, 51); }
static void t_full_52(ctest_t *test) { check_full(test, 52); } static void t_full_53(ctest_t *test) { check_full(test, 53); }
static void t_full_54(ctest_t *test) { check_full(test, 54); } static void t_full_55(ctest_t *test) { check_full(test, 55); }
static void t_full_56(ctest_t *test) { check_full(test, 56); } static void t_full_57(ctest_t *test) { check_full(test, 57); }
static void t_full_58(ctest_t *test) { check_full(test, 58); } static void t_full_59(ctest_t *test) { check_full(test, 59); }
static void t_full_60(ctest_t *test) { check_full(test, 60); } static void t_full_61(ctest_t *test) { check_full(test, 61); }
static void t_full_62(ctest_t *test) { check_full(test, 62); } static void t_full_63(ctest_t *test) { check_full(test, 63); }
static void t_full_64(ctest_t *test) { check_full(test, 64); } static void t_full_65(ctest_t *test) { check_full(test, 65); }
static void t_full_66(ctest_t *test) { check_full(test, 66); } static void t_full_67(ctest_t *test) { check_full(test, 67); }
static void t_full_68(ctest_t *test) { check_full(test, 68); } static void t_full_69(ctest_t *test) { check_full(test, 69); }
static void t_full_70(ctest_t *test) { check_full(test, 70); } static void t_full_71(ctest_t *test) { check_full(test, 71); }
static void t_full_72(ctest_t *test) { check_full(test, 72); } static void t_full_73(ctest_t *test) { check_full(test, 73); }
static void t_full_74(ctest_t *test) { check_full(test, 74); } static void t_full_75(ctest_t *test) { check_full(test, 75); }
static void t_full_76(ctest_t *test) { check_full(test, 76); } static void t_full_77(ctest_t *test) { check_full(test, 77); }
static void t_full_78(ctest_t *test) { check_full(test, 78); } static void t_full_79(ctest_t *test) { check_full(test, 79); }
static void t_full_80(ctest_t *test) { check_full(test, 80); } static void t_full_81(ctest_t *test) { check_full(test, 81); }
static void t_full_82(ctest_t *test) { check_full(test, 82); } static void t_full_83(ctest_t *test) { check_full(test, 83); }
static void t_full_84(ctest_t *test) { check_full(test, 84); } static void t_full_85(ctest_t *test) { check_full(test, 85); }
static void t_full_86(ctest_t *test) { check_full(test, 86); } static void t_full_87(ctest_t *test) { check_full(test, 87); }
static void t_full_88(ctest_t *test) { check_full(test, 88); } static void t_full_89(ctest_t *test) { check_full(test, 89); }
static void t_full_90(ctest_t *test) { check_full(test, 90); } static void t_full_91(ctest_t *test) { check_full(test, 91); }
static void t_full_92(ctest_t *test) { check_full(test, 92); } static void t_full_93(ctest_t *test) { check_full(test, 93); }
static void t_full_94(ctest_t *test) { check_full(test, 94); } static void t_full_95(ctest_t *test) { check_full(test, 95); }
static void t_back_00(ctest_t *test) { check_back(test, 0); } static void t_back_01(ctest_t *test) { check_back(test, 1); }
static void t_back_02(ctest_t *test) { check_back(test, 2); } static void t_back_03(ctest_t *test) { check_back(test, 3); }
static void t_back_04(ctest_t *test) { check_back(test, 4); } static void t_back_05(ctest_t *test) { check_back(test, 5); }
static void t_back_06(ctest_t *test) { check_back(test, 6); } static void t_back_07(ctest_t *test) { check_back(test, 7); }
static void t_back_08(ctest_t *test) { check_back(test, 8); } static void t_back_09(ctest_t *test) { check_back(test, 9); }
static void t_back_10(ctest_t *test) { check_back(test, 10); } static void t_back_11(ctest_t *test) { check_back(test, 11); }
static void t_back_12(ctest_t *test) { check_back(test, 12); } static void t_back_13(ctest_t *test) { check_back(test, 13); }
static void t_back_14(ctest_t *test) { check_back(test, 14); } static void t_back_15(ctest_t *test) { check_back(test, 15); }
static void t_back_16(ctest_t *test) { check_back(test, 16); } static void t_back_17(ctest_t *test) { check_back(test, 17); }
static void t_back_18(ctest_t *test) { check_back(test, 18); } static void t_back_19(ctest_t *test) { check_back(test, 19); }
static void t_back_20(ctest_t *test) { check_back(test, 20); } static void t_back_21(ctest_t *test) { check_back(test, 21); }
static void t_back_22(ctest_t *test) { check_back(test, 22); } static void t_back_23(ctest_t *test) { check_back(test, 23); }
static void t_back_24(ctest_t *test) { check_back(test, 24); } static void t_back_25(ctest_t *test) { check_back(test, 25); }
static void t_back_26(ctest_t *test) { check_back(test, 26); } static void t_back_27(ctest_t *test) { check_back(test, 27); }
static void t_back_28(ctest_t *test) { check_back(test, 28); } static void t_back_29(ctest_t *test) { check_back(test, 29); }
static void t_back_30(ctest_t *test) { check_back(test, 30); } static void t_back_31(ctest_t *test) { check_back(test, 31); }
static void t_back_32(ctest_t *test) { check_back(test, 32); } static void t_back_33(ctest_t *test) { check_back(test, 33); }
static void t_back_34(ctest_t *test) { check_back(test, 34); } static void t_back_35(ctest_t *test) { check_back(test, 35); }
static void t_back_36(ctest_t *test) { check_back(test, 36); } static void t_back_37(ctest_t *test) { check_back(test, 37); }
static void t_back_38(ctest_t *test) { check_back(test, 38); } static void t_back_39(ctest_t *test) { check_back(test, 39); }
static void t_back_40(ctest_t *test) { check_back(test, 40); } static void t_back_41(ctest_t *test) { check_back(test, 41); }
static void t_back_42(ctest_t *test) { check_back(test, 42); } static void t_back_43(ctest_t *test) { check_back(test, 43); }
static void t_back_44(ctest_t *test) { check_back(test, 44); } static void t_back_45(ctest_t *test) { check_back(test, 45); }
static void t_back_46(ctest_t *test) { check_back(test, 46); } static void t_back_47(ctest_t *test) { check_back(test, 47); }
static void t_back_48(ctest_t *test) { check_back(test, 48); } static void t_back_49(ctest_t *test) { check_back(test, 49); }
static void t_back_50(ctest_t *test) { check_back(test, 50); } static void t_back_51(ctest_t *test) { check_back(test, 51); }
static void t_back_52(ctest_t *test) { check_back(test, 52); } static void t_back_53(ctest_t *test) { check_back(test, 53); }
static void t_back_54(ctest_t *test) { check_back(test, 54); } static void t_back_55(ctest_t *test) { check_back(test, 55); }
static void t_back_56(ctest_t *test) { check_back(test, 56); } static void t_back_57(ctest_t *test) { check_back(test, 57); }
static void t_back_58(ctest_t *test) { check_back(test, 58); } static void t_back_59(ctest_t *test) { check_back(test, 59); }
static void t_back_60(ctest_t *test) { check_back(test, 60); } static void t_back_61(ctest_t *test) { check_back(test, 61); }
static void t_back_62(ctest_t *test) { check_back(test, 62); } static void t_back_63(ctest_t *test) { check_back(test, 63); }
static void t_back_64(ctest_t *test) { check_back(test, 64); } static void t_back_65(ctest_t *test) { check_back(test, 65); }
static void t_back_66(ctest_t *test) { check_back(test, 66); } static void t_back_67(ctest_t *test) { check_back(test, 67); }
static void t_back_68(ctest_t *test) { check_back(test, 68); } static void t_back_69(ctest_t *test) { check_back(test, 69); }
static void t_back_70(ctest_t *test) { check_back(test, 70); } static void t_back_71(ctest_t *test) { check_back(test, 71); }
static void t_back_72(ctest_t *test) { check_back(test, 72); } static void t_back_73(ctest_t *test) { check_back(test, 73); }
static void t_back_74(ctest_t *test) { check_back(test, 74); } static void t_back_75(ctest_t *test) { check_back(test, 75); }
static void t_back_76(ctest_t *test) { check_back(test, 76); } static void t_back_77(ctest_t *test) { check_back(test, 77); }
static void t_back_78(ctest_t *test) { check_back(test, 78); } static void t_back_79(ctest_t *test) { check_back(test, 79); }
static void t_back_80(ctest_t *test) { check_back(test, 80); } static void t_back_81(ctest_t *test) { check_back(test, 81); }
static void t_back_82(ctest_t *test) { check_back(test, 82); } static void t_back_83(ctest_t *test) { check_back(test, 83); }
static void t_back_84(ctest_t *test) { check_back(test, 84); } static void t_back_85(ctest_t *test) { check_back(test, 85); }
static void t_back_86(ctest_t *test) { check_back(test, 86); } static void t_back_87(ctest_t *test) { check_back(test, 87); }
static void t_back_88(ctest_t *test) { check_back(test, 88); } static void t_back_89(ctest_t *test) { check_back(test, 89); }
static void t_back_90(ctest_t *test) { check_back(test, 90); } static void t_back_91(ctest_t *test) { check_back(test, 91); }
static void t_back_92(ctest_t *test) { check_back(test, 92); } static void t_back_93(ctest_t *test) { check_back(test, 93); }
static void t_back_94(ctest_t *test) { check_back(test, 94); } static void t_back_95(ctest_t *test) { check_back(test, 95); }

static const ctest_case_t cases[] = {
            {"back_00", t_back_00}, {"back_01", t_back_01}, {"back_02", t_back_02}, {"back_03", t_back_03}, {"back_04", t_back_04}, {"back_05", t_back_05},
            {"back_06", t_back_06}, {"back_07", t_back_07}, {"back_08", t_back_08}, {"back_09", t_back_09}, {"back_10", t_back_10}, {"back_11", t_back_11},
            {"back_12", t_back_12}, {"back_13", t_back_13}, {"back_14", t_back_14}, {"back_15", t_back_15}, {"back_16", t_back_16}, {"back_17", t_back_17},
            {"back_18", t_back_18}, {"back_19", t_back_19}, {"back_20", t_back_20}, {"back_21", t_back_21}, {"back_22", t_back_22}, {"back_23", t_back_23},
            {"back_24", t_back_24}, {"back_25", t_back_25}, {"back_26", t_back_26}, {"back_27", t_back_27}, {"back_28", t_back_28}, {"back_29", t_back_29},
            {"back_30", t_back_30}, {"back_31", t_back_31}, {"back_32", t_back_32}, {"back_33", t_back_33}, {"back_34", t_back_34}, {"back_35", t_back_35},
            {"back_36", t_back_36}, {"back_37", t_back_37}, {"back_38", t_back_38}, {"back_39", t_back_39}, {"back_40", t_back_40}, {"back_41", t_back_41},
            {"back_42", t_back_42}, {"back_43", t_back_43}, {"back_44", t_back_44}, {"back_45", t_back_45}, {"back_46", t_back_46}, {"back_47", t_back_47},
            {"back_48", t_back_48}, {"back_49", t_back_49}, {"back_50", t_back_50}, {"back_51", t_back_51}, {"back_52", t_back_52}, {"back_53", t_back_53},
            {"back_54", t_back_54}, {"back_55", t_back_55}, {"back_56", t_back_56}, {"back_57", t_back_57}, {"back_58", t_back_58}, {"back_59", t_back_59},
            {"back_60", t_back_60}, {"back_61", t_back_61}, {"back_62", t_back_62}, {"back_63", t_back_63}, {"back_64", t_back_64}, {"back_65", t_back_65},
            {"back_66", t_back_66}, {"back_67", t_back_67}, {"back_68", t_back_68}, {"back_69", t_back_69}, {"back_70", t_back_70}, {"back_71", t_back_71},
            {"back_72", t_back_72}, {"back_73", t_back_73}, {"back_74", t_back_74}, {"back_75", t_back_75}, {"back_76", t_back_76}, {"back_77", t_back_77},
            {"back_78", t_back_78}, {"back_79", t_back_79}, {"back_80", t_back_80}, {"back_81", t_back_81}, {"back_82", t_back_82}, {"back_83", t_back_83},
            {"back_84", t_back_84}, {"back_85", t_back_85}, {"back_86", t_back_86}, {"back_87", t_back_87}, {"back_88", t_back_88}, {"back_89", t_back_89},
            {"back_90", t_back_90}, {"back_91", t_back_91}, {"back_92", t_back_92}, {"back_93", t_back_93}, {"back_94", t_back_94}, {"back_95", t_back_95},
            {"fail_00", t_fail_00}, {"fail_01", t_fail_01}, {"fail_02", t_fail_02}, {"fail_03", t_fail_03}, {"fail_04", t_fail_04}, {"fail_05", t_fail_05},
            {"fail_06", t_fail_06}, {"fail_07", t_fail_07}, {"fail_08", t_fail_08}, {"fail_09", t_fail_09}, {"fail_10", t_fail_10}, {"fail_11", t_fail_11},
            {"fail_12", t_fail_12}, {"fail_13", t_fail_13}, {"fail_14", t_fail_14}, {"fail_15", t_fail_15}, {"fail_16", t_fail_16}, {"fail_17", t_fail_17},
            {"fail_18", t_fail_18}, {"fail_19", t_fail_19}, {"fail_20", t_fail_20}, {"fail_21", t_fail_21}, {"fail_22", t_fail_22}, {"fail_23", t_fail_23},
            {"fail_24", t_fail_24}, {"fail_25", t_fail_25}, {"fail_26", t_fail_26}, {"fail_27", t_fail_27}, {"fail_28", t_fail_28}, {"fail_29", t_fail_29},
            {"fail_30", t_fail_30}, {"fail_31", t_fail_31}, {"fail_32", t_fail_32}, {"fail_33", t_fail_33}, {"fail_34", t_fail_34}, {"fail_35", t_fail_35},
            {"fail_36", t_fail_36}, {"fail_37", t_fail_37}, {"fail_38", t_fail_38}, {"fail_39", t_fail_39}, {"fail_40", t_fail_40}, {"fail_41", t_fail_41},
            {"fail_42", t_fail_42}, {"fail_43", t_fail_43}, {"fail_44", t_fail_44}, {"fail_45", t_fail_45}, {"fail_46", t_fail_46}, {"fail_47", t_fail_47},
            {"fail_48", t_fail_48}, {"fail_49", t_fail_49}, {"fail_50", t_fail_50}, {"fail_51", t_fail_51}, {"fail_52", t_fail_52}, {"fail_53", t_fail_53},
            {"fail_54", t_fail_54}, {"fail_55", t_fail_55}, {"fail_56", t_fail_56}, {"fail_57", t_fail_57}, {"fail_58", t_fail_58}, {"fail_59", t_fail_59},
            {"fail_60", t_fail_60}, {"fail_61", t_fail_61}, {"fail_62", t_fail_62}, {"fail_63", t_fail_63}, {"fail_64", t_fail_64}, {"fail_65", t_fail_65},
            {"fail_66", t_fail_66}, {"fail_67", t_fail_67}, {"fail_68", t_fail_68}, {"fail_69", t_fail_69}, {"fail_70", t_fail_70}, {"fail_71", t_fail_71},
            {"fail_72", t_fail_72}, {"fail_73", t_fail_73}, {"fail_74", t_fail_74}, {"fail_75", t_fail_75}, {"fail_76", t_fail_76}, {"fail_77", t_fail_77},
            {"fail_78", t_fail_78}, {"fail_79", t_fail_79}, {"fail_80", t_fail_80}, {"fail_81", t_fail_81}, {"fail_82", t_fail_82}, {"fail_83", t_fail_83},
            {"fail_84", t_fail_84}, {"fail_85", t_fail_85}, {"fail_86", t_fail_86}, {"fail_87", t_fail_87}, {"fail_88", t_fail_88}, {"fail_89", t_fail_89},
            {"fail_90", t_fail_90}, {"fail_91", t_fail_91}, {"fail_92", t_fail_92}, {"fail_93", t_fail_93}, {"fail_94", t_fail_94}, {"fail_95", t_fail_95},
            {"full_00", t_full_00}, {"full_01", t_full_01}, {"full_02", t_full_02}, {"full_03", t_full_03}, {"full_04", t_full_04}, {"full_05", t_full_05},
            {"full_06", t_full_06}, {"full_07", t_full_07}, {"full_08", t_full_08}, {"full_09", t_full_09}, {"full_10", t_full_10}, {"full_11", t_full_11},
            {"full_12", t_full_12}, {"full_13", t_full_13}, {"full_14", t_full_14}, {"full_15", t_full_15}, {"full_16", t_full_16}, {"full_17", t_full_17},
            {"full_18", t_full_18}, {"full_19", t_full_19}, {"full_20", t_full_20}, {"full_21", t_full_21}, {"full_22", t_full_22}, {"full_23", t_full_23},
            {"full_24", t_full_24}, {"full_25", t_full_25}, {"full_26", t_full_26}, {"full_27", t_full_27}, {"full_28", t_full_28}, {"full_29", t_full_29},
            {"full_30", t_full_30}, {"full_31", t_full_31}, {"full_32", t_full_32}, {"full_33", t_full_33}, {"full_34", t_full_34}, {"full_35", t_full_35},
            {"full_36", t_full_36}, {"full_37", t_full_37}, {"full_38", t_full_38}, {"full_39", t_full_39}, {"full_40", t_full_40}, {"full_41", t_full_41},
            {"full_42", t_full_42}, {"full_43", t_full_43}, {"full_44", t_full_44}, {"full_45", t_full_45}, {"full_46", t_full_46}, {"full_47", t_full_47},
            {"full_48", t_full_48}, {"full_49", t_full_49}, {"full_50", t_full_50}, {"full_51", t_full_51}, {"full_52", t_full_52}, {"full_53", t_full_53},
            {"full_54", t_full_54}, {"full_55", t_full_55}, {"full_56", t_full_56}, {"full_57", t_full_57}, {"full_58", t_full_58}, {"full_59", t_full_59},
            {"full_60", t_full_60}, {"full_61", t_full_61}, {"full_62", t_full_62}, {"full_63", t_full_63}, {"full_64", t_full_64}, {"full_65", t_full_65},
            {"full_66", t_full_66}, {"full_67", t_full_67}, {"full_68", t_full_68}, {"full_69", t_full_69}, {"full_70", t_full_70}, {"full_71", t_full_71},
            {"full_72", t_full_72}, {"full_73", t_full_73}, {"full_74", t_full_74}, {"full_75", t_full_75}, {"full_76", t_full_76}, {"full_77", t_full_77},
            {"full_78", t_full_78}, {"full_79", t_full_79}, {"full_80", t_full_80}, {"full_81", t_full_81}, {"full_82", t_full_82}, {"full_83", t_full_83},
            {"full_84", t_full_84}, {"full_85", t_full_85}, {"full_86", t_full_86}, {"full_87", t_full_87}, {"full_88", t_full_88}, {"full_89", t_full_89},
            {"full_90", t_full_90}, {"full_91", t_full_91}, {"full_92", t_full_92}, {"full_93", t_full_93}, {"full_94", t_full_94}, {"full_95", t_full_95}};

int main(int count, char **words) {
    return ctest_run(count, words, "fail", cases, sizeof cases / sizeof cases[0]);
}
