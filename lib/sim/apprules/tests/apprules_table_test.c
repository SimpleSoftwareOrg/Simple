#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/apprules/tests/apprules_shop.h"

enum { MEMORY = 1024, OWN = 24, TWO_OWN = 56, SIGN_A = 0xAA, SIGN_B = 0xBB, DIRTY = 0xEE };

static const char SENTENCE[] = "It holds.";
static const char LONG_PART[] = "a123456789012345678901234567890123456789012345678901234567890123";

static _Alignas(APPRULES_ALIGN) unsigned char table_memory[MEMORY];
static apprules table_rules;

static bool begin(const apprules_rule *table, uint32_t count) {
    apprules_config config = {.table = table, .count = count, .memory = table_memory, .memory_bytes = MEMORY};
    return apprules_init(&table_rules, &config);
}

static bool begin_one(apprules_rule rule) {
    static apprules_rule kept;
    kept = rule;
    return begin(&kept, 1);
}

static bool see(uint64_t seq, apprules_shop_kind kind) {
    static const apprules_shop_fact fact = {.order = 1};
    rawfile_record record = apprules_shop_record(seq, kind, &fact);
    record.system = 3;
    return apprules_see(&table_rules, &record);
}

static apprules_answer broken_by_paid(void *memory, const rawfile_record *record) {
    if (memory != NULL) return APPRULES_SAYS_BROKEN;
    return record->head.kind == APPRULES_SHOP_PAID ? APPRULES_SAYS_BROKEN : APPRULES_SAYS_HOLDS;
}

static apprules_answer broken_by_closed(void *memory, const rawfile_record *record) {
    if (memory != NULL) return APPRULES_SAYS_BROKEN;
    return record->head.kind == APPRULES_SHOP_CLOSED ? APPRULES_SAYS_BROKEN : APPRULES_SAYS_HOLDS;
}

static apprules_answer strange_answer(void *memory, const rawfile_record *record) {
    if (memory != NULL || record == NULL) return APPRULES_SAYS_HOLDS;
    return (apprules_answer)(APPRULES_SAYS_BROKEN + 1);
}

static apprules_answer keeps(unsigned char *bytes, bool first, unsigned char sign) {
    apprules_answer answer = (uintptr_t)bytes % APPRULES_ALIGN == 0 ? APPRULES_SAYS_HOLDS : APPRULES_SAYS_BROKEN;
    for (uint32_t place = 0; place < OWN; place++) {
        if (bytes[place] != (first ? 0 : sign)) answer = APPRULES_SAYS_BROKEN;
        bytes[place] = sign;
    }
    return answer;
}

static apprules_answer keeps_a(void *memory, const rawfile_record *record) {
    return keeps(memory, record->head.seq == 1, SIGN_A);
}

static apprules_answer keeps_b(void *memory, const rawfile_record *record) {
    return keeps(memory, record->head.seq == 1, SIGN_B);
}

static apprules_answer kept_b(const void *memory) {
    const unsigned char *bytes = memory;
    for (uint32_t place = 0; place < OWN; place++) {
        if (bytes[place] != SIGN_B) return APPRULES_SAYS_BROKEN;
    }
    return APPRULES_SAYS_HOLDS;
}

static apprules_answer always_holds(const void *memory) {
    return memory == NULL ? APPRULES_SAYS_HOLDS : APPRULES_SAYS_BROKEN;
}

static const apprules_rule TWO_PARTS[] = {
    {.part = "shop.orders", .number = 1, .sentence = SENTENCE, .check = broken_by_closed},
    {.part = "shop.payments", .number = 1, .sentence = SENTENCE, .check = broken_by_paid},
};

static const apprules_rule TWO_KEEPERS[] = {
    {.part = "shop", .number = 1, .sentence = SENTENCE, .check = keeps_a, .memory_bytes = OWN},
    {.part = "shop", .number = 2, .sentence = SENTENCE, .check = keeps_b, .check_end = kept_b, .memory_bytes = OWN},
};

static void check_first(ctest_t *test, const char *part, uint64_t seq) {
    const apprules_row *first = apprules_first(&table_rules);
    CHECK(test, first != NULL);
    if (first == NULL) return;
    CHECK_EQ_STR(test, first->rule->part, part);
    CHECK_EQ_U64(test, first->rule->number, 1);
    CHECK_EQ_U64(test, first->first.seq, seq);
    CHECK_EQ_U64(test, first->first.system, 3);
    CHECK(test, !first->first.at_end);
}

static void t_a_broken_rule_is_named_by_part_and_number(ctest_t *test) {
    CHECK(test, begin(TWO_PARTS, 2));
    CHECK(test, see(41, APPRULES_SHOP_OPENED));
    CHECK(test, apprules_first(&table_rules) == NULL);
    CHECK(test, see(42, APPRULES_SHOP_PAID));
    CHECK(test, see(43, APPRULES_SHOP_CLOSED));
    check_first(test, "shop.payments", 42);
    CHECK_EQ_U64(test, apprules_broken(&table_rules), 2);
    CHECK_EQ_U64(test, apprules_row_at(&table_rules, 0)->first.seq, 43);
    CHECK(test, begin(TWO_PARTS, 2));
    CHECK(test, see(51, APPRULES_SHOP_CLOSED));
    CHECK(test, see(52, APPRULES_SHOP_PAID));
    check_first(test, "shop.orders", 51);
}

