#ifndef LIB_FMT_FINDINGFORM_SRC_FINDINGFORM_RULES_H
#define LIB_FMT_FINDINGFORM_SRC_FINDINGFORM_RULES_H

#include "lib/fmt/findingform/findingform.h"

typedef enum findingform_word {
    FINDINGFORM_WORD_BASE = 0,
    FINDINGFORM_WORD_PATCH,
    FINDINGFORM_WORD_VERDICT,
    FINDINGFORM_WORD_MUST,
    FINDINGFORM_WORD_NOTE,
    FINDINGFORM_WORD_END,
    FINDINGFORM_WORDS,
    FINDINGFORM_SINGLES = FINDINGFORM_WORD_MUST
} findingform_word;

extern const char *const findingform_words[FINDINGFORM_WORDS];
extern const char *const findingform_verdicts[FINDINGFORM_REPAIR + 1];

__attribute__((warn_unused_result)) bool findingform_is(core_str_t text, const char *wanted);
__attribute__((warn_unused_result)) bool findingform_split(core_str_t text, core_str_t *head, core_str_t *tail);
__attribute__((warn_unused_result)) bool findingform_take_hex(core_str_t text, uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) bool findingform_take_place(core_str_t text, uint32_t *place);
__attribute__((warn_unused_result)) bool findingform_nonzero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) bool findingform_is_path(core_str_t path);
__attribute__((warn_unused_result)) bool findingform_is_why(core_str_t why);
__attribute__((warn_unused_result)) findingform_reason findingform_finding_fits(const findingform_finding *finding);
__attribute__((warn_unused_result)) bool findingform_contradiction(const findingform *form);

#endif
