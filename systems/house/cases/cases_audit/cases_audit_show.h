#ifndef SYSTEMS_HOUSE_CASES_CASES_AUDIT_CASES_AUDIT_SHOW_H
#define SYSTEMS_HOUSE_CASES_CASES_AUDIT_CASES_AUDIT_SHOW_H

#include <stdint.h>

#include "lib/view/args/args.h"
#include "lib/view/rows/rows.h"
#include "systems/house/cases/cases_audit/cases_audit.h"
#include "systems/house/cases/cases_words/cases_words.h"
#include "systems/house/shared/house_access/house_access.h"
#include "systems/house/shared/house_roles/house_roles.h"

typedef struct cases_audit_trail {
    const house_roles_book *roles;
    const cases_audit_book *audit;
    cases_audit_want want;
    uint32_t offset;
    uint32_t shown;
    uint32_t total;
} cases_audit_trail;

void cases_audit_read_trail(args_reader *reader, cases_audit_trail *list);
void cases_audit_count_trail(cases_audit_trail *list);
void cases_audit_fill_trail(rows *builder, const void *subject);

#endif
