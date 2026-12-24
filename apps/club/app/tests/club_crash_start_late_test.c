#include <stdint.h>

#include "apps/club/app/tests/club_sweep.h"
#include "ctest/ctest.h"

static void club_crash_fresh_225_228(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[56]);
}

static void club_crash_fresh_229_232(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[57]);
}

static void club_crash_fresh_233_236(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[58]);
}

static void club_crash_fresh_237_240(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[59]);
}

static void club_crash_fresh_241_244(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[60]);
}

static void club_crash_fresh_245_248(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[61]);
}

static void club_crash_fresh_249_252(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[62]);
}

static void club_crash_fresh_253_256(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[63]);
}

static void club_crash_fresh_257_260(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[64]);
}

static void club_crash_fresh_261_264(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[65]);
}

static void club_crash_fresh_265_268(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[66]);
}

static void club_crash_fresh_269_272(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[67]);
}

static void club_crash_fresh_273_276(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[68]);
}

static void club_crash_fresh_277_280(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[69]);
}

static void club_crash_fresh_281_284(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[70]);
}

static void club_crash_fresh_285_288(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[71]);
}

static void club_crash_fresh_289_292(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[72]);
}

static void club_crash_fresh_293_296(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[73]);
}

static void club_crash_fresh_297_300(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[74]);
}

static void club_crash_fresh_301_304(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[75]);
}

static void club_crash_fresh_305_308(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[76]);
}

static void club_crash_fresh_309_312(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[77]);
}

static void club_crash_fresh_313_316(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[78]);
}

static void club_crash_fresh_317_320(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[79]);
}

static void club_crash_fresh_321_324(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[80]);
}

static void club_crash_fresh_325_328(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[81]);
}

static void club_crash_fresh_329_332(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[82]);
}

static void club_crash_fresh_333_336(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[83]);
}

CTEST_SUITE("club_crash_start_late",
            {"a_crash_at_points_225_to_228_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_225_228},
            {"a_crash_at_points_229_to_232_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_229_232},
            {"a_crash_at_points_233_to_236_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_233_236},
            {"a_crash_at_points_237_to_240_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_237_240},
            {"a_crash_at_points_241_to_244_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_241_244},
            {"a_crash_at_points_245_to_248_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_245_248},
            {"a_crash_at_points_249_to_252_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_249_252},
            {"a_crash_at_points_253_to_256_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_253_256},
            {"a_crash_at_points_257_to_260_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_257_260},
            {"a_crash_at_points_261_to_264_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_261_264},
            {"a_crash_at_points_265_to_268_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_265_268},
            {"a_crash_at_points_269_to_272_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_269_272},
            {"a_crash_at_points_273_to_276_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_273_276},
            {"a_crash_at_points_277_to_280_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_277_280},
            {"a_crash_at_points_281_to_284_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_281_284},
            {"a_crash_at_points_285_to_288_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_285_288},
            {"a_crash_at_points_289_to_292_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_289_292},
            {"a_crash_at_points_293_to_296_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_293_296},
            {"a_crash_at_points_297_to_300_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_297_300},
            {"a_crash_at_points_301_to_304_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_301_304},
            {"a_crash_at_points_305_to_308_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_305_308},
            {"a_crash_at_points_309_to_312_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_309_312},
            {"a_crash_at_points_313_to_316_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_313_316},
            {"a_crash_at_points_317_to_320_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_317_320},
            {"a_crash_at_points_321_to_324_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_321_324},
            {"a_crash_at_points_325_to_328_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_325_328},
            {"a_crash_at_points_329_to_332_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_329_332},
            {"a_crash_at_points_333_to_336_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_333_336})
