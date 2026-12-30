#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/explore/catalog/explore_read.h"

typedef struct code_case {
    explore_code code;
    uint8_t first;
    uint8_t last;
    uint8_t room;
} code_case;

static const code_case codes[EXPLORE_CODES] = {
    {EXPLORE_CODE_KIND, 1, 2, 32},      {EXPLORE_CODE_TARGET_WHY, 1, 8, 16}, {EXPLORE_CODE_RULE_FAMILY, 1, 4, 16},
    {EXPLORE_CODE_WAY, 1, 7, 32},       {EXPLORE_CODE_HOW, 1, 5, 16},        {EXPLORE_CODE_CHANGE_WHY, 1, 3, 16},
    {EXPLORE_CODE_PAUSE_WHY, 1, 3, 16}, {EXPLORE_CODE_SOURCE_SYSTEM, 0, 2, 16}, {EXPLORE_CODE_REFUSED_REASON, 1, 15, 32},
    {EXPLORE_CODE_REST_WHY, 1, 3, 16},
};

static void t_a_known_code_is_shown_as_itself(ctest_t *test) {
    for (size_t index = 0; index < EXPLORE_CODES; index++) {
        for (uint32_t value = codes[index].first; value <= codes[index].last; value++) {
            CHECK_EQ_U64(test, explore_code_shown(codes[index].code, (uint8_t)value), value);
        }
    }
}

static void t_an_unknown_code_is_shown_as_other(ctest_t *test) {
    for (size_t index = 0; index < EXPLORE_CODES; index++) {
        for (uint32_t value = codes[index].last + 1u; value <= UINT8_MAX; value++) {
            CHECK_EQ_U64(test, explore_code_shown(codes[index].code, (uint8_t)value), EXPLORE_OTHER);
        }
        CHECK(test, codes[index].last < codes[index].room);
    }
    CHECK_EQ_U64(test, explore_code_shown(EXPLORE_CODE_WAY, 0), EXPLORE_OTHER);
    CHECK_EQ_U64(test, explore_code_shown(EXPLORE_CODES, 1), EXPLORE_OTHER);
}

CTEST_SUITE("explore_codes",
            {"a_known_code_is_shown_as_itself", t_a_known_code_is_shown_as_itself},
            {"an_unknown_code_is_shown_as_other", t_an_unknown_code_is_shown_as_other})
