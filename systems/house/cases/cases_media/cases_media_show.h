#ifndef SYSTEMS_HOUSE_CASES_CASES_MEDIA_CASES_MEDIA_SHOW_H
#define SYSTEMS_HOUSE_CASES_CASES_MEDIA_CASES_MEDIA_SHOW_H

#include <stdint.h>

#include "lib/view/rows/rows.h"
#include "systems/house/cases/cases_media/cases_media.h"
#include "systems/house/shared/house_roles/house_roles.h"

enum { CASES_MEDIA_SHOW_FILES = 20 };

__attribute__((warn_unused_result)) uint32_t cases_media_case_files(const cases_media_book *book, uint32_t case_id);
void cases_media_show_files(rows *builder, const cases_media_book *book, const house_roles_book *roles, uint32_t case_id);

#endif
