#ifndef LIB_FMT_ISSUETEXT_TESTS_ISSUETEXT_KIT_H
#define LIB_FMT_ISSUETEXT_TESTS_ISSUETEXT_KIT_H

#include "lib/fmt/issuetext/issuetext.h"

const char *fmtissue_kit_told(const char *text);
const char *fmtissue_kit_found(const char *text);
const char *fmtissue_kit_at(fmtissue_place place);
bool fmtissue_kit_many(const char *front, const char *line, uint32_t count, const char *back);
const fmtissue *fmtissue_kit_parts(void);

#endif
