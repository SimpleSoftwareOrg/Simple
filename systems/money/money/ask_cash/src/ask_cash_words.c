#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/ask_cash/src/ask_cash_glue.h"

typedef struct ask_cash_words {
    const char *name;
    const char *refusal;
} ask_cash_words;

static bool ask_cash_is(core_str_t word, const char *wanted) {
    return core_str_eq(word, core_str_from_cstr(wanted));
}

static bool ask_cash_direction_of(core_str_t word, uint8_t *value) {
    if (ask_cash_is(word, "in")) *value = LEDGER_SHARED_IN;
    else if (ask_cash_is(word, "out")) *value = LEDGER_SHARED_OUT;
    else return false;
    return true;
}

static bool ask_cash_till_of(core_str_t word, uint8_t *value) {
    if (ask_cash_is(word, "door")) *value = LEDGER_SHARED_TILL_DOOR;
    else if (ask_cash_is(word, "bar")) *value = LEDGER_SHARED_TILL_BAR;
    else return false;
    return true;
}

static const ask_cash_words ask_cash_direction_words = {
    .name = "direction", .refusal = "direction: give in or out."};

static const ask_cash_words ask_cash_kind_words = {
    .name = "kind", .refusal = "kind: give one of income, expense, refund, transfer, correction, opening."};

static const ask_cash_words ask_cash_category_words = {
    .name = "category",
    .refusal = "category: give one of operations, supplies, materials, delivery_handling, supplier_delivery, "
               "transport_waste, staff_advance, owner_transfer, pass_through, count_reconciliation."};

static const ask_cash_words ask_cash_till_words = {
    .name = "till", .refusal = "till: give door or bar."};

static args_rc ask_cash_word(const ask_cash_run *run, const ask_cash_words *words, core_str_t *word) {
    args_field field = {.name = words->name, .missing = NULL, .wrong = words->refusal, .bad = NULL, .low = 0,
                        .high = 0};
    return args_string(run->reader, &field, word);
}

static args_rc ask_cash_known(const ask_cash_run *run, const ask_cash_words *words, bool known) {
    if (known) return ARGS_GIVEN;
    args_fail(run->reader, words->refusal);
    return ARGS_FAILED;
}

args_rc ask_cash_direction(const ask_cash_run *run, uint8_t *direction) {
    core_str_t word = {NULL, 0};
    args_rc got = ask_cash_word(run, &ask_cash_direction_words, &word);
    return got == ARGS_GIVEN ? ask_cash_known(run, &ask_cash_direction_words, ask_cash_direction_of(word, direction)) : got;
}

args_rc ask_cash_kind(const ask_cash_run *run, uint8_t *kind) {
    core_str_t word = {NULL, 0};
    args_rc got = ask_cash_word(run, &ask_cash_kind_words, &word);
    return got == ARGS_GIVEN ? ask_cash_known(run, &ask_cash_kind_words, money_ledger_shared_kind_from_name(word, kind)) : got;
}

args_rc ask_cash_category(const ask_cash_run *run, uint8_t *category) {
    core_str_t word = {NULL, 0};
    args_rc got = ask_cash_word(run, &ask_cash_category_words, &word);
    return got == ARGS_GIVEN ? ask_cash_known(run, &ask_cash_category_words, money_ledger_shared_category_from_name(word, category)) : got;
}

args_rc ask_cash_till_word(const ask_cash_run *run, uint8_t *till) {
    core_str_t word = {NULL, 0};
    args_rc got = ask_cash_word(run, &ask_cash_till_words, &word);
    return got == ARGS_GIVEN ? ask_cash_known(run, &ask_cash_till_words, ask_cash_till_of(word, till)) : got;
}
