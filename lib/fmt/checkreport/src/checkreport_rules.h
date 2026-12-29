#ifndef LIB_FMT_CHECKREPORT_SRC_CHECKREPORT_RULES_H
#define LIB_FMT_CHECKREPORT_SRC_CHECKREPORT_RULES_H

#include "lib/fmt/checkreport/checkreport.h"

typedef enum checkreport_word {
    CHECKREPORT_WORD_CHECK = 0,
    CHECKREPORT_WORD_INPUT,
    CHECKREPORT_WORD_TOOL,
    CHECKREPORT_WORD_EXPECTED,
    CHECKREPORT_WORD_COVERED,
    CHECKREPORT_WORD_FINDS,
    CHECKREPORT_WORD_PROTECTED,
    CHECKREPORT_WORD_FIND,
    CHECKREPORT_WORD_EXAMPLE,
    CHECKREPORT_WORD_RULE,
    CHECKREPORT_WORD_FILE,
    CHECKREPORT_WORD_END,
    CHECKREPORT_WORDS,
    CHECKREPORT_NEEDED = CHECKREPORT_WORD_PROTECTED,
    CHECKREPORT_SINGLES = CHECKREPORT_WORD_FIND
} checkreport_word;

extern const char *const checkreport_words[CHECKREPORT_WORDS];
extern const char *const checkreport_results[CHECKREPORT_EXAMPLE_NOT_RUN + 1];
extern const char *const checkreport_guards[CHECKREPORT_PROTECTED_JUDGE + 1];

__attribute__((warn_unused_result)) bool checkreport_is(core_str_t text, const char *wanted);
__attribute__((warn_unused_result)) bool checkreport_is_word(core_str_t text);
__attribute__((warn_unused_result)) bool checkreport_is_text(core_str_t text);
__attribute__((warn_unused_result)) bool checkreport_is_path(core_str_t text);
__attribute__((warn_unused_result)) bool checkreport_is_input(const uint8_t input[CHECKREPORT_HASH_BYTES]);

__attribute__((warn_unused_result)) checkreport_reason checkreport_find_fits(const checkreport *report, uint32_t place);
__attribute__((warn_unused_result)) checkreport_reason checkreport_example_fits(const checkreport *report, uint32_t place);
__attribute__((warn_unused_result)) checkreport_reason checkreport_rule_fits(const checkreport *report, uint32_t place);
__attribute__((warn_unused_result)) checkreport_reason checkreport_file_fits(const checkreport *report, uint32_t place);

__attribute__((warn_unused_result)) checkreport_word checkreport_contradiction(const checkreport *report);

#endif
