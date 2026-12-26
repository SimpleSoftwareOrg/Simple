#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"

static char amount_test_big[8192];

static void t_amount_positive_forms(ctest_t *test) {
    static const char *const hits[] = {
        "20 \xe2\x82\xac",
        "\xe2\x82\xac\x32\x30",
        "20 EUR",
        "20 \xd0\xb5\xd0\xb2\xd1\x80\xd0\xbe",
        "20 \xd0\x95\xd0\x92\xd0\xa0\xd0\x9e",
        "20 \xd0\xbb\xd0\xb2",
        "20 \xd0\x9b\xd0\x92",
        "20 \xd0\xbb\xd0\xb2.",
        "20 leva",
        "20\nEUR",
        "20-50 \xd0\xbb\xd0\xb2",
        "BGN 20",
        "20 \xd0\x95\xd0\xb2\xd1\x80\xd0\xbe",
        "20\n\xd0\xbb\xd0\xb2",
        "20EUR",
        "EUR20",
        "20 leva!",
        "20\xd0\xbb\xd0\xb2",
        "20\xc2\xa0\xe2\x82\xac",
        "\xe2\x82\xac\xc2\xa0" "20",
        "20\xc2\xa0" "EUR",
        "20\xc2\xa0\xd0\xbb\xd0\xb2",
    };
    for (size_t idx = 0u; idx < sizeof hits / sizeof hits[0]; idx++) {
        CHECK(test, posting_columns_names_amount(core_str_from_cstr(hits[idx])));
    }
}

static const char *const amount_misses[] = {
    "The 2027 European tour",
    "Europe 2027",
    "20 \xd0\xbb\xd0\xb5\xd0\xb2\xd1\x81\xd0\xba\xd0\xb8",
    "Eurodance 90",
    "20 people",
    "\xd0\xbb\xd0\xb2",
    "20 \xd0\xb5\xd0\xb2\xd1\x80\xd0\xbe\xd0\xbf\xd0\xb0",
    "20 \xd0\xbb\xd0\xb2\xd0\xb0",
    "20 eurx",
    "20 levax",
    "20  EUR",
    "20\n\nEUR",
    "20\n EUR",
    "20\tEUR",
    "20 \xd0\xbb\xd0\xb5\xd0\xb2",
    "Chapeur 20",
    "neuro 5",
    "20 xeuro",
    "20 \xd0\xb0\xd0\xbb\xd0\xb2",
    "20 \xd0\x90\xd0\xbb\xd0\xb2",
    "20 \xd0\xbb\xd0\xb2\xd0\x90",
    "20 \xd1\x91\xd0\xb5\xd0\xb2\xd1\x80\xd0\xbe",
    "20 \xd0\x81\xd0\xb5\xd0\xb2\xd1\x80\xd0\xbe",
    "20 \xd0\xb5\xd0\xb2\xd1\x80\xd0\xbe\xd1\x91",
    "20 \xd0\xb5\xd0\xb2\xd1\x80\xd0\xbe\xd0\x81",
    "20\xc2\xa0\xc2\xa0\xe2\x82\xac",
    "20\xc2\xa0 \xe2\x82\xac",
    "20\xc2xEUR",
    "",
};

static void t_amount_negative_forms(ctest_t *test) {
    for (size_t idx = 0u; idx < sizeof amount_misses / sizeof amount_misses[0]; idx++) {
        CHECK(test, !posting_columns_names_amount(core_str_from_cstr(amount_misses[idx])));
    }
    CHECK(test, !posting_columns_names_amount((core_str_t){NULL, 0u}));
}

static void t_amount_hostile_inputs(ctest_t *test) {
    memset(amount_test_big, '1', sizeof amount_test_big);
    CHECK(test, !posting_columns_names_amount((core_str_t){amount_test_big, sizeof amount_test_big}));
    memset(amount_test_big, '\n', sizeof amount_test_big);
    amount_test_big[0] = '2';
    amount_test_big[1] = '0';
    memcpy(amount_test_big + sizeof amount_test_big - 3u, "EUR", 3u);
    CHECK(test, !posting_columns_names_amount((core_str_t){amount_test_big, sizeof amount_test_big}));
    for (size_t pos = 0u; pos + 2u <= sizeof amount_test_big; pos += 2u) {
        memcpy(amount_test_big + pos, "\xc2\xa0", 2u);
    }
    CHECK(test, !posting_columns_names_amount((core_str_t){amount_test_big, sizeof amount_test_big}));
    for (size_t pos = 0u; pos + 4u <= sizeof amount_test_big; pos += 4u) {
        memcpy(amount_test_big + pos, "\xd0\xbb\xd0\xb2", 4u);
    }
    CHECK(test, !posting_columns_names_amount((core_str_t){amount_test_big, sizeof amount_test_big}));
    for (size_t pos = 0u; pos + 3u <= sizeof amount_test_big; pos += 3u) {
        memcpy(amount_test_big + pos, "\xe2\x82\xac", 3u);
    }
    CHECK(test, !posting_columns_names_amount((core_str_t){amount_test_big, sizeof amount_test_big}));
}

CTEST_SUITE("posting_columns_amount",
            {"positive_forms", t_amount_positive_forms},
            {"negative_forms", t_amount_negative_forms},
            {"hostile_inputs", t_amount_hostile_inputs})
