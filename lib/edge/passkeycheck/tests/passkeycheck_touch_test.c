#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/passkeycheck/tests/passkeycheck_expect.h"

enum { SEEN = PASSKEYDATA_PRESENT | PASSKEYDATA_VERIFIED, TOUCH_BYTES = 37 };

static void flags_give(ctest_t *test, uint8_t flags, passkeycheck_code wanted) {
    passkeycheck_wish wish = passkeycheck_kit_good_touch;
    wish.flags = flags;
    passkeycheck_expect_touch(test, &wish, wanted);
}

static void counters_give(ctest_t *test, uint32_t stored, uint32_t sent, passkeycheck_code wanted) {
    passkeycheck_wish wish = passkeycheck_kit_good_touch;
    wish.counter = sent;
    passkeycheck_kit_build(&wish);
    passkeycheck_kit_sign();
    passkeycheck_kit_now.stored.counter = stored;
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), wanted);
    CHECK_EQ_U64(test, passkeycheck_kit_now.used.counter, wanted == PASSKEYCHECK_OK ? sent : 0);
}

static void t_a_good_touch_passes(ctest_t *test) {
    passkeycheck_expect_touch(test, &passkeycheck_kit_good_touch, PASSKEYCHECK_OK);
}

static void t_every_changed_bit_of_the_address_hash_is_refused(ctest_t *test) {
    for (size_t bit = 0; bit < PASSKEYCHECK_HASH_BYTES * 8; bit++) {
        passkeycheck_kit_build(&passkeycheck_kit_good_touch);
        passkeycheck_kit_now.device[bit / 8] ^= (uint8_t)(1u << bit % 8);
        passkeycheck_kit_sign();
        CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_ADDRESS);
    }
}

static void t_a_touch_without_a_person_present_is_refused(ctest_t *test) {
    flags_give(test, PASSKEYDATA_VERIFIED, PASSKEYCHECK_E_NOT_PRESENT);
}

static void t_a_touch_without_the_person_verified_is_refused(ctest_t *test) {
    flags_give(test, PASSKEYDATA_PRESENT, PASSKEYCHECK_E_NOT_VERIFIED);
}

static void t_a_backup_that_may_not_be_is_refused(ctest_t *test) {
    flags_give(test, SEEN | PASSKEYDATA_BACKED_UP, PASSKEYCHECK_E_BACKUP);
}

static void stored_and_sent_flags_give(ctest_t *test, uint8_t stored, uint8_t sent, passkeycheck_code wanted) {
    passkeycheck_wish wish = passkeycheck_kit_good_touch;
    wish.flags = SEEN | sent;
    passkeycheck_kit_build(&wish);
    passkeycheck_kit_sign();
    passkeycheck_kit_now.stored.flags = SEEN | PASSKEYDATA_NEW_KEY | stored;
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), wanted);
}

static void t_whether_it_may_be_backed_up_never_changes(ctest_t *test) {
    const uint8_t both = PASSKEYDATA_MAY_BACK_UP | PASSKEYDATA_BACKED_UP;
    stored_and_sent_flags_give(test, 0, PASSKEYDATA_MAY_BACK_UP, PASSKEYCHECK_E_BACKUP_CHANGED);
    stored_and_sent_flags_give(test, 0, both, PASSKEYCHECK_E_BACKUP_CHANGED);
    stored_and_sent_flags_give(test, PASSKEYDATA_MAY_BACK_UP, 0, PASSKEYCHECK_E_BACKUP_CHANGED);
    stored_and_sent_flags_give(test, both, 0, PASSKEYCHECK_E_BACKUP_CHANGED);
}

static void t_whether_it_is_backed_up_may_change(ctest_t *test) {
    const uint8_t both = PASSKEYDATA_MAY_BACK_UP | PASSKEYDATA_BACKED_UP;
    stored_and_sent_flags_give(test, PASSKEYDATA_MAY_BACK_UP, both, PASSKEYCHECK_OK);
    stored_and_sent_flags_give(test, both, PASSKEYDATA_MAY_BACK_UP, PASSKEYCHECK_OK);
    stored_and_sent_flags_give(test, both, both, PASSKEYCHECK_OK);
}

static void t_every_changed_bit_of_the_signature_is_refused(ctest_t *test) {
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    passkeycheck_kit_build(&passkeycheck_kit_good_touch);
    passkeycheck_kit_sign();
    for (size_t bit = 0; bit < kit->signature_size * 8; bit++) {
        kit->signature[bit / 8] ^= (uint8_t)(1u << bit % 8);
        CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_SIGNATURE);
        kit->signature[bit / 8] ^= (uint8_t)(1u << bit % 8);
    }
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_OK);
    kit->signature_size++;
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_SIGNATURE);
    kit->signature_size = 0;
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_SIGNATURE);
}

