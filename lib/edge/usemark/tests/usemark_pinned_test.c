#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/usemark/tests/usemark_kit.h"
#include "lib/fmt/hmac/hmac.h"

enum { SUM_BYTES = 32, FIRST_KEY_BYTES = 20, FIRST_KEY_BYTE = 0x0b };

static const uint8_t first_sum[SUM_BYTES] = {0xb0, 0x34, 0x4c, 0x61, 0xd8, 0xdb, 0x38, 0x53, 0x5c, 0xa8, 0xaf,
                                             0xce, 0xaf, 0x0b, 0xf1, 0x2b, 0x88, 0x1d, 0xc2, 0x00, 0xc9, 0x83,
                                             0x3d, 0xa7, 0x26, 0xe9, 0x37, 0x6c, 0x2e, 0x32, 0xcf, 0xf7};
static const uint8_t second_sum[SUM_BYTES] = {0x5b, 0xdc, 0xc1, 0x46, 0xbf, 0x60, 0x75, 0x4e, 0x6a, 0x04, 0x24,
                                              0x26, 0x08, 0x95, 0x75, 0xc7, 0x5a, 0x00, 0x3f, 0x08, 0x9d, 0x27,
                                              0x39, 0x83, 0x9d, 0xec, 0x58, 0xb9, 0x64, 0xec, 0x38, 0x43};

static const uint8_t pinned_mark[USEMARK_MARK_BYTES] = {0x83, 0x87, 0xec, 0xe5, 0x7f, 0x43, 0xbc, 0x58};
static const char pinned_use[] = "01010301040302014b5100008387ece57f43bc58f4f3f2f11e15d9362445ce165dab26616e4ad2ff";
static const char pinned_taps[] = "01020002040302014b5100000000000000000000f4f3f2f19f5f4a7c808aa20f056b1c90fe786938";

static void t_standard(ctest_t *test) {
    static const char first_message[] = "Hi There";
    static const char second_message[] = "what do ya want for nothing?";
    static const char second_key[] = "Jefe";
    uint8_t first_key[FIRST_KEY_BYTES];
    uint8_t sum[SUM_BYTES];
    memset(first_key, FIRST_KEY_BYTE, sizeof first_key);
    CHECK(test, hmac_sha256((hmac_bytes_t){first_key, sizeof first_key},
                            (hmac_bytes_t){(const uint8_t *)first_message, sizeof first_message - 1u}, sum));
    CHECK(test, memcmp(sum, first_sum, sizeof sum) == 0);
    CHECK(test, hmac_sha256((hmac_bytes_t){(const uint8_t *)second_key, sizeof second_key - 1u},
                            (hmac_bytes_t){(const uint8_t *)second_message, sizeof second_message - 1u}, sum));
    CHECK(test, memcmp(sum, second_sum, sizeof sum) == 0);
}

static usemark_wish pinned_wish(void) {
    return (usemark_wish){.person = 0x0A0B0C0D, .application = 0x01020304, .day = 20811, .build = 0xF1F2F3F4,
                          .person_class = USEMARK_STAFF, .role = 3, .sort = USEMARK_USE, .word = USEMARK_ON};
}

static void t_use(ctest_t *test) {
    usemark_wish wish = pinned_wish();
    usemark_kit_paper paper;
    usemark_fields fields;
    CHECK(test, usemark_kit_made(usemark_kit_key, &wish, &paper));
    CHECK(test, memcmp(paper.text, pinned_use, sizeof paper.text) == 0);
    CHECK(test, usemark_open(usemark_kit_key, core_str_from_cstr(pinned_use), &fields) == USEMARK_OK);
    CHECK(test, memcmp(fields.mark, pinned_mark, sizeof pinned_mark) == 0);
}

static void t_taps(ctest_t *test) {
    usemark_wish wish = pinned_wish();
    usemark_kit_paper paper;
    usemark_fields fields;
    wish.person_class = USEMARK_GUEST;
    wish.role = 0;
    wish.sort = USEMARK_TAPS;
    CHECK(test, usemark_kit_made(usemark_kit_key, &wish, &paper));
    CHECK(test, memcmp(paper.text, pinned_taps, sizeof paper.text) == 0);
    CHECK(test, usemark_open(usemark_kit_key, core_str_from_cstr(pinned_taps), &fields) == USEMARK_OK);
}

static void t_numbers(ctest_t *test) {
    CHECK(test, USEMARK_OFF == 0 && USEMARK_ASK == 1 && USEMARK_ON == 2);
    CHECK(test, USEMARK_STAFF == 1 && USEMARK_GUEST == 2);
    CHECK(test, USEMARK_USE == 1 && USEMARK_TAPS == 2);
}

CTEST_SUITE("usemark_pinned", {"the_linked_sum_gives_the_vectors_of_rfc_4231", t_standard},
            {"a_fixed_key_gives_a_fixed_mark_and_ticket", t_use}, {"a_fixed_key_gives_a_fixed_ticket_for_taps", t_taps},
            {"the_numbers_of_words_classes_and_sorts_are_fixed", t_numbers})
