#ifndef LIB_DS_LANDPROOF_SRC_LANDPROOF_INTERNAL_H
#define LIB_DS_LANDPROOF_SRC_LANDPROOF_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/landproof/landproof.h"

__attribute__((warn_unused_result)) bool landproof_digest_same(const uint8_t *left, const uint8_t *right);
void landproof_lines_look(const landproof_ask *ask, landproof_view *view);
__attribute__((warn_unused_result)) bool landproof_lines_clear(const landproof_ask *ask, landproof_view *view);
void landproof_strike_reds(const buildask_answer *answer, buildask_answer *room);
__attribute__((warn_unused_result)) landproof_row *landproof_row_of(landproof *proof, const landquestion_digest *question);
void landproof_remember(landproof *proof, const landproof_ask *ask, landproof_word word, landproof_view *view);

#endif
