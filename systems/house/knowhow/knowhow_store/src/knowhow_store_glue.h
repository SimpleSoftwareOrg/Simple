#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_STORE_SRC_KNOWHOW_STORE_GLUE_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_STORE_SRC_KNOWHOW_STORE_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"
#include "systems/house/knowhow/knowhow_store/knowhow_store.h"

__attribute__((warn_unused_result)) unsigned char *knowhow_store_emit_io_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool knowhow_store_emit_io_blob_close(ev_out *out, const io_blob_close *event);
__attribute__((warn_unused_result)) bool knowhow_store_emit_body_stored(ev_out *out, const knowhow_body_stored *event);
__attribute__((warn_unused_result)) const knowhow_book *knowhow_store_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const knowhow_text *knowhow_store_read_text(const ev_view *view);
__attribute__((warn_unused_result)) const knowhow_store_texts *knowhow_store_read_texts(const ev_view *view);

void knowhow_store_texts_on_article_set(knowhow_store_texts *state, const ev_head *head, const knowhow_article_set *event,
                                        ev_bytes tail);
void knowhow_store_texts_on_body_stored(knowhow_store_texts *state, const ev_head *head, const knowhow_body_stored *event);
void knowhow_store_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void knowhow_store_on_io_blob_stored(const ev_view *view, const ev_head *head, const io_blob_stored *event, ev_out *out);

#endif
