#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people/tests/people_bench.h"

static const char *const boss[] = {"boss@example.com"};
static people_owners before;
static unsigned char tail[400];

typedef struct stored_owners {
    uint8_t count;
    uint8_t lengths[4];
    uint32_t tail_bytes;
} stored_owners;

static evtest_rc fold_stored(const stored_owners *stored) {
    people_owners_seeded seeded = {.count = stored->count, .email_1_bytes = stored->lengths[0],
                                   .email_2_bytes = stored->lengths[1], .email_3_bytes = stored->lengths[2],
                                   .email_4_bytes = stored->lengths[3]};
    bench_payload payload = {PEOPLE_OWNERS_SEEDED, &seeded, sizeof seeded, tail, stored->tail_bytes};
    memset(tail, 'a', sizeof tail);
    tail[1] = '@';
    return people_bench_fold_payload(&payload);
}

static bool open_with_boss(void) {
    if (!people_bench_open()) return false;
    if (people_bench_seed_owners(boss, 1) != EVTEST_OK) return false;
    before = *people_bench_owners();
    return before.count == 1u && before.email_bytes[0] == 16u;
}

static bool unchanged(void) {
    return memcmp(people_bench_owners(), &before, sizeof before) == 0;
}

static void t_the_selector_is_264_bytes_after_the_seed(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(people_owners), 264);
    CHECK_EQ_U64(test, offsetof(people_state, owners), 12);
    CHECK_EQ_U64(test, sizeof(people_state), 276);
    CHECK_EQ_U64(test, people_module.selector_count, 2);
    CHECK_EQ_STR(test, people_module.selectors[1].name, "people.owners");
    CHECK_EQ_U64(test, people_module.selectors[1].bytes, 264);
    CHECK_EQ_U64(test, people_module.selectors[1].folds[0].kind, 8212);
    CHECK_EQ_STR(test, people_module.reads[2].selector, "people.owners");
}

static void t_a_fresh_log_holds_no_owner(ctest_t *test) {
    people_owners nobody;
    memset(&nobody, 0, sizeof nobody);
    CHECK(test, people_bench_open());
    CHECK_EQ_MEM(test, people_bench_owners(), sizeof nobody, &nobody, sizeof nobody);
}

static void t_four_owners_are_stored_as_given(ctest_t *test) {
    static const char *const four[] = {"one@example.com", "Two@Example.com", "t@3", "four@example.com"};
    CHECK(test, people_bench_open());
    CHECK_EQ_I64(test, people_bench_seed_owners(four, 4), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_owners()->count, 4);
    CHECK_EQ_U64(test, people_bench_owners()->email_bytes[1], 15);
    CHECK_EQ_U64(test, people_bench_owners()->email_bytes[2], 3);
    CHECK_EQ_MEM(test, people_bench_owners()->email[1], 15, "Two@Example.com", 15);
    CHECK_EQ_MEM(test, people_bench_owners()->email[3], 16, "four@example.com", 16);
    CHECK_EQ_U64(test, people_bench_owners()->email[0][15], 0);
}

static void t_a_sixty_four_byte_email_is_stored_and_sixty_five_is_ignored(ctest_t *test) {
    stored_owners longest = {.count = 1, .lengths = {64, 0, 0, 0}, .tail_bytes = 64};
    stored_owners over = {.count = 1, .lengths = {65, 0, 0, 0}, .tail_bytes = 65};
    CHECK(test, open_with_boss());
    CHECK_EQ_I64(test, fold_stored(&over), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, fold_stored(&longest), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_owners()->count, 1);
    CHECK_EQ_U64(test, people_bench_owners()->email_bytes[0], 64);
    CHECK_EQ_U64(test, people_bench_owners()->email[0][63], 'a');
}

static void t_a_three_byte_email_is_stored_and_two_is_ignored(ctest_t *test) {
    stored_owners shortest = {.count = 1, .lengths = {3, 0, 0, 0}, .tail_bytes = 3};
    stored_owners under = {.count = 1, .lengths = {2, 0, 0, 0}, .tail_bytes = 2};
    stored_owners empty = {.count = 1, .lengths = {0, 0, 0, 0}, .tail_bytes = 0};
    CHECK(test, open_with_boss());
    CHECK_EQ_I64(test, fold_stored(&under), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, fold_stored(&empty), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, fold_stored(&shortest), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_owners()->email_bytes[0], 3);
}

