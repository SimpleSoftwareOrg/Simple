#ifndef SYSTEMS_HOUSE_CASES_CASES_FILE_CASES_FILE_SHOW_H
#define SYSTEMS_HOUSE_CASES_CASES_FILE_CASES_FILE_SHOW_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"
#include "systems/house/cases/cases_file/cases_file.h"
#include "systems/house/cases/cases_file/cases_file_access.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/cases/cases_words/cases_words.h"
#include "systems/house/shared/house_roles/house_roles.h"

enum { CASES_FILE_SHOW_ROOM = 23600 };

typedef struct cases_file_books {
    const cases_people *people;
    const cases_entries *entries;
    const cases_actions *actions;
} cases_file_books;

typedef struct cases_file_show_bans {
    const cases_book *book;
    const cases_people *people;
    const cases_actions *actions;
    int32_t tonight;
    uint32_t offset;
    uint32_t shown;
    uint32_t total;
} cases_file_show_bans;

typedef struct cases_file_ending_bans {
    uint32_t count;
    int32_t last;
} cases_file_ending_bans;

typedef struct cases_file_show_case {
    const cases_file_viewer *viewer;
    const cases_actions *actions;
    const house_roles_book *roles;
    uint32_t case_id;
} cases_file_show_case;

typedef struct cases_file_show_person {
    const cases_file_viewer *viewer;
    const cases_actions *actions;
    const cases_file_profile *found;
    cases_file_person_texts texts;
} cases_file_show_person;

typedef struct cases_file_show_people {
    const cases_file_viewer *viewer;
    uint32_t offset;
    uint32_t shown;
    uint32_t total;
    uint32_t next;
} cases_file_show_people;

void cases_file_show_put_role(rows *builder, uint8_t role);
void cases_file_show_put_outcome(rows *builder, const cases_file_outcome *outcome);
void cases_file_show_put_told(rows *builder, core_str_t authority, core_str_t reference);
void cases_file_show_put_part(rows *builder, const cases_actions *actions, const cases_file_link *link, bool told);
void cases_file_show_put_erased(rows *builder, uint32_t erased);
void cases_file_show_put_series(rows *builder, const cases_file_outcome *outcome);
void cases_file_show_put_alias(rows *builder, const cases_people *people, uint32_t profile);
__attribute__((warn_unused_result)) bool cases_file_show_series(core_str_t text, uint8_t *series, uint8_t *count);
void cases_file_show_tables(rows *builder, const cases_file_books *books);
void cases_file_show_count_bans(cases_file_show_bans *list);
__attribute__((warn_unused_result)) cases_file_ending_bans cases_file_show_ending_bans(const cases_file_show_bans *list, uint32_t case_id, uint32_t profile);
void cases_file_show_fill_bans(rows *builder, const void *subject);
void cases_file_show_put_case(rows *builder, const cases_file_show_case *shown);
void cases_file_show_fill_person(rows *builder, const void *subject);
void cases_file_show_count_people(cases_file_show_people *list);
void cases_file_show_fill_people(rows *builder, const void *subject);

#endif