static void t_a_rule_cannot_see_the_memory_of_another_one(ctest_t *test) {
    memset(table_memory, DIRTY, sizeof table_memory);
    CHECK(test, begin(TWO_KEEPERS, 2));
    CHECK(test, see(1, APPRULES_SHOP_OPENED));
    CHECK(test, see(2, APPRULES_SHOP_OPENED));
    CHECK(test, apprules_end(&table_rules));
    CHECK_EQ_I64(test, apprules_row_at(&table_rules, 0)->state, APPRULES_HOLDS);
    CHECK_EQ_I64(test, apprules_row_at(&table_rules, 1)->state, APPRULES_HOLDS);
    CHECK_EQ_U64(test, apprules_row_at(&table_rules, 1)->looked, 3);
    CHECK_EQ_U64(test, table_memory[TWO_OWN], DIRTY);
}

static void t_memory_that_is_too_small_is_refused(ctest_t *test) {
    apprules_config config = {.table = TWO_KEEPERS, .count = 2, .memory = table_memory, .memory_bytes = TWO_OWN};
    CHECK(test, apprules_init(&table_rules, &config));
    config.memory_bytes = TWO_OWN - 1;
    CHECK(test, !apprules_init(&table_rules, &config));
    config = (apprules_config){.table = TWO_KEEPERS, .count = 2, .memory = NULL, .memory_bytes = TWO_OWN};
    CHECK(test, !apprules_init(&table_rules, &config));
    config = (apprules_config){.table = TWO_PARTS, .count = 2};
    CHECK(test, apprules_init(&table_rules, &config));
}

static void t_memory_may_begin_anywhere(ctest_t *test) {
    apprules_config config = {.table = TWO_KEEPERS, .count = 2, .memory = table_memory + 8, .memory_bytes = TWO_OWN + 8};
    CHECK(test, apprules_init(&table_rules, &config));
    CHECK(test, see(1, APPRULES_SHOP_OPENED));
    CHECK(test, see(2, APPRULES_SHOP_OPENED));
    CHECK_EQ_U64(test, apprules_row_at(&table_rules, 1)->looked, 2);
    CHECK_EQ_U64(test, apprules_broken(&table_rules), 0);
    config.memory_bytes--;
    CHECK(test, !apprules_init(&table_rules, &config));
}

static void t_a_table_of_64_rules_is_full(ctest_t *test) {
    static apprules_rule many[APPRULES_RULES + 1];
    for (uint32_t index = 0; index <= APPRULES_RULES; index++) {
        many[index] = (apprules_rule){.part = "shop", .number = index + 1, .sentence = SENTENCE, .check = broken_by_paid};
    }
    CHECK(test, begin(many, APPRULES_RULES));
    CHECK(test, see(1, APPRULES_SHOP_PAID));
    CHECK_EQ_U64(test, apprules_count(&table_rules), APPRULES_RULES);
    CHECK_EQ_U64(test, apprules_broken(&table_rules), APPRULES_RULES);
    CHECK_EQ_U64(test, apprules_first(&table_rules)->rule->number, 1);
    CHECK(test, apprules_row_at(&table_rules, APPRULES_RULES) == NULL);
    CHECK(test, !begin(many, APPRULES_RULES + 1));
}

static void t_a_part_and_a_number_stand_once_in_the_table(ctest_t *test) {
    static apprules_rule table[3];
    table[0] = TWO_PARTS[0];
    table[1] = TWO_PARTS[1];
    table[2] = (apprules_rule){.part = "shop.orders", .number = 2, .sentence = SENTENCE};
    CHECK(test, begin(table, 3));
    table[2].number = 1;
    CHECK(test, !begin(table, 3));
}

static void t_a_number_goes_from_1_to_999(ctest_t *test) {
    CHECK(test, !begin_one((apprules_rule){.part = "shop", .number = 0, .sentence = SENTENCE}));
    CHECK(test, begin_one((apprules_rule){.part = "shop", .number = 999, .sentence = SENTENCE}));
    CHECK(test, !begin_one((apprules_rule){.part = "shop", .number = 1000, .sentence = SENTENCE}));
}

