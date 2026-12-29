#ifndef LIB_FMT_BRIEFFORM_TESTS_BRIEFFORM_KIT_H
#define LIB_FMT_BRIEFFORM_TESTS_BRIEFFORM_KIT_H

#include "lib/fmt/briefform/briefform.h"

enum { BRIEFFORM_KIT_STEP = 4812, BRIEFFORM_KIT_LONG = 70000 };

void briefform_kit_sample(briefform_parts *into, crewrole_job job);
__attribute__((warn_unused_result)) core_str_t briefform_kit_kept(crewrole_job job);
__attribute__((warn_unused_result)) uint32_t briefform_kit_count(core_str_t text, const char *piece);
__attribute__((warn_unused_result)) briefform_text briefform_kit_own(const char *words);
__attribute__((warn_unused_result)) briefform_text briefform_kit_outside(const char *words);
__attribute__((warn_unused_result)) briefform_text briefform_kit_long(size_t bytes);

#endif
