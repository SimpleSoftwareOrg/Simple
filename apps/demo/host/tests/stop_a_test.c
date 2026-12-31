#include <stdint.h>

#include "apps/demo/host/tests/harm_shares.h"
#include "ctest/ctest.h"

static void check_stop(ctest_t *test, uint32_t first) {
    CHECK_EQ_STR(test, harm_stop(first), "right");
}

static void t_stop_000(ctest_t *test) { check_stop(test, 0); }
static void t_stop_001(ctest_t *test) { check_stop(test, 1); }
static void t_stop_002(ctest_t *test) { check_stop(test, 2); }
static void t_stop_003(ctest_t *test) { check_stop(test, 3); }
static void t_stop_004(ctest_t *test) { check_stop(test, 4); }
static void t_stop_005(ctest_t *test) { check_stop(test, 5); }
static void t_stop_006(ctest_t *test) { check_stop(test, 6); }
static void t_stop_007(ctest_t *test) { check_stop(test, 7); }
static void t_stop_008(ctest_t *test) { check_stop(test, 8); }
static void t_stop_009(ctest_t *test) { check_stop(test, 9); }
static void t_stop_010(ctest_t *test) { check_stop(test, 10); }
static void t_stop_011(ctest_t *test) { check_stop(test, 11); }
static void t_stop_012(ctest_t *test) { check_stop(test, 12); }
static void t_stop_013(ctest_t *test) { check_stop(test, 13); }
static void t_stop_014(ctest_t *test) { check_stop(test, 14); }
static void t_stop_015(ctest_t *test) { check_stop(test, 15); }
static void t_stop_016(ctest_t *test) { check_stop(test, 16); }
static void t_stop_017(ctest_t *test) { check_stop(test, 17); }
static void t_stop_018(ctest_t *test) { check_stop(test, 18); }
static void t_stop_019(ctest_t *test) { check_stop(test, 19); }
static void t_stop_020(ctest_t *test) { check_stop(test, 20); }
static void t_stop_021(ctest_t *test) { check_stop(test, 21); }
static void t_stop_022(ctest_t *test) { check_stop(test, 22); }
static void t_stop_023(ctest_t *test) { check_stop(test, 23); }
static void t_stop_024(ctest_t *test) { check_stop(test, 24); }
static void t_stop_025(ctest_t *test) { check_stop(test, 25); }
static void t_stop_026(ctest_t *test) { check_stop(test, 26); }
static void t_stop_027(ctest_t *test) { check_stop(test, 27); }
static void t_stop_028(ctest_t *test) { check_stop(test, 28); }
static void t_stop_029(ctest_t *test) { check_stop(test, 29); }
static void t_stop_030(ctest_t *test) { check_stop(test, 30); }
static void t_stop_031(ctest_t *test) { check_stop(test, 31); }
static void t_stop_032(ctest_t *test) { check_stop(test, 32); }
static void t_stop_033(ctest_t *test) { check_stop(test, 33); }
static void t_stop_034(ctest_t *test) { check_stop(test, 34); }
static void t_stop_035(ctest_t *test) { check_stop(test, 35); }
static void t_stop_036(ctest_t *test) { check_stop(test, 36); }
static void t_stop_037(ctest_t *test) { check_stop(test, 37); }
static void t_stop_038(ctest_t *test) { check_stop(test, 38); }
static void t_stop_039(ctest_t *test) { check_stop(test, 39); }
static void t_stop_040(ctest_t *test) { check_stop(test, 40); }
static void t_stop_041(ctest_t *test) { check_stop(test, 41); }
static void t_stop_042(ctest_t *test) { check_stop(test, 42); }
static void t_stop_043(ctest_t *test) { check_stop(test, 43); }
static void t_stop_044(ctest_t *test) { check_stop(test, 44); }
static void t_stop_045(ctest_t *test) { check_stop(test, 45); }
static void t_stop_046(ctest_t *test) { check_stop(test, 46); }
static void t_stop_047(ctest_t *test) { check_stop(test, 47); }
static void t_stop_048(ctest_t *test) { check_stop(test, 48); }
static void t_stop_049(ctest_t *test) { check_stop(test, 49); }
static void t_stop_050(ctest_t *test) { check_stop(test, 50); }
static void t_stop_051(ctest_t *test) { check_stop(test, 51); }
static void t_stop_052(ctest_t *test) { check_stop(test, 52); }
static void t_stop_053(ctest_t *test) { check_stop(test, 53); }
static void t_stop_054(ctest_t *test) { check_stop(test, 54); }
static void t_stop_055(ctest_t *test) { check_stop(test, 55); }
static void t_stop_056(ctest_t *test) { check_stop(test, 56); }
static void t_stop_057(ctest_t *test) { check_stop(test, 57); }
static void t_stop_058(ctest_t *test) { check_stop(test, 58); }
static void t_stop_059(ctest_t *test) { check_stop(test, 59); }
static void t_stop_060(ctest_t *test) { check_stop(test, 60); }
static void t_stop_061(ctest_t *test) { check_stop(test, 61); }
static void t_stop_062(ctest_t *test) { check_stop(test, 62); }
static void t_stop_063(ctest_t *test) { check_stop(test, 63); }
static void t_stop_064(ctest_t *test) { check_stop(test, 64); }
static void t_stop_065(ctest_t *test) { check_stop(test, 65); }
static void t_stop_066(ctest_t *test) { check_stop(test, 66); }
static void t_stop_067(ctest_t *test) { check_stop(test, 67); }
static void t_stop_068(ctest_t *test) { check_stop(test, 68); }
static void t_stop_069(ctest_t *test) { check_stop(test, 69); }
static void t_stop_070(ctest_t *test) { check_stop(test, 70); }
static void t_stop_071(ctest_t *test) { check_stop(test, 71); }
static void t_stop_072(ctest_t *test) { check_stop(test, 72); }
static void t_stop_073(ctest_t *test) { check_stop(test, 73); }
static void t_stop_074(ctest_t *test) { check_stop(test, 74); }
static void t_stop_075(ctest_t *test) { check_stop(test, 75); }
static void t_stop_076(ctest_t *test) { check_stop(test, 76); }
static void t_stop_077(ctest_t *test) { check_stop(test, 77); }
static void t_stop_078(ctest_t *test) { check_stop(test, 78); }
static void t_stop_079(ctest_t *test) { check_stop(test, 79); }
static void t_stop_080(ctest_t *test) { check_stop(test, 80); }
static void t_stop_081(ctest_t *test) { check_stop(test, 81); }
static void t_stop_082(ctest_t *test) { check_stop(test, 82); }
static void t_stop_083(ctest_t *test) { check_stop(test, 83); }
static void t_stop_084(ctest_t *test) { check_stop(test, 84); }
static void t_stop_085(ctest_t *test) { check_stop(test, 85); }
static void t_stop_086(ctest_t *test) { check_stop(test, 86); }
static void t_stop_087(ctest_t *test) { check_stop(test, 87); }
static void t_stop_088(ctest_t *test) { check_stop(test, 88); }
static void t_stop_089(ctest_t *test) { check_stop(test, 89); }

