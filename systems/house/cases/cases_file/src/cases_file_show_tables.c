#include <stdint.h>

#include "systems/house/cases/cases_file/cases_file_show.h"

static uint32_t capped(uint32_t used, uint32_t most) {
    return used < most ? used : most;
}

void cases_file_show_tables(rows *builder, const cases_file_books *books) {
    cases_words_table tables[] = {
        {"Profiles: ", "the profiles", capped(books->people->count, CASES_FILE_PROFILES), CASES_FILE_PROFILES},
        {"Profile roles: ", "the profile roles", capped(books->people->link_count, CASES_FILE_LINKS), CASES_FILE_LINKS},
        {"Links between cases: ", "the links between cases", capped(books->people->pair_count, CASES_FILE_PAIRS), CASES_FILE_PAIRS},
        {"Profile text bytes: ", "the profile texts", capped(books->people->used, CASES_FILE_PEOPLE_POOL), CASES_FILE_PEOPLE_POOL},
        {"Entries: ", "the entries", capped(books->entries->count, CASES_FILE_ENTRIES), CASES_FILE_ENTRIES},
        {"Entry text bytes: ", "the entry texts", capped(books->entries->used, CASES_FILE_ENTRY_POOL), CASES_FILE_ENTRY_POOL},
        {"Actions: ", "the actions", capped(books->actions->action_count, CASES_FILE_ACTIONS), CASES_FILE_ACTIONS},
        {"Outcomes: ", "the outcomes", capped(books->actions->outcome_count, CASES_FILE_OUTCOMES), CASES_FILE_OUTCOMES},
        {"Action and outcome text bytes: ", "the action and outcome texts", capped(books->actions->used, CASES_FILE_ACTION_POOL),
         CASES_FILE_ACTION_POOL},
    };
    for (uint32_t index = 0; index < sizeof tables / sizeof tables[0]; index++) cases_words_put_table(builder, &tables[index]);
}
