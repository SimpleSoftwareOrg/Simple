#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_KEEP_SRC_KNOWHOW_KEEP_GLUE_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_KEEP_SRC_KNOWHOW_KEEP_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

void knowhow_keep_book_on_article_set(knowhow_book *state, const ev_head *head, const knowhow_article_set *event, ev_bytes tail);
void knowhow_keep_book_on_body_stored(knowhow_book *state, const ev_head *head, const knowhow_body_stored *event);
void knowhow_keep_book_on_started(knowhow_book *state, const ev_head *head, const ev_started *event);
void knowhow_keep_text_on_article_set(knowhow_text *state, const ev_head *head, const knowhow_article_set *event, ev_bytes tail);

#endif