static const ctest_case_t cases[] = {
    {"stop_000", t_stop_000}, {"stop_001", t_stop_001}, {"stop_002", t_stop_002}, {"stop_003", t_stop_003},
    {"stop_004", t_stop_004}, {"stop_005", t_stop_005}, {"stop_006", t_stop_006}, {"stop_007", t_stop_007},
    {"stop_008", t_stop_008}, {"stop_009", t_stop_009}, {"stop_010", t_stop_010}, {"stop_011", t_stop_011},
    {"stop_012", t_stop_012}, {"stop_013", t_stop_013}, {"stop_014", t_stop_014}, {"stop_015", t_stop_015},
    {"stop_016", t_stop_016}, {"stop_017", t_stop_017}, {"stop_018", t_stop_018}, {"stop_019", t_stop_019},
    {"stop_020", t_stop_020}, {"stop_021", t_stop_021}, {"stop_022", t_stop_022}, {"stop_023", t_stop_023},
    {"stop_024", t_stop_024}, {"stop_025", t_stop_025}, {"stop_026", t_stop_026}, {"stop_027", t_stop_027},
    {"stop_028", t_stop_028}, {"stop_029", t_stop_029}, {"stop_030", t_stop_030}, {"stop_031", t_stop_031},
    {"stop_032", t_stop_032}, {"stop_033", t_stop_033}, {"stop_034", t_stop_034}, {"stop_035", t_stop_035},
    {"stop_036", t_stop_036}, {"stop_037", t_stop_037}, {"stop_038", t_stop_038}, {"stop_039", t_stop_039},
    {"stop_040", t_stop_040}, {"stop_041", t_stop_041}, {"stop_042", t_stop_042}, {"stop_043", t_stop_043},
    {"stop_044", t_stop_044}, {"stop_045", t_stop_045}, {"stop_046", t_stop_046}, {"stop_047", t_stop_047},
    {"stop_048", t_stop_048}, {"stop_049", t_stop_049}, {"stop_050", t_stop_050}, {"stop_051", t_stop_051},
    {"stop_052", t_stop_052}, {"stop_053", t_stop_053}, {"stop_054", t_stop_054}, {"stop_055", t_stop_055},
    {"stop_056", t_stop_056}, {"stop_057", t_stop_057}, {"stop_058", t_stop_058}, {"stop_059", t_stop_059},
    {"stop_060", t_stop_060}, {"stop_061", t_stop_061}, {"stop_062", t_stop_062}, {"stop_063", t_stop_063},
    {"stop_064", t_stop_064}, {"stop_065", t_stop_065}, {"stop_066", t_stop_066}, {"stop_067", t_stop_067},
    {"stop_068", t_stop_068}, {"stop_069", t_stop_069}, {"stop_070", t_stop_070}, {"stop_071", t_stop_071},
    {"stop_072", t_stop_072}, {"stop_073", t_stop_073}, {"stop_074", t_stop_074}, {"stop_075", t_stop_075},
    {"stop_076", t_stop_076}, {"stop_077", t_stop_077}, {"stop_078", t_stop_078}, {"stop_079", t_stop_079},
    {"stop_080", t_stop_080}, {"stop_081", t_stop_081}, {"stop_082", t_stop_082}, {"stop_083", t_stop_083},
    {"stop_084", t_stop_084}, {"stop_085", t_stop_085}, {"stop_086", t_stop_086}, {"stop_087", t_stop_087},
    {"stop_088", t_stop_088}, {"stop_089", t_stop_089},
};

int main(int count, char **words) {
    return ctest_run(count, words, "stop_a", cases, sizeof cases / sizeof cases[0]);
}
