#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_rules/text_rules.h"

static void text_rules_test_quote_plain_and_unseen(ctest_t *test) {
    static const char raw[] = "f\xE2\x80\x8Br\xC2\xAD" "ee\xE2\x80\x8D drinks";
    char buf[64];
    size_t len = text_rules_quote((text_rules_span){(const uint8_t *)raw, sizeof raw - 1u},
                                  (text_rules_place){0, sizeof raw - 1u}, buf, sizeof buf);
    CHECK_EQ_U64(test, len, 11u);
    CHECK_EQ_STR(test, buf, "free drinks");
}

static void text_rules_test_quote_emoji_whole(ctest_t *test) {
    static const char raw[] = "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7 vip";
    char buf[64];
    size_t len = text_rules_quote((text_rules_span){(const uint8_t *)raw, sizeof raw - 1u},
                                  (text_rules_place){0, sizeof raw - 1u}, buf, sizeof buf);
    CHECK_EQ_U64(test, len, sizeof raw - 1u);
    CHECK_EQ_STR(test, buf, raw);
}

static void text_rules_test_quote_60_and_61(ctest_t *test) {
    char sixty[61];
    char sixty_one[62];
    char buf[128];
    char want[61];
    memset(sixty, 'a', 60u);
    sixty[60] = '\0';
    memset(sixty_one, 'a', 61u);
    sixty_one[61] = '\0';
    memset(want, 'a', 57u);
    memcpy(want + 57u, "...", 4u);
    CHECK_EQ_U64(test, text_rules_quote((text_rules_span){(const uint8_t *)sixty, 60u},
                                        (text_rules_place){0, 60u}, buf, sizeof buf), 60u);
    CHECK_EQ_STR(test, buf, sixty);
    CHECK_EQ_U64(test, text_rules_quote((text_rules_span){(const uint8_t *)sixty_one, 61u},
                                        (text_rules_place){0, 61u}, buf, sizeof buf), 60u);
    CHECK_EQ_STR(test, buf, want);
}

static void text_rules_test_quote_cyrillic_cut_and_small_buf(ctest_t *test) {
    static const char cyr[] = "\xD0\xB0\xD0\xB1\xD0\xB2\xD0\xB3\xD0\xB4";
    char buf[8];
    CHECK_EQ_U64(test, text_rules_quote((text_rules_span){(const uint8_t *)cyr, sizeof cyr - 1u},
                                        (text_rules_place){0, sizeof cyr - 1u}, buf, sizeof buf), 7u);
    CHECK_EQ_STR(test, buf, "\xD0\xB0\xD0\xB1...");
    CHECK_EQ_U64(test, text_rules_quote((text_rules_span){(const uint8_t *)cyr, sizeof cyr - 1u},
                                        (text_rules_place){0, sizeof cyr - 1u}, buf, 4u), 3u);
    CHECK_EQ_STR(test, buf, "...");
    CHECK_EQ_U64(test, text_rules_quote((text_rules_span){(const uint8_t *)cyr, sizeof cyr - 1u},
                                        (text_rules_place){0, sizeof cyr - 1u}, buf, 1u), 0u);
    CHECK_EQ_STR(test, buf, "");
    CHECK_EQ_U64(test, text_rules_quote((text_rules_span){(const uint8_t *)cyr, sizeof cyr - 1u},
                                        (text_rules_place){0, sizeof cyr - 1u}, NULL, 10u), 0u);
    CHECK_EQ_U64(test, text_rules_quote((text_rules_span){(const uint8_t *)cyr, sizeof cyr - 1u},
                                        (text_rules_place){99u, 5u}, buf, sizeof buf), 0u);
}

CTEST_SUITE("text_rules_quote",
            {"plain_and_unseen", text_rules_test_quote_plain_and_unseen},
            {"emoji_whole", text_rules_test_quote_emoji_whole},
            {"limit_60_and_61", text_rules_test_quote_60_and_61},
            {"cyrillic_cut_and_small_buf", text_rules_test_quote_cyrillic_cut_and_small_buf})
