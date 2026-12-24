#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/post_step/tests/post_step_rules.h"

static const uint8_t STEP_VALUES[POST_STEP_ASKED] = {4, 3, 6, 8, 4, 3, 3, 2, 2, 6, 3, 3};
static const uint32_t STEP_CAN_OCCUR = 247968u;

static const char *step_broken_by(const post_step_row *row, const uint8_t value[POST_STEP_FACTS]) {
    size_t count = 0;
    const post_step_rule *rules = post_step_promises(&count);
    if (row == NULL) return "every combination meets a row";
    for (size_t index = 0; index < count; index++) {
        if ((rules[index].kinds & (1u << row->kind)) != 0 && post_step_fits(rules[index].when, value)) return rules[index].name;
    }
    return "";
}

static bool step_can_occur(const uint8_t value[POST_STEP_FACTS]) {
    size_t count = 0;
    const post_step_rule *never = post_step_never(&count);
    for (size_t index = 0; index < count; index++) {
        if (post_step_fits(never[index].when, value)) return false;
    }
    return true;
}

static bool step_next(post_step_facts *facts) {
    for (size_t fact = POST_STEP_ASKED; fact-- > 0;) {
        facts->value[fact] = (uint8_t)(facts->value[fact] << 1u);
        if (facts->value[fact] != 0 && facts->value[fact] < (1u << STEP_VALUES[fact])) return true;
        facts->value[fact] = 1u;
    }
    return false;
}

typedef struct step_seen {
    uint32_t possible;
    uint8_t rows[POST_STEP_ROWS];
} step_seen;

static void step_look_at(ctest_t *test, const post_step_facts *facts, step_seen *seen) {
    uint8_t value[POST_STEP_FACTS];
    const post_step_row *row;
    const char *broken;
    post_step_values(facts, value);
    if (!step_can_occur(value)) return;
    seen->possible += 1u;
    row = post_step_of(facts);
    if (row != NULL) seen->rows[row->number] = 1u;
    broken = step_broken_by(row, value);
    if (broken[0] != '\0') CHECK_EQ_STR(test, broken, "");
}

static void t_step_every_combination_meets_its_rules(ctest_t *test) {
    post_step_facts facts;
    step_seen seen = {0};
    memset(facts.value, 1, sizeof facts.value);
    do {
        step_look_at(test, &facts, &seen);
    } while (step_next(&facts));
    CHECK_EQ_U64(test, seen.possible, STEP_CAN_OCCUR);
    for (uint32_t row = 1; row < POST_STEP_ROWS; row++) CHECK_EQ_U64(test, seen.rows[row] != 0 ? row : 0u, row);
}

CTEST_SUITE("post_step", {"every_combination_meets_its_rules", t_step_every_combination_meets_its_rules})
