#ifndef LIB_DS_SCOREBOOK_TESTS_SCOREBOOK_KIT_H
#define LIB_DS_SCOREBOOK_TESTS_SCOREBOOK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/scorebook/scorebook.h"

enum { SCOREBOOK_KIT_CELLS = 4, SCOREBOOK_KIT_JOB = 4, SCOREBOOK_KIT_CLASS = 1 };

void scorebook_kit_begin(uint32_t capacity);
int64_t scorebook_kit_day(int64_t day);
scorebook_key scorebook_kit_key(uint32_t model);
scorebook_fact scorebook_kit_fact(scorebook_happened what, uint32_t model, uint64_t item, int64_t day);
scorebook_rc scorebook_kit_note(const scorebook_fact *fact);
scorebook_rc scorebook_kit_tell(scorebook_happened what, uint32_t model, uint64_t item, int64_t day);
void scorebook_kit_tell_all(scorebook_happened what, uint32_t model, uint64_t last, int64_t day);
void scorebook_kit_fill(uint32_t model, uint64_t count, uint64_t hits);
const scorebook_cell *scorebook_kit_cell(uint32_t model);
const scorebook_cell *scorebook_kit_at(uint32_t place);
scorebook_share scorebook_kit_look(uint32_t model, scorebook_measure measure, int64_t day);
scorebook_difference scorebook_kit_compare(uint32_t left, uint32_t right, scorebook_measure measure, int64_t day);
scorebook_price scorebook_kit_expect(const scorebook_key *key);
void scorebook_kit_keep(void);
bool scorebook_kit_same(void);
bool scorebook_kit_outside_untouched(void);

#endif
