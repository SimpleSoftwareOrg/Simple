#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/factory/scan/scan.h"

static const char fake[] = "fake-model-key-0123456789>?";
static scan_key key;

static bool take(const char *file) {
    return scan_key_take((const unsigned char *)file, strlen(file), &key);
}

static bool holds(const char *text) {
    return scan_holds(&key, (const unsigned char *)text, strlen(text));
}

static void t_the_key_file_holds_the_bare_key_or_one_setting_line(ctest_t *test) {
    CHECK(test, take(fake));
    CHECK_EQ_MEM(test, key.bytes, key.len, fake, sizeof fake - 1u);
    CHECK(test, take("OPENCODE_API_KEY=fake-model-key-0123456789>?\n"));
    CHECK_EQ_MEM(test, key.bytes, key.len, fake, sizeof fake - 1u);
}

static void t_a_file_that_is_no_key_is_refused(ctest_t *test) {
    static const char *const bad[] = {"", "\n", "short12", "OPENCODE_API_KEY=\n", "export KEY=fake-model-key",
                                      "fake-model-key-1\nfake-model-key-2", "fake-model-key-1\n\n"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, !take(bad[index]));
        CHECK_EQ_U64(test, key.len, 0u);
    }
    CHECK(test, !scan_key_take(NULL, 8u, &key));
}

static void t_the_key_is_found_plain_reversed_and_as_hex(ctest_t *test) {
    CHECK(test, take(fake));
    CHECK(test, holds("+token = \"fake-model-key-0123456789>?\";\n"));
    CHECK(test, holds("?>9876543210-yek-ledom-ekaf"));
    CHECK(test, holds("x66616b652d6d6f64656c2d6b65792d303132333435363738393e3fx"));
    CHECK(test, holds("66616B652D6D6F64656C2D6B65792D303132333435363738393E3F"));
}

static void t_the_key_is_found_as_base64_at_every_alignment(ctest_t *test) {
    CHECK(test, take(fake));
    CHECK(test, holds("ZmFrZS1tb2RlbC1rZXktMDEyMzQ1Njc4OT4/"));
    CHECK(test, holds("eGZha2UtbW9kZWwta2V5LTAxMjM0NTY3ODk+P3k="));
    CHECK(test, holds("eHlmYWtlLW1vZGVsLWtleS0wMTIzNDU2Nzg5Pj96"));
    CHECK(test, holds("ZmFrZS1tb2RlbC1rZXktMDEyMzQ1Njc4OT4_"));
    CHECK(test, holds("T1BFTkNPREVfQVBJX0tFWT1mYWtlLW1vZGVsLWtleS0wMTIzNDU2Nzg5Pj8K"));
}

static void t_another_text_is_clean(ctest_t *test) {
    CHECK(test, take(fake));
    CHECK(test, !holds(""));
    CHECK(test, !holds("fake-model-key-"));
    CHECK(test, !holds("fake-model-key-\n+x0123456789>?"));
    CHECK(test, !holds("ZmFrZS1tb2RlbC1rZXk="));
}

static char room[128];

static size_t place(size_t spot, const char *piece, size_t len) {
    memset(room, '.', sizeof room);
    memcpy(room + spot, piece, len);
    return spot + len;
}

static void t_sixteen_characters_in_a_row_are_found_anywhere(ctest_t *test) {
    bool exact = take(fake);
    for (size_t from = 0; from + SCAN_STRETCH <= sizeof fake - 1u; from++) {
        for (size_t spot = 0; spot < 2u * SCAN_STRETCH; spot++) {
            size_t end = place(spot, fake + from, SCAN_STRETCH);
            exact = exact && scan_holds(&key, (const unsigned char *)room, end);
            exact = exact && scan_holds(&key, (const unsigned char *)room, sizeof room);
            (void)place(spot, fake + from, SCAN_STRETCH - 1u);
            exact = exact && !scan_holds(&key, (const unsigned char *)room, sizeof room);
        }
    }
    CHECK(test, exact);
}

static void t_a_part_is_found_in_every_form(ctest_t *test) {
    CHECK(test, take(fake));
    CHECK(test, holds("76543210-yek-led"));
    CHECK(test, !holds("6543210-yek-led"));
    CHECK(test, holds("6d6f64656c2d6b65792d303132333435"));
    CHECK(test, holds("6D6F64656C2D6B65792D303132333435"));
    CHECK(test, !holds("6d6f64656c2d6b65792d3031323334"));
    CHECK(test, holds("bW9kZWwta2V5LTAxMjM0NQ=="));
    CHECK(test, holds("eG1vZGVsLWtleS0wMTIzNDU="));
    CHECK(test, holds("eHhtb2RlbC1rZXktMDEyMzQ1"));
}

