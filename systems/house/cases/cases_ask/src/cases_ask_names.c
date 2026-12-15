#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { ID_BYTES = CASES_SERIES_BYTES / CASES_SERIES, NIBBLE_BITS = 4, LOW_NIBBLE = 15 };

static const char hex_digits[] = "0123456789abcdef";
static const char *const role_words[] = {"none", "subject", "victim", "witness", "reporter", "staff"};
static const char *const outcome_words[] = {"withdrawn", "talked to", "warned", "banned", "reported"};

void cases_ask_put_role(rows *builder, uint8_t role) {
    rows_literal(builder, role_words[role <= CASES_ROLE_STAFF ? role : 0u]);
}

static void put_id(rows *builder, const uint8_t *shift) {
    char shown[2 * ID_BYTES];
    for (uint32_t place = 0; place < ID_BYTES; place++) {
        shown[2u * place] = hex_digits[shift[place] >> NIBBLE_BITS];
        shown[2u * place + 1u] = hex_digits[shift[place] & LOW_NIBBLE];
    }
    rows_text(builder, CASES_ASK_KEY_TEXT, (core_str_t){shown, sizeof shown});
}

void cases_ask_put_series(rows *builder, const cases_file_outcome *outcome) {
    uint32_t count = outcome->series_count <= CASES_SERIES ? outcome->series_count : CASES_SERIES;
    if (outcome->ban_scope != CASES_BAN_SERIES) {
        rows_literal(builder, "every event");
        return;
    }
    rows_literal(builder, "the series ");
    for (uint32_t index = 0; index < count; index++) {
        if (index > 0u) rows_literal(builder, ", ");
        put_id(builder, outcome->series + (size_t)index * ID_BYTES);
    }
}

void cases_ask_put_outcome(rows *builder, const cases_file_outcome *outcome) {
    rows_literal(builder, outcome_words[outcome->outcome <= CASES_OUTCOME_REPORTED ? outcome->outcome : 0u]);
    if (!cases_file_ban_holds(outcome)) return;
    rows_literal(builder, " from the night of ");
    cases_words_put_day(builder, outcome->ban_from);
    rows_literal(builder, " to the night of ");
    cases_words_put_day(builder, outcome->ban_to);
    rows_literal(builder, ", both included, ");
    cases_ask_put_series(builder, outcome);
}

void cases_ask_put_case(rows *builder, const cases_keep_case *found, bool owner) {
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, found->case_id);
    if (!owner) return;
    rows_literal(builder, " (");
    cases_words_put_number(builder, found->number);
    rows_literal(builder, ")");
}
