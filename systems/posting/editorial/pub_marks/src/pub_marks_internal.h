#ifndef SYSTEMS_POSTING_EDITORIAL_PUB_MARKS_SRC_PUB_MARKS_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_PUB_MARKS_SRC_PUB_MARKS_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/pub_marks/pub_marks.h"

__attribute__((warn_unused_result)) uint32_t pub_marks_find_slot(const pub_marks_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel);
void pub_marks_book_on_gone(pub_marks_state *state, const ev_head *head, const channels_gone *event);
void pub_marks_book_on_pub_live(pub_marks_state *state, const ev_head *head, const editorial_pub_live *event);

#endif