static void t_a_part_is_the_name_of_a_design(ctest_t *test) {
    static const char *const good[] = {"shop", "shop.pay_2.last", LONG_PART};
    static const char *const bad[] = {NULL, "", ".shop", "shop.", "shop..pay", "Shop", "shop pay", "2shop", "shop.2", "_shop"};
    static char longer[sizeof LONG_PART + 1];
    longer[0] = 'b';
    memcpy(longer + 1, LONG_PART, sizeof LONG_PART);
    for (uint32_t index = 0; index < sizeof good / sizeof good[0]; index++) {
        CHECK(test, begin_one((apprules_rule){.part = good[index], .number = 1, .sentence = SENTENCE}));
    }
    for (uint32_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, !begin_one((apprules_rule){.part = bad[index], .number = 1, .sentence = SENTENCE}));
    }
    CHECK(test, !begin_one((apprules_rule){.part = longer, .number = 1, .sentence = SENTENCE}));
}

static void t_a_sentence_fits_into_one_field_of_the_list(ctest_t *test) {
    static const char *const bad[] = {NULL, "", " It holds.", "It holds. ", "It\tholds.", "It holds.\n", "It\x7Fholds."};
    CHECK(test, begin_one((apprules_rule){.part = "shop", .number = 1, .sentence = "Caf\xC3\xA9 is open."}));
    for (uint32_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, !begin_one((apprules_rule){.part = "shop", .number = 1, .sentence = bad[index]}));
    }
}

static void t_a_rule_without_a_check_has_nothing_else(ctest_t *test) {
    CHECK(test, !begin_one((apprules_rule){.part = "shop", .number = 1, .sentence = SENTENCE, .memory_bytes = 1}));
    CHECK(test, !begin_one((apprules_rule){.part = "shop", .number = 1, .sentence = SENTENCE, .check_end = always_holds}));
}

static void t_only_events_are_shown_to_the_rules(ctest_t *test) {
    static const apprules_shop_fact fact = {.order = 1};
    static const rawfile_type others[] = {RAWFILE_OPEN, RAWFILE_COMMIT, RAWFILE_IMPORT};
    rawfile_record record = apprules_shop_record(7, APPRULES_SHOP_PAID, &fact);
    CHECK(test, begin(TWO_PARTS, 2));
    for (uint32_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        record.type = others[index];
        CHECK(test, !apprules_see(&table_rules, &record));
    }
    record.type = RAWFILE_RECEIVED;
    record.system = 3;
    record.payload = NULL;
    CHECK(test, !apprules_see(&table_rules, &record));
    CHECK_EQ_I64(test, apprules_row_at(&table_rules, 1)->state, APPRULES_NEVER_LOOKED);
    record.head.len = 0;
    CHECK(test, apprules_see(&table_rules, &record));
    check_first(test, "shop.payments", 7);
}

static void t_an_answer_that_does_not_exist_counts_as_broken(ctest_t *test) {
    CHECK(test, begin_one((apprules_rule){.part = "shop", .number = 1, .sentence = SENTENCE, .check = strange_answer}));
    CHECK(test, see(9, APPRULES_SHOP_PAID));
    CHECK_EQ_U64(test, apprules_broken(&table_rules), 1);
}

static void t_a_refused_table_judges_nothing(ctest_t *test) {
    CHECK(test, begin(NULL, 0));
    CHECK(test, see(1, APPRULES_SHOP_PAID));
    CHECK(test, begin(TWO_PARTS, 2));
    CHECK(test, !begin(NULL, 1));
    CHECK(test, !see(1, APPRULES_SHOP_PAID));
    CHECK(test, !apprules_end(&table_rules));
    CHECK_EQ_U64(test, apprules_count(&table_rules), 0);
    CHECK(test, apprules_first(&table_rules) == NULL);
    CHECK(test, !apprules_init(&table_rules, NULL));
    CHECK(test, !apprules_init(NULL, NULL));
}

CTEST_SUITE("apprules_table",
            {"a_broken_rule_is_named_by_part_and_number", t_a_broken_rule_is_named_by_part_and_number},
            {"a_rule_cannot_see_the_memory_of_another_one", t_a_rule_cannot_see_the_memory_of_another_one},
            {"memory_that_is_too_small_is_refused", t_memory_that_is_too_small_is_refused},
            {"memory_may_begin_anywhere", t_memory_may_begin_anywhere},
            {"a_table_of_64_rules_is_full", t_a_table_of_64_rules_is_full},
            {"a_part_and_a_number_stand_once_in_the_table", t_a_part_and_a_number_stand_once_in_the_table},
            {"a_number_goes_from_1_to_999", t_a_number_goes_from_1_to_999},
            {"a_part_is_the_name_of_a_design", t_a_part_is_the_name_of_a_design},
            {"a_sentence_fits_into_one_field_of_the_list", t_a_sentence_fits_into_one_field_of_the_list},
            {"a_rule_without_a_check_has_nothing_else", t_a_rule_without_a_check_has_nothing_else},
            {"only_events_are_shown_to_the_rules", t_only_events_are_shown_to_the_rules},
            {"an_answer_that_does_not_exist_counts_as_broken", t_an_answer_that_does_not_exist_counts_as_broken},
            {"a_refused_table_judges_nothing", t_a_refused_table_judges_nothing})