static void t_the_signature_covers_both_kinds_of_data(ctest_t *test) {
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    passkeycheck_wish wish = passkeycheck_kit_good_touch;
    passkeycheck_kit_build(&wish);
    passkeycheck_kit_sign();
    wish.behind = ",\"crossOrigin\":false ";
    passkeycheck_kit_build(&wish);
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_SIGNATURE);
    wish = passkeycheck_kit_good_touch;
    wish.counter++;
    passkeycheck_kit_build(&wish);
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_SIGNATURE);
    CHECK_EQ_U64(test, kit->used.counter, 0);
}

static void t_a_touch_of_another_key_is_refused(ctest_t *test) {
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    es256_key_t other;
    passkeycheck_kit_used_example(&passkeycheck_examples[0]);
    other = kit->stored.key;
    passkeycheck_kit_build(&passkeycheck_kit_good_touch);
    passkeycheck_kit_sign();
    kit->stored.key = other;
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_SIGNATURE);
}

static void t_a_stored_key_beside_the_curve_is_refused(ctest_t *test) {
    passkeycheck_kit_build(&passkeycheck_kit_good_touch);
    passkeycheck_kit_sign();
    passkeycheck_kit_now.stored.key.y[31] ^= 1;
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_POINT);
}

static void t_a_counter_that_stands_still_is_refused(ctest_t *test) {
    counters_give(test, 1, 1, PASSKEYCHECK_E_COUNTER);
    counters_give(test, UINT32_MAX, UINT32_MAX, PASSKEYCHECK_E_COUNTER);
}

static void t_a_counter_that_goes_back_is_refused(ctest_t *test) {
    counters_give(test, 7, 6, PASSKEYCHECK_E_COUNTER);
    counters_give(test, 1, 0, PASSKEYCHECK_E_COUNTER);
    counters_give(test, 0x80000000u, 0x7fffffffu, PASSKEYCHECK_E_COUNTER);
}

static void t_a_counter_that_goes_up_is_fine(ctest_t *test) {
    counters_give(test, 0, 1, PASSKEYCHECK_OK);
    counters_give(test, 7, 8, PASSKEYCHECK_OK);
    counters_give(test, 7, UINT32_MAX, PASSKEYCHECK_OK);
}

static void t_two_zero_counters_are_fine(ctest_t *test) {
    counters_give(test, 0, 0, PASSKEYCHECK_OK);
}

static void t_device_data_that_cannot_be_read_is_refused(ctest_t *test) {
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    for (size_t size = 0; size < TOUCH_BYTES; size++) {
        passkeycheck_kit_build(&passkeycheck_kit_good_touch);
        kit->device_size = size;
        passkeycheck_kit_sign();
        CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_DEVICE);
    }
}

static void t_a_touch_may_have_256_bytes_of_device_data(ctest_t *test) {
    passkeycheck_wish wish = passkeycheck_kit_good_touch;
    wish.flags |= PASSKEYDATA_MORE;
    wish.more = PASSKEYCHECK_TOUCH_DEVICE_MOST - TOUCH_BYTES;
    passkeycheck_expect_touch(test, &wish, PASSKEYCHECK_OK);
    wish.more++;
    passkeycheck_expect_touch(test, &wish, PASSKEYCHECK_E_DEVICE);
}

CTEST_SUITE("passkeycheck_touch", {"a_good_touch_passes", t_a_good_touch_passes},
            {"every_changed_bit_of_the_address_hash_is_refused", t_every_changed_bit_of_the_address_hash_is_refused},
            {"a_touch_without_a_person_present_is_refused", t_a_touch_without_a_person_present_is_refused},
            {"a_touch_without_the_person_verified_is_refused", t_a_touch_without_the_person_verified_is_refused},
            {"a_backup_that_may_not_be_is_refused", t_a_backup_that_may_not_be_is_refused},
            {"whether_it_may_be_backed_up_never_changes", t_whether_it_may_be_backed_up_never_changes},
            {"whether_it_is_backed_up_may_change", t_whether_it_is_backed_up_may_change},
            {"every_changed_bit_of_the_signature_is_refused", t_every_changed_bit_of_the_signature_is_refused},
            {"the_signature_covers_both_kinds_of_data", t_the_signature_covers_both_kinds_of_data},
            {"a_touch_of_another_key_is_refused", t_a_touch_of_another_key_is_refused},
            {"a_stored_key_beside_the_curve_is_refused", t_a_stored_key_beside_the_curve_is_refused},
            {"a_counter_that_stands_still_is_refused", t_a_counter_that_stands_still_is_refused},
            {"a_counter_that_goes_back_is_refused", t_a_counter_that_goes_back_is_refused},
            {"a_counter_that_goes_up_is_fine", t_a_counter_that_goes_up_is_fine},
            {"two_zero_counters_are_fine", t_two_zero_counters_are_fine},
            {"device_data_that_cannot_be_read_is_refused", t_device_data_that_cannot_be_read_is_refused},
            {"a_touch_may_have_256_bytes_of_device_data", t_a_touch_may_have_256_bytes_of_device_data})
