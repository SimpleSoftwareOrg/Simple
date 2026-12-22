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
    CHECK(test, !holds("fake-model-key-0123456789>"));
    CHECK(test, !holds("fake-model-key-\n+0123456789>?"));
    CHECK(test, !holds("ZmFrZS1tb2RlbC1rZXk="));
}

CTEST_SUITE("scan", {"the_key_file_holds_the_bare_key_or_one_setting_line", t_the_key_file_holds_the_bare_key_or_one_setting_line},
            {"a_file_that_is_no_key_is_refused", t_a_file_that_is_no_key_is_refused},
            {"the_key_is_found_plain_reversed_and_as_hex", t_the_key_is_found_plain_reversed_and_as_hex},
            {"the_key_is_found_as_base64_at_every_alignment", t_the_key_is_found_as_base64_at_every_alignment},
            {"another_text_is_clean", t_another_text_is_clean})
