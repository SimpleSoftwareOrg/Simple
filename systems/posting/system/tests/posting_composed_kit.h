#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_COMPOSED_KIT_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_COMPOSED_KIT_H

#include "systems/posting/shared/posting_pictures/tests/posting_pictures_kit.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

void composed_kit_draft(ctest_t *test, uint8_t channel);
void composed_kit_draft_for(ctest_t *test, uint8_t channel, int64_t day_utc);
__attribute__((warn_unused_result)) evstep_rc composed_kit_picture(const char *address);
__attribute__((warn_unused_result)) pictures_kit_list *composed_kit_last(void);
void composed_kit_schedule(ctest_t *test, int64_t due_utc);

#endif
