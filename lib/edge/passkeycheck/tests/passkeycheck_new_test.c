#include "ctest/ctest.h"
#include "lib/edge/passkeycheck/tests/passkeycheck_expect.h"

enum { SEEN = PASSKEYDATA_PRESENT | PASSKEYDATA_VERIFIED, KEY_HEAD = 10, KEY_BYTES = 77 };

static void flags_give(ctest_t *test, uint8_t flags, passkeycheck_code wanted) {
    passkeycheck_wish wish = passkeycheck_kit_good_new;
    wish.flags = flags;
    passkeycheck_expect_new(test, &wish, wanted);
}

static void id_size_gives(ctest_t *test, uint32_t id_size, passkeycheck_code wanted) {
    passkeycheck_wish wish = passkeycheck_kit_good_new;
    wish.id_size = id_size;
    passkeycheck_expect_new(test, &wish, wanted);
}

static void changed_byte_gives(ctest_t *test, size_t place, passkeycheck_code wanted) {
    passkeycheck_kit_build(&passkeycheck_kit_good_new);
    passkeycheck_kit_now.device[place] ^= 1;
    CHECK_EQ_I64(test, passkeycheck_kit_new(), wanted);
    CHECK(test, passkeycheck_kit_now.made.key_id == NULL && passkeycheck_kit_now.made.flags == 0);
}

static void t_a_good_new_passkey_passes(ctest_t *test) {
    passkeycheck_expect_new(test, &passkeycheck_kit_good_new, PASSKEYCHECK_OK);
    flags_give(test, SEEN | PASSKEYDATA_NEW_KEY | PASSKEYDATA_MAY_BACK_UP | PASSKEYDATA_BACKED_UP, PASSKEYCHECK_OK);
}

static void t_a_new_passkey_for_another_address_is_refused(ctest_t *test) {
    changed_byte_gives(test, 0, PASSKEYCHECK_E_ADDRESS);
    changed_byte_gives(test, PASSKEYCHECK_HASH_BYTES - 1, PASSKEYCHECK_E_ADDRESS);
}

static void t_a_new_passkey_without_a_person_present_is_refused(ctest_t *test) {
    flags_give(test, PASSKEYDATA_VERIFIED | PASSKEYDATA_NEW_KEY, PASSKEYCHECK_E_NOT_PRESENT);
}

static void t_a_new_passkey_without_the_person_verified_is_refused(ctest_t *test) {
    flags_give(test, PASSKEYDATA_PRESENT | PASSKEYDATA_NEW_KEY, PASSKEYCHECK_E_NOT_VERIFIED);
}

static void t_a_new_passkey_with_a_backup_that_may_not_be_is_refused(ctest_t *test) {
    flags_give(test, SEEN | PASSKEYDATA_NEW_KEY | PASSKEYDATA_BACKED_UP, PASSKEYCHECK_E_BACKUP);
}

static void t_an_answer_without_a_new_key_is_refused(ctest_t *test) {
    flags_give(test, SEEN, PASSKEYCHECK_E_NO_KEY);
}

static void t_an_id_has_16_to_1023_bytes(ctest_t *test) {
    id_size_gives(test, 0, PASSKEYCHECK_E_ID);
    id_size_gives(test, 15, PASSKEYCHECK_E_ID);
    id_size_gives(test, 16, PASSKEYCHECK_OK);
    id_size_gives(test, 1023, PASSKEYCHECK_OK);
    id_size_gives(test, 1024, PASSKEYCHECK_E_DEVICE);
}

static void t_a_point_beside_the_curve_is_refused(ctest_t *test) {
    const size_t key = PASSKEYCHECK_KIT_ID_AT + passkeycheck_kit_good_new.id_size;
    changed_byte_gives(test, key + KEY_HEAD, PASSKEYCHECK_E_POINT);
    changed_byte_gives(test, key + KEY_BYTES - 1, PASSKEYCHECK_E_POINT);
}

static void t_a_key_of_another_kind_is_refused(ctest_t *test) {
    changed_byte_gives(test, PASSKEYCHECK_KIT_ID_AT + passkeycheck_kit_good_new.id_size + 4, PASSKEYCHECK_E_KEY_FORM);
}

static void t_a_new_passkey_that_cannot_be_read_is_refused(ctest_t *test) {
    passkeycheck_kit_build(&passkeycheck_kit_good_new);
    passkeycheck_kit_now.device_size--;
    CHECK_EQ_I64(test, passkeycheck_kit_new(), PASSKEYCHECK_E_DEVICE);
    CHECK(test, passkeycheck_kit_now.made.key_id == NULL);
}

CTEST_SUITE("passkeycheck_new", {"a_good_new_passkey_passes", t_a_good_new_passkey_passes},
            {"a_new_passkey_for_another_address_is_refused", t_a_new_passkey_for_another_address_is_refused},
            {"a_new_passkey_without_a_person_present_is_refused", t_a_new_passkey_without_a_person_present_is_refused},
            {"a_new_passkey_without_the_person_verified_is_refused",
             t_a_new_passkey_without_the_person_verified_is_refused},
            {"a_new_passkey_with_a_backup_that_may_not_be_is_refused",
             t_a_new_passkey_with_a_backup_that_may_not_be_is_refused},
            {"an_answer_without_a_new_key_is_refused", t_an_answer_without_a_new_key_is_refused},
            {"an_id_has_16_to_1023_bytes", t_an_id_has_16_to_1023_bytes},
            {"a_point_beside_the_curve_is_refused", t_a_point_beside_the_curve_is_refused},
            {"a_key_of_another_kind_is_refused", t_a_key_of_another_kind_is_refused},
            {"a_new_passkey_that_cannot_be_read_is_refused", t_a_new_passkey_that_cannot_be_read_is_refused})
