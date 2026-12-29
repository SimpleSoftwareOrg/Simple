#ifndef APPS_FACTORY_PANELS_DECISION_SRC_DECISION_INTERNAL_H
#define APPS_FACTORY_PANELS_DECISION_SRC_DECISION_INTERNAL_H

#include "apps/factory/panels/decision/decision.h"

void decision_put(core_buf_t *line, const char *words);
__attribute__((warn_unused_result)) bool decision_kind_known(uint8_t kind);
__attribute__((warn_unused_result)) uint32_t decision_guarded_names(const decision_facts *facts);
__attribute__((warn_unused_result)) bool decision_sound(const decision_facts *facts);
__attribute__((warn_unused_result)) bool decision_all_opened(const decision_facts *facts);
__attribute__((warn_unused_result)) bool decision_digest_zero(const uint8_t digest[PANEL_DIGEST_BYTES]);
__attribute__((warn_unused_result)) bool decision_digest_same(const uint8_t left[PANEL_DIGEST_BYTES], const uint8_t right[PANEL_DIGEST_BYTES]);
void decision_put_hex(core_buf_t *line, const uint8_t digest[PANEL_DIGEST_BYTES]);
void decision_put_guarded_summary(core_buf_t *line, const decision_facts *facts);
void decision_put_guarded_count(core_buf_t *line, const decision_facts *facts);
void decision_set_sentence(char room[DECISION_SENTENCE_MOST], const char *words);
__attribute__((warn_unused_result)) uint32_t decision_draw_question(panels_pen *pen, const decision_facts *facts, core_buf_t *line);

#endif
