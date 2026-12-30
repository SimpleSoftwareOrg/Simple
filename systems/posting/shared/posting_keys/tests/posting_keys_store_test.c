#include "ctest/ctest.h"
#include "systems/posting/shared/posting_keys/posting_keys_store.h"

enum { LIVE = POSTING_KEYS_TELEGRAM_BOT_LIVE - 1, MISSING = 2 };

static uint32_t hear(posting_keys_told *told, uint8_t held, uint32_t version) {
    const uint8_t all_held[POSTING_KEYS_PLACES] = {[LIVE] = held};
    const uint32_t versions[POSTING_KEYS_PLACES] = {[LIVE] = version};
    return posting_keys_hear(told, all_held, versions);
}

static void t_a_key_comes_once_for_each_version(ctest_t *test) {
    posting_keys_told told = {0};
    const uint32_t live = posting_keys_bit(POSTING_KEYS_TELEGRAM_BOT_LIVE);
    CHECK_EQ_U64(test, hear(&told, POSTING_KEYS_THERE, 3u), 0u);
    CHECK_EQ_U64(test, hear(&told, POSTING_KEYS_THERE, 4u), live);
    CHECK_EQ_U64(test, hear(&told, POSTING_KEYS_THERE, 4u), 0u);
    CHECK_EQ_U64(test, hear(&told, MISSING, 0u), 0u);
    CHECK_EQ_U64(test, told.lacking, live);
    CHECK_EQ_U64(test, hear(&told, POSTING_KEYS_NOT_KNOWN, 0u), 0u);
    CHECK_EQ_U64(test, hear(&told, POSTING_KEYS_THERE, 4u), live);
    CHECK_EQ_U64(test, hear(&told, POSTING_KEYS_THERE, 4u), 0u);
    posting_keys_refuse(&told);
    CHECK_EQ_U64(test, hear(&told, POSTING_KEYS_THERE, 4u), live);
}

static void t_a_channel_has_the_key_of_its_own_bot(ctest_t *test) {
    CHECK_EQ_U64(test, posting_keys_of_channel(true, true), POSTING_KEYS_TELEGRAM_BOT_TEST);
    CHECK_EQ_U64(test, posting_keys_of_channel(true, false), POSTING_KEYS_TELEGRAM_BOT_LIVE);
    CHECK_EQ_U64(test, posting_keys_bit(posting_keys_of_channel(false, true)), 0u);
    CHECK_EQ_U64(test, posting_keys_bit(POSTING_KEYS_ROWS + 1u), 0u);
}

CTEST_SUITE("posting_keys_store",
            {"a_key_comes_once_for_each_version", t_a_key_comes_once_for_each_version},
            {"a_channel_has_the_key_of_its_own_bot", t_a_channel_has_the_key_of_its_own_bot})
