#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/freshrule/freshrule.h"
#include "lib/ds/freshrule/tests/freshrule_kit.h"

enum { PROOFS = 9 };

typedef struct proof_word {
    uint64_t answer;
    uint8_t engine;
    uint8_t image;
} proof_word;

static const proof_word words[PROOFS] = {{29, 5, 7}, {30, 5, 7}, {31, 5, 7}, {44, 5, 7}, {33, 5, 7}, {34, 6, 7}, {35, 5, 8}, {40, 5, 7}, {50, 6, 7}};

static freshrule_kit g_kit;
static freshrule_result g_result;
static freshrule_proof g_proofs[PROOFS];

static void begin(void) {
    for (uint32_t index = 0; index < PROOFS; index++) {
        g_proofs[index] = freshrule_kit_proof(words[index].answer, words[index].engine, words[index].image);
    }
    freshrule_kit_night(&g_kit, "r", "g");
    for (uint32_t run = 0; run < 3; run++) freshrule_kit_run(&g_kit, "r");
}

static uint64_t from_of(freshrule_past past) {
    freshrule_judge(&past, &g_kit.night, &g_result);
    return g_result.doubt.from;
}

static uint64_t from_after(uint64_t trusted) {
    return from_of(freshrule_kit_past(trusted, 0));
}

static void check_row(ctest_t *test, uint32_t count, const freshrule_row *wanted) {
    freshrule_row row = freshrule_concerned(&g_result.doubt, g_proofs, count);
    CHECK_EQ_U64(test, g_result.verdict, FRESHRULE_DIFFERS);
    CHECK_EQ_U64(test, row.first, wanted->first);
    CHECK_EQ_U64(test, row.last, wanted->last);
    CHECK_EQ_U64(test, row.count, wanted->count);
}

static void t_r15_a_difference_withdraws_every_proof_since_the_last_good_night(ctest_t *test) {
    begin();
    from_of(freshrule_kit_past(30, 0));
    check_row(test, PROOFS, &(freshrule_row){31, 44, 4});
}

static void t_without_a_good_night_of_this_engine_and_image_all_go(ctest_t *test) {
    const freshrule_past nothing = {0};
    freshrule_past other = freshrule_kit_past(30, 0);
    begin();
    from_of(nothing);
    check_row(test, PROOFS, &(freshrule_row){29, 44, 6});
    other.engine = freshrule_kit_digest(6);
    from_of(other);
    check_row(test, PROOFS, &(freshrule_row){29, 44, 6});
    other = freshrule_kit_past(30, 0);
    other.image = freshrule_kit_digest(8);
    from_of(other);
    check_row(test, PROOFS, &(freshrule_row){29, 44, 6});
}

static void t_nothing_that_fits_gives_an_empty_row(ctest_t *test) {
    begin();
    g_proofs[0] = freshrule_kit_proof(30, 5, 7);
    g_proofs[1] = freshrule_kit_proof(40, 5, 6);
    from_of(freshrule_kit_past(30, 0));
    check_row(test, 2, &(freshrule_row){0, 0, 0});
    check_row(test, 0, &(freshrule_row){0, 0, 0});
}

static void t_an_answer_that_was_the_same_last_night_goes_too(ctest_t *test) {
    static const uint64_t trusted[] = {40, 41, 39, 38};
    static const uint64_t wanted[] = {40, 40, 40, 39};
    begin();
    for (uint32_t index = 0; index < 4; index++) CHECK_EQ_U64(test, from_after(trusted[index]), wanted[index]);
    g_kit.night.oldest_answer = UINT64_MAX;
    CHECK_EQ_U64(test, from_after(UINT64_MAX), UINT64_MAX);
}

static void t_an_unknown_oldest_answer_puts_all_in_doubt(ctest_t *test) {
    const freshrule_past nothing = {0};
    begin();
    g_kit.night.oldest_answer = 0;
    CHECK_EQ_U64(test, from_after(40), 1);
    CHECK_EQ_U64(test, from_of(nothing), 1);
}

CTEST_SUITE("freshrule_doubt",
            {"r15_a_difference_withdraws_every_proof_since_the_last_good_night", t_r15_a_difference_withdraws_every_proof_since_the_last_good_night},
            {"without_a_good_night_of_this_engine_and_image_all_go", t_without_a_good_night_of_this_engine_and_image_all_go},
            {"nothing_that_fits_gives_an_empty_row", t_nothing_that_fits_gives_an_empty_row},
            {"an_answer_that_was_the_same_last_night_goes_too", t_an_answer_that_was_the_same_last_night_goes_too},
            {"an_unknown_oldest_answer_puts_all_in_doubt", t_an_unknown_oldest_answer_puts_all_in_doubt})
