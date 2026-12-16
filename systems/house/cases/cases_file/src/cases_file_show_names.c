#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/house/cases/cases_file/cases_file_show.h"

enum { ID_BYTES = CASES_SERIES_BYTES / CASES_SERIES, NIBBLE_BITS = 4, LOW_NIBBLE = 15 };

static const char hex_digits[] = "0123456789abcdef";
static const char *const role_words[] = {"none", "subject", "victim", "witness", "reporter", "staff"};
static const char *const outcome_words[] = {"withdrawn", "talked to", "warned", "banned", "reported"};

void cases_file_show_put_role(rows *builder, uint8_t role) {
    rows_literal(builder, role_words[role <= CASES_ROLE_STAFF ? role : 0u]);
}

static void put_id(rows *builder, const uint8_t *shift) {
    char shown[2 * ID_BYTES];
    for (uint32_t place = 0; place < ID_BYTES; place++) {
        shown[2u * place] = hex_digits[shift[place] >> NIBBLE_BITS];
        shown[2u * place + 1u] = hex_digits[shift[place] & LOW_NIBBLE];
    }
    rows_text(builder, CASES_WORDS_KEY_TEXT, (core_str_t){shown, sizeof shown});
}

void cases_file_show_put_series(rows *builder, const cases_file_outcome *outcome) {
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

void cases_file_show_put_outcome(rows *builder, const cases_file_outcome *outcome) {
    rows_literal(builder, outcome_words[outcome->outcome <= CASES_OUTCOME_REPORTED ? outcome->outcome : 0u]);
    if (!cases_file_ban_holds(outcome)) return;
    rows_literal(builder, " from the night of ");
    cases_words_put_day(builder, outcome->ban_from);
    rows_literal(builder, " to the night of ");
    cases_words_put_day(builder, outcome->ban_to);
    rows_literal(builder, ", both included, ");
    cases_file_show_put_series(builder, outcome);
}

void cases_file_show_put_told(rows *builder, core_str_t authority, core_str_t reference) {
    if (authority.len == 0u && reference.len == 0u) return;
    rows_literal(builder, " (");
    cases_words_put_plain(builder, authority);
    if (authority.len > 0u && reference.len > 0u) rows_literal(builder, ", ");
    cases_words_put_plain(builder, reference);
    rows_literal(builder, ")");
}

static void put_told_of(rows *builder, const cases_actions *actions, const cases_file_outcome *outcome) {
    core_str_t text = cases_file_outcome_text(actions, outcome);
    if (text.len == 0u || text.len != (size_t)outcome->authority_bytes + outcome->reference_bytes) return;
    cases_file_show_put_told(builder, (core_str_t){text.ptr, outcome->authority_bytes},
                             (core_str_t){text.ptr + outcome->authority_bytes, outcome->reference_bytes});
}

void cases_file_show_put_part(rows *builder, const cases_actions *actions, const cases_file_link *link, bool told) {
    const cases_file_outcome *outcome = cases_file_outcome_of(actions, link->case_id, link->profile);
    cases_file_show_put_role(builder, link->role);
    if (outcome == NULL) return;
    rows_literal(builder, "; outcome: ");
    cases_file_show_put_outcome(builder, outcome);
    if (told) put_told_of(builder, actions, outcome);
}

void cases_file_show_put_erased(rows *builder, uint32_t erased) {
    if (erased == 0u) return;
    rows_literal(builder, " ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, erased);
    rows_literal(builder, " erased");
}

void cases_file_show_put_alias(rows *builder, const cases_people *people, uint32_t profile) {
    cases_file_person_texts texts;
    const cases_file_profile *found = cases_file_profile_of(people, profile);
    if (found != NULL && cases_file_person_texts_of(people, found, &texts)) {
        cases_words_put_plain(builder, texts.alias);
        return;
    }
    rows_literal(builder, "profile ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, profile);
}