static void t_a_stored_count_of_five_is_ignored(ctest_t *test) {
    stored_owners five = {.count = 5, .lengths = {3, 3, 3, 3}, .tail_bytes = 12};
    stored_owners four = {.count = 4, .lengths = {3, 3, 3, 3}, .tail_bytes = 12};
    CHECK(test, open_with_boss());
    CHECK_EQ_I64(test, fold_stored(&five), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, fold_stored(&four), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_owners()->count, 4);
}

static void t_extreme_stored_fields_are_ignored(ctest_t *test) {
    stored_owners widest = {.count = UINT8_MAX, .lengths = {255, 1, 0, 0}, .tail_bytes = 256};
    stored_owners counted = {.count = UINT8_MAX, .lengths = {0, 0, 0, 0}, .tail_bytes = 0};
    stored_owners beyond = {.count = 1, .lengths = {3, 3, 0, 0}, .tail_bytes = 6};
    stored_owners last = {.count = 3, .lengths = {3, 3, 3, 64}, .tail_bytes = 73};
    CHECK(test, open_with_boss());
    CHECK_EQ_I64(test, fold_stored(&widest), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, fold_stored(&counted), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, fold_stored(&beyond), EVTEST_OK);
    CHECK(test, unchanged());
    CHECK_EQ_I64(test, fold_stored(&last), EVTEST_OK);
    CHECK(test, unchanged());
}

static void t_a_damaged_record_leaves_the_owner_in_charge(ctest_t *test) {
    stored_owners five = {.count = 5, .lengths = {3, 3, 3, 3}, .tail_bytes = 12};
    CHECK(test, open_with_boss());
    CHECK_EQ_U64(test, people_bench_person("Staff Example", "staff@example.com"), 1);
    CHECK_EQ_I64(test, fold_stored(&five), EVTEST_OK);
    people_bench_caller(1, CALL_CALLER_PERSON);
    CHECK_EQ_I64(test, people_bench_remove(1, false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 2);
    CHECK_EQ_U64(test, people_bench_kind(0), PEOPLE_REJECTED);
}

static void t_the_fold_is_the_same_on_a_refold(ctest_t *test) {
    static const char *const two[] = {"one@example.com", "two@example.com"};
    CHECK(test, people_bench_open());
    CHECK_EQ_I64(test, people_bench_seed_owners(two, 2), EVTEST_OK);
    before = *people_bench_owners();
    CHECK_EQ_I64(test, evtest_kit_refold(people_bench_kit()), EVTEST_OK);
    CHECK(test, unchanged());
}

static void t_a_rejection_of_reason_eight_folds_as_reason_one_does(ctest_t *test) {
    static venue_people_people first;
    people_rejected rejected = {.person = 0, .holder = 0, .request = 1, .reason = 1};
    CHECK(test, people_bench_open());
    CHECK_EQ_I64(test, people_bench_fold(PEOPLE_REJECTED, &rejected, sizeof rejected, NULL), EVTEST_OK);
    first = *people_bench_people();
    CHECK(test, people_bench_open());
    rejected.reason = 8;
    CHECK_EQ_I64(test, people_bench_fold(PEOPLE_REJECTED, &rejected, sizeof rejected, NULL), EVTEST_OK);
    CHECK_EQ_MEM(test, people_bench_people(), sizeof first, &first, sizeof first);
    CHECK_EQ_U64(test, first.n_rejected, 1);
}

CTEST_SUITE("people_owners_fold",
            {"the_selector_is_264_bytes_after_the_seed", t_the_selector_is_264_bytes_after_the_seed},
            {"a_fresh_log_holds_no_owner", t_a_fresh_log_holds_no_owner},
            {"four_owners_are_stored_as_given", t_four_owners_are_stored_as_given},
            {"a_sixty_four_byte_email_is_stored_and_sixty_five_is_ignored",
             t_a_sixty_four_byte_email_is_stored_and_sixty_five_is_ignored},
            {"a_three_byte_email_is_stored_and_two_is_ignored", t_a_three_byte_email_is_stored_and_two_is_ignored},
            {"a_stored_count_of_five_is_ignored", t_a_stored_count_of_five_is_ignored},
            {"extreme_stored_fields_are_ignored", t_extreme_stored_fields_are_ignored},
            {"a_damaged_record_leaves_the_owner_in_charge", t_a_damaged_record_leaves_the_owner_in_charge},
            {"the_fold_is_the_same_on_a_refold", t_the_fold_is_the_same_on_a_refold},
            {"a_rejection_of_reason_eight_folds_as_reason_one_does", t_a_rejection_of_reason_eight_folds_as_reason_one_does})
