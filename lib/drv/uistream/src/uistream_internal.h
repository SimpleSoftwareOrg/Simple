#ifndef LIB_DRV_UISTREAM_SRC_UISTREAM_INTERNAL_H
#define LIB_DRV_UISTREAM_SRC_UISTREAM_INTERNAL_H

#include "lib/drv/uistream/uistream.h"

void uistream_ask_screens(uistream *stream, uistream_ask *ask);
__attribute__((warn_unused_result)) drv_push_rc uistream_push(uistream *stream, uint16_t kind, uint32_t len);
void uistream_give(uistream *stream, uint16_t kind, uint32_t len);
void uistream_read(uistream *stream, uint32_t slot);
void uistream_fill(uistream *stream, uint32_t slot);
void uistream_flush(uistream *stream, uint32_t slot);
void uistream_check(uistream *stream, uint32_t slot);
void uistream_close(uistream *stream, uint32_t slot, uint32_t reason);
void uistream_note_line(const uistream *stream, uistream_slot *open, uint32_t len);
void uistream_note_queued(const uistream *stream, uistream_slot *open, uint32_t len);
void uistream_note_sent(const uistream *stream, uistream_slot *open);
__attribute__((warn_unused_result)) bool uistream_same_viewer(uistream *stream, uint32_t slot);
void uistream_reopened(uistream *stream, uint64_t starts);
void uistream_notices(uistream *stream);
void uistream_accept(uistream *stream);

#endif
