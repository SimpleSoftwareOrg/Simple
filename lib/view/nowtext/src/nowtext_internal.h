#ifndef LIB_VIEW_NOWTEXT_SRC_NOWTEXT_INTERNAL_H
#define LIB_VIEW_NOWTEXT_SRC_NOWTEXT_INTERNAL_H

#include "lib/view/nowtext/nowtext.h"

void nowtext_put(core_buf_t *into, const char *words);
bool nowtext_put_clean(core_buf_t *into, const char *before, core_str_t text, uint32_t most);
uint64_t nowtext_age_ms(uint64_t now_ms, uint64_t then_ms);
void nowtext_put_minutes(core_buf_t *into, const char *before, uint64_t age_ms);

const nowtext_list *nowtext_list_of(const nowtext_question *question, nowtext_section section);
bool nowtext_is_asked(const nowtext_question *question, nowtext_section section);
bool nowtext_matches(const nowtext_question *question, nowtext_section section, const nowtext_row *row);
uint32_t nowtext_next(const nowtext_question *question, nowtext_section section, uint32_t previous);
void nowtext_put_row(core_buf_t *into, const nowtext_question *question, nowtext_section section, const nowtext_row *row);

#endif
