#ifndef SYSTEMS_HOUSE_CASES_CASES_FILE_CASES_FILE_ACCESS_H
#define SYSTEMS_HOUSE_CASES_CASES_FILE_CASES_FILE_ACCESS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_file/cases_file.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/shared/house_access/house_access.h"

typedef struct cases_file_rights {
    house_case_facts facts[CASES_FILE_PROFILE_CASES];
    const house_case_facts *pointers[CASES_FILE_PROFILE_CASES];
    house_profile_facts profile;
} cases_file_rights;

typedef struct cases_file_viewer {
    const house_caller *caller;
    const cases_book *book;
    const cases_people *people;
    cases_file_rights *room;
    int32_t today;
} cases_file_viewer;

__attribute__((warn_unused_result)) house_verdict cases_file_profile_verdict(const cases_file_viewer *viewer, const cases_file_profile *found, uint8_t action);
__attribute__((warn_unused_result)) bool cases_file_may_see_profile(const cases_file_viewer *viewer, const cases_file_profile *found);
__attribute__((warn_unused_result)) bool cases_file_may_see_case(const cases_file_viewer *viewer, uint32_t case_id);
__attribute__((warn_unused_result)) uint32_t cases_file_profile_cases(const cases_file_viewer *viewer, uint32_t profile);

#endif
