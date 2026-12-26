#include "lib/edge/passkeycheck/tests/passkeycheck_expect.h"

void passkeycheck_expect_touch(ctest_t *test, const passkeycheck_wish *wish, passkeycheck_code wanted) {
    const passkeycheck_used *used = &passkeycheck_kit_now.used;
    passkeycheck_kit_build(wish);
    passkeycheck_kit_sign();
    CHECK_EQ_I64(test, passkeycheck_kit_touch(), wanted);
    CHECK_EQ_U64(test, used->counter, wanted == PASSKEYCHECK_OK ? wish->counter : 0);
    CHECK_EQ_U64(test, used->flags, wanted == PASSKEYCHECK_OK ? wish->flags : 0);
}

void passkeycheck_expect_new(ctest_t *test, const passkeycheck_wish *wish, passkeycheck_code wanted) {
    const passkeycheck_kit *kit = &passkeycheck_kit_now;
    bool good = wanted == PASSKEYCHECK_OK;
    static const es256_key_t no_key;
    passkeycheck_kit_build(wish);
    CHECK_EQ_I64(test, passkeycheck_kit_new(), wanted);
    CHECK_EQ_U64(test, kit->made.counter, good ? wish->counter : 0);
    CHECK_EQ_U64(test, kit->made.flags, good ? wish->flags : 0);
    CHECK_EQ_U64(test, kit->made.id_size, good ? wish->id_size : 0);
    CHECK(test, kit->made.key_id == (good ? kit->device + PASSKEYCHECK_KIT_ID_AT : NULL));
    CHECK_EQ_MEM(test, &kit->made.key, sizeof no_key, good ? &kit->stored.key : &no_key, sizeof no_key);
}
