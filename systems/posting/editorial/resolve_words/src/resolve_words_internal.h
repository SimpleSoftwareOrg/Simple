#ifndef SYSTEMS_POSTING_EDITORIAL_RESOLVE_WORDS_SRC_RESOLVE_WORDS_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_RESOLVE_WORDS_SRC_RESOLVE_WORDS_INTERNAL_H

#include "systems/posting/editorial/resolve_words/resolve_words.h"

void resolve_words_put_gone_call(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
void resolve_words_put_held(posting_view_buf *buf, const resolve_words_deletion *told);

#endif
