#include "ctest/ctest.h"
#include "lib/edge/passkeycheck/tests/passkeycheck_expect.h"

enum { SEEN = PASSKEYDATA_PRESENT | PASSKEYDATA_VERIFIED, SHORT_ID = 15 };

static void t_the_first_wrong_thing_of_a_touch_is_named(ctest_t *test) {
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    passkeycheck_wish wish = passkeycheck_kit_good_touch;
    wish.counter = 0;
    passkeycheck_kit_build(&wish);
    passkeycheck_kit_sign();
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_COUNTER);
    kit->signature[kit->signature_size - 1] ^= 1;
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_SIGNATURE);
    kit->stored.flags = PASSKEYDATA_MAY_BACK_UP;
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_BACKUP_CHANGED);
    kit->device[PASSKEYCHECK_KIT_FLAGS_AT] = SEEN | PASSKEYDATA_BACKED_UP;
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_BACKUP);
    kit->device[PASSKEYCHECK_KIT_FLAGS_AT] = PASSKEYDATA_PRESENT | PASSKEYDATA_BACKED_UP;
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_NOT_VERIFIED);
    kit->device[PASSKEYCHECK_KIT_FLAGS_AT] = PASSKEYDATA_BACKED_UP;
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_NOT_PRESENT);
    kit->question.address = core_str_from_cstr("gate.example");
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_ADDRESS);
    kit->device_size--;
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), PASSKEYCHECK_E_DEVICE);
}

static void t_the_first_wrong_thing_of_the_client_data_is_named(ctest_t *test) {
    passkeycheck_wish wish = passkeycheck_kit_good_touch;
    wish.flags = 0;
    wish.behind = ",\"crossOrigin\":true";
    passkeycheck_expect_touch(test, &wish, PASSKEYCHECK_E_FRAME);
    wish.origin = "https://gate.example";
    passkeycheck_expect_touch(test, &wish, PASSKEYCHECK_E_ORIGIN);
    wish.challenge = "AAEC";
    passkeycheck_expect_touch(test, &wish, PASSKEYCHECK_E_CHALLENGE);
    wish.type = "webauthn.create";
    passkeycheck_expect_touch(test, &wish, PASSKEYCHECK_E_TYPE);
}

static void t_the_first_wrong_thing_of_a_new_key_is_named(ctest_t *test) {
    passkeycheck_wish wish = passkeycheck_kit_good_new;
    wish.id_size = SHORT_ID;
    passkeycheck_kit_build(&wish);
    passkeycheck_kit_now.device[passkeycheck_kit_now.device_size - 1] ^= 1;
    CHECK_EQ_I64(test, passkeycheck_kit_new(), PASSKEYCHECK_E_ID);
    wish.flags = SEEN | PASSKEYDATA_BACKED_UP;
    passkeycheck_expect_new(test, &wish, PASSKEYCHECK_E_BACKUP);
}

static void each_missing_part_is_refused(ctest_t *test, bool touch) {
    static passkeycheck_work work;
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    passkeycheck_question question = kit->question;
    passkeycheck_answer answer = kit->answer;
    for (size_t missing = 0; missing < 5; missing++) {
        passkeycheck_code code;
        kit->question = question;
        kit->answer = answer;
        kit->question.challenge = missing == 0 ? NULL : question.challenge;
        kit->question.address.len = missing == 1 ? 0 : question.address.len;
        kit->question.origin.len = missing == 2 ? 0 : question.origin.len;
        kit->answer.client.ptr = missing == 3 ? NULL : answer.client.ptr;
        kit->answer.device.bytes = missing == 4 ? NULL : answer.device.bytes;
        code = touch ? passkeycheck_touch(&kit->question, &kit->answer, &work, &kit->used)
                     : passkeycheck_new(&kit->question, &kit->answer, &work, &kit->made);
        CHECK_EQ_I64(test, code, PASSKEYCHECK_E_ARG);
    }
    kit->question = question;
    kit->answer = answer;
}

static void t_a_touch_without_all_arguments_is_refused(ctest_t *test) {
    static passkeycheck_work work;
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    passkeycheck_expect_touch(test, &passkeycheck_kit_good_touch, PASSKEYCHECK_OK);
    each_missing_part_is_refused(test, true);
    CHECK_EQ_I64(test, passkeycheck_touch(&kit->question, &kit->answer, &work, &kit->used), PASSKEYCHECK_OK);
    CHECK_EQ_I64(test, passkeycheck_touch(NULL, &kit->answer, &work, &kit->used), PASSKEYCHECK_E_ARG);
    CHECK_EQ_U64(test, kit->used.counter, 0);
    CHECK_EQ_I64(test, passkeycheck_touch(&kit->question, NULL, &work, &kit->used), PASSKEYCHECK_E_ARG);
    CHECK_EQ_I64(test, passkeycheck_touch(&kit->question, &kit->answer, NULL, &kit->used), PASSKEYCHECK_E_ARG);
    CHECK_EQ_I64(test, passkeycheck_touch(&kit->question, &kit->answer, &work, NULL), PASSKEYCHECK_E_ARG);
    kit->answer.signature.bytes = NULL;
    CHECK_EQ_I64(test, passkeycheck_touch(&kit->question, &kit->answer, &work, &kit->used), PASSKEYCHECK_E_ARG);
    kit->answer.signature.bytes = kit->signature;
    kit->question.stored = NULL;
    CHECK_EQ_I64(test, passkeycheck_touch(&kit->question, &kit->answer, &work, &kit->used), PASSKEYCHECK_E_ARG);
}

static void t_a_new_passkey_without_all_arguments_is_refused(ctest_t *test) {
    static passkeycheck_work work;
    passkeycheck_kit *kit = &passkeycheck_kit_now;
    passkeycheck_expect_new(test, &passkeycheck_kit_good_new, PASSKEYCHECK_OK);
    each_missing_part_is_refused(test, false);
    CHECK_EQ_I64(test, passkeycheck_new(&kit->question, &kit->answer, &work, &kit->made), PASSKEYCHECK_OK);
    CHECK_EQ_I64(test, passkeycheck_new(NULL, &kit->answer, &work, &kit->made), PASSKEYCHECK_E_ARG);
    CHECK(test, kit->made.key_id == NULL);
    CHECK_EQ_I64(test, passkeycheck_new(&kit->question, NULL, &work, &kit->made), PASSKEYCHECK_E_ARG);
    CHECK_EQ_I64(test, passkeycheck_new(&kit->question, &kit->answer, NULL, &kit->made), PASSKEYCHECK_E_ARG);
    CHECK_EQ_I64(test, passkeycheck_new(&kit->question, &kit->answer, &work, NULL), PASSKEYCHECK_E_ARG);
}

CTEST_SUITE("passkeycheck_order",
            {"the_first_wrong_thing_of_a_touch_is_named", t_the_first_wrong_thing_of_a_touch_is_named},
            {"the_first_wrong_thing_of_the_client_data_is_named", t_the_first_wrong_thing_of_the_client_data_is_named},
            {"the_first_wrong_thing_of_a_new_key_is_named", t_the_first_wrong_thing_of_a_new_key_is_named},
            {"a_touch_without_all_arguments_is_refused", t_a_touch_without_all_arguments_is_refused},
            {"a_new_passkey_without_all_arguments_is_refused", t_a_new_passkey_without_all_arguments_is_refused})
