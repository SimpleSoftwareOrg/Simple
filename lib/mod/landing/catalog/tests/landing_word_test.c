#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/mod/landing/catalog/landing_checks.h"

typedef struct form {
    const char *text;
    uint8_t kind;
    uint64_t number;
} form;

static void t_the_forms_of_a_word(ctest_t *test) {
    static const form forms[] = {
        {"item-500", LANDING_WORD_ITEM, 500},
        {"pr-7", LANDING_WORD_PR, 7},
        {"push-3", LANDING_WORD_PUSH, 3},
        {"item-9223372036854775807", LANDING_WORD_ITEM, INT64_MAX},
    };
    for (size_t index = 0; index < sizeof forms / sizeof forms[0]; index++) {
        uint8_t kind = 0;
        uint64_t number = 0;
        CHECK(test, landing_word_read(core_str_from_cstr(forms[index].text), &kind, &number));
        CHECK_EQ_U64(test, kind, forms[index].kind);
        CHECK_EQ_U64(test, number, forms[index].number);
    }
}

static void t_other_words_are_no_word_of_ours(ctest_t *test) {
    static const char *const others[] = {"",        "item",   "item-",   "item-0",    "item-05", "item-5x",
                                         "item-+5", "item 5", "ITEM-5", "anna.example-fix", "pr-",     "push--3",
                                         "xitem-5", "item-9223372036854775808", "item-18446744073709551616"};
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        uint8_t kind = 0;
        uint64_t number = 0;
        CHECK(test, !landing_word_read(core_str_from_cstr(others[index]), &kind, &number));
        CHECK_EQ_U64(test, kind, 0);
        CHECK_EQ_U64(test, number, 0);
    }
}

CTEST_SUITE("landing_word",
            {"the_forms_of_a_word", t_the_forms_of_a_word},
            {"other_words_are_no_word_of_ours", t_other_words_are_no_word_of_ours})
