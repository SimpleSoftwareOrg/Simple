#ifndef LIB_FMT_ISSUETEXT_TESTS_ISSUETEXT_KIT_H
#define LIB_FMT_ISSUETEXT_TESTS_ISSUETEXT_KIT_H

#include "lib/fmt/issuetext/issuetext.h"

__attribute__((warn_unused_result)) const char *fmtissue_kit_told(const char *text);
__attribute__((warn_unused_result)) const char *fmtissue_kit_found(const char *text);
__attribute__((warn_unused_result)) const char *fmtissue_kit_at(fmtissue_place place);
__attribute__((warn_unused_result)) bool fmtissue_kit_many(const char *front, const char *line, uint32_t count, const char *back);
__attribute__((warn_unused_result)) const fmtissue *fmtissue_kit_parts(void);

#endif
