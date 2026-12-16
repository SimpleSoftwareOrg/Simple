#ifndef SYSTEMS_HOUSE_CASES_CASES_EXPORT_TESTS_CASES_EXPORT_PAPER_KIT_H
#define SYSTEMS_HOUSE_CASES_CASES_EXPORT_TESTS_CASES_EXPORT_PAPER_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_file/tests/cases_file_kit.h"
#include "systems/house/cases/cases_keep/tests/cases_keep_kit.h"
#include "systems/house/cases/cases_media/tests/cases_media_kit.h"
#include "systems/house/cases/cases_export/cases_export_paper.h"

enum { PAPER_KIT_CASE = 3, PAPER_KIT_OTHER = 4, PAPER_KIT_EDITOR = 12 };

typedef struct paper_kit {
    cases_keep_state keep;
    cases_file_state file;
    cases_media_state media;
} paper_kit;

extern paper_kit paper_kit_books;

void paper_kit_reset(const char *title, const char *description);
void paper_kit_sample(void);
uint8_t paper_kit_make_within(uint32_t case_id, uint32_t capacity);
const char *paper_kit_make(void);
bool paper_kit_has(const char *part);

#endif
