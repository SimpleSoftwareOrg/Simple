#ifndef LIB_VIEW_NOWTEXT_TESTS_NOWTEXT_KIT_H
#define LIB_VIEW_NOWTEXT_TESTS_NOWTEXT_KIT_H

#include "lib/view/nowtext/nowtext.h"

enum { KIT_ROOM = 4001 };

__attribute__((warn_unused_result)) nowtext_question nowtext_kit_question(void);
__attribute__((warn_unused_result)) nowtext_row nowtext_kit_row(uint64_t number, const char *title, const char *project, uint64_t minutes);
void nowtext_kit_fill(nowtext_row *rows, uint32_t count, const nowtext_row *like);
__attribute__((warn_unused_result)) core_str_t nowtext_kit_text(const nowtext_question *question, nowtext_answer *answer);
__attribute__((warn_unused_result)) const char *nowtext_kit_behind(const nowtext_question *question, nowtext_answer *answer);
__attribute__((warn_unused_result)) bool nowtext_kit_is_clean(core_str_t text);

#endif