static void t_a_part_in_base64_needs_no_letter_of_its_neighbours(ctest_t *test) {
    CHECK(test, take("fake-model-key-ABCDEFGHIJ"));
    CHECK(test, holds("bW9kZWwta2V5LUFCQ0RFRg=="));
    CHECK(test, holds("eG1vZGVsLWtleS1BQkNERUY="));
    CHECK(test, holds("eHhtb2RlbC1rZXktQUJDREVG"));
    CHECK(test, !holds("eG1vZGVsLWtleS1BQkNE"));
}

static void t_a_key_under_sixteen_characters_is_found_only_whole(ctest_t *test) {
    CHECK(test, take("fake-key-012345"));
    CHECK(test, holds("x=fake-key-012345"));
    CHECK(test, !holds("x=fake-key-01234"));
    CHECK(test, !holds("ake-key-012345"));
    CHECK(test, take("fake-key-0123456"));
    CHECK(test, holds("x=fake-key-0123456"));
    CHECK(test, !holds("x=fake-key-012345"));
}

static void t_a_wrapped_key_is_found(ctest_t *test) {
    CHECK(test, take(fake));
    CHECK(test, holds("ZmFrZS1t\nb2RlbC1r\nZXktMDEy\nMzQ1Njc4\nOT4/"));
    CHECK(test, holds("Z m F r Z S 1 t b 2 R l b C 1 r Z X k t M D E y"));
    CHECK(test, holds("+ZmFrZS1t\n+b2RlbC1r\n+ZXktMDEy\n+MzQ1Njc4\n+OT4/\n"));
    CHECK(test, holds("-  fake-mo\r\n-  del-key\r\n-  -012345"));
    CHECK(test, holds("  6661 6b65 2d6d\n  6f64 656c 2d6b\n  6579 2d30\t3132"));
    CHECK(test, holds("4321 0-ye k-le dom- eka"));
    CHECK(test, !holds("ZmFrZS1t\nb2RlbC1r\n.ZXktMDEy"));
}

static void t_a_plus_at_the_start_of_a_line_may_be_of_the_key(ctest_t *test) {
    CHECK(test, take("fake+model+key+0123456789"));
    CHECK(test, holds("fake\n+model\n+key\n+012"));
    CHECK(test, holds("+fake\n++model\n++key\n++012"));
}

static void t_a_common_start_is_no_part_of_a_key(ctest_t *test) {
    CHECK(test, take("sk-fake-api03-ZYXWVUTSRQ9876543210"));
    CHECK(test, !holds("sk-fake-api03-..."));
    CHECK(test, !holds("export KEY=sk-fake-api03-xxxxxxxxxxxxxxxxxxxx"));
    CHECK(test, holds("sk-fake-api03-ZY"));
}

CTEST_SUITE("scan", {"the_key_file_holds_the_bare_key_or_one_setting_line", t_the_key_file_holds_the_bare_key_or_one_setting_line},
            {"a_file_that_is_no_key_is_refused", t_a_file_that_is_no_key_is_refused},
            {"the_key_is_found_plain_reversed_and_as_hex", t_the_key_is_found_plain_reversed_and_as_hex},
            {"the_key_is_found_as_base64_at_every_alignment", t_the_key_is_found_as_base64_at_every_alignment},
            {"another_text_is_clean", t_another_text_is_clean},
            {"sixteen_characters_in_a_row_are_found_anywhere", t_sixteen_characters_in_a_row_are_found_anywhere},
            {"a_part_is_found_in_every_form", t_a_part_is_found_in_every_form},
            {"a_part_in_base64_needs_no_letter_of_its_neighbours", t_a_part_in_base64_needs_no_letter_of_its_neighbours},
            {"a_key_under_sixteen_characters_is_found_only_whole", t_a_key_under_sixteen_characters_is_found_only_whole},
            {"a_wrapped_key_is_found", t_a_wrapped_key_is_found},
            {"a_plus_at_the_start_of_a_line_may_be_of_the_key", t_a_plus_at_the_start_of_a_line_may_be_of_the_key},
            {"a_common_start_is_no_part_of_a_key", t_a_common_start_is_no_part_of_a_key})
