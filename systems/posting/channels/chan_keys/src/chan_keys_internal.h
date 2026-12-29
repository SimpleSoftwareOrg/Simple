#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_KEYS_SRC_CHAN_KEYS_INTERNAL_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_KEYS_SRC_CHAN_KEYS_INTERNAL_H

#include "lib/base/core/buf.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/channels/chan_keys/chan_keys.h"

enum {
    CHAN_KEYS_REASON_OK = 0,
    CHAN_KEYS_REASON_CALLER = 1,
    CHAN_KEYS_REASON_NOT_OWNER = 2,
    CHAN_KEYS_REASON_BAD_ARGS = 3,
    CHAN_KEYS_REASON_UNAVAILABLE = 4
};

void chan_keys_book_on_key_changed(void *raw_state, const ev_head *head, const channels_key_changed *event);
void chan_keys_book_on_key_page(void *raw_state, const ev_head *head, const channels_key_page *event, ev_bytes tail);
void chan_keys_book_on_store_seen(void *raw_state, const ev_head *head, const channels_store_seen *event);
void chan_keys_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

__attribute__((warn_unused_result)) const chan_keys_state *chan_keys_read_own(const ev_view *view);
__attribute__((warn_unused_result)) const chan_setup_state *chan_keys_read_owners(const ev_view *view);
__attribute__((warn_unused_result)) bool chan_keys_emit_setup_audited(ev_out *out, const channels_setup_audited *event);
__attribute__((warn_unused_result)) unsigned char *chan_keys_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

void chan_keys_write_list(core_buf_t *text, const chan_keys_state *state);

#endif
