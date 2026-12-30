#ifndef SYSTEMS_POSTING_CHANNELS_CHAN_SETUP_SRC_CHAN_SETUP_INTERNAL_H
#define SYSTEMS_POSTING_CHANNELS_CHAN_SETUP_SRC_CHAN_SETUP_INTERNAL_H

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/posting/channels/chan_setup/chan_setup.h"
#include "systems/posting/foreign/posting_foreign.h"

enum {
    CHAN_SETUP_REASON_OK = 0,
    CHAN_SETUP_REASON_CALLER = 1,
    CHAN_SETUP_REASON_NOT_OWNER = 2,
    CHAN_SETUP_REASON_BAD_ARGS = 3,
    CHAN_SETUP_REASON_UNAVAILABLE = 4,
    CHAN_SETUP_REASON_OUT_OF_RANGE = 5,
    CHAN_SETUP_REASON_FULL = 6,
    CHAN_SETUP_REASON_NO_CHANNEL = 7,
    CHAN_SETUP_REASON_NOT_API = 8,
    CHAN_SETUP_REASON_DISABLED = 9,
    CHAN_SETUP_REASON_NO_ROUTE = 10,
    CHAN_SETUP_REASON_NO_IDS = 11,
    CHAN_SETUP_REASON_OLD_ACTIVE = 12,
    CHAN_SETUP_SET_STATUS = 6
};

enum { CHAN_SETUP_REPLY_SPARE = 16, CHAN_SETUP_REPLY_TEXT_MAX = CHAN_SETUP_REPLY_BYTES - CHAN_SETUP_REPLY_SPARE };

typedef struct chan_setup_facts {
    const chan_setup_state *owners;
    const chan_sync_book *sync;
    const chan_watch_book *watch;
    const posting_content_state *content;
    int64_t now_utc;
} chan_setup_facts;

typedef struct chan_setup_run {
    const call_request *call;
    ev_out *out;
    args_reader *reader;
    chan_setup_scratch *scratch;
    chan_setup_facts facts;
    uint16_t action;
    uint8_t setting;
    uint8_t has_hash;
    uint8_t value_hash[32];
    uint8_t pad[4];
} chan_setup_run;

typedef struct chan_setup_buf {
    char *data;
    size_t cap;
    size_t used;
    bool overflow;
    uint8_t reserved[7];
} chan_setup_buf;

typedef struct chan_setup_audit_spec {
    uint8_t outcome;
    uint8_t reason;
    uint8_t is_error;
    uint8_t reserved[5];
    const char *text;
} chan_setup_audit_spec;

void chan_setup_owners_on_added(void *state, const ev_head *head, const people_added *event, ev_bytes tail);
void chan_setup_owners_on_email_set(void *state, const ev_head *head, const people_email_set *event, ev_bytes tail);
void chan_setup_owners_on_removed(void *state, const ev_head *head, const people_removed *event);
void chan_setup_owners_on_owners_seeded(void *state, const ev_head *head, const people_owners_seeded *event,
                                        ev_bytes tail);
void chan_setup_owners_on_audited(void *state, const ev_head *head, const channels_setup_audited *event);

void chan_setup_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
void chan_setup_on_channel_set(const ev_view *view, const ev_head *head, const editorial_channel_set *event, ev_out *out);
void chan_setup_on_channel_desc(const ev_view *view, const ev_head *head, const editorial_channel_desc *event, ev_out *out);
void chan_setup_on_switch_agreed(const ev_view *view, const ev_head *head, const editorial_switch_agreed *event, ev_out *out);

__attribute__((warn_unused_result)) const chan_setup_state *chan_setup_read_owners(const ev_view *view);
__attribute__((warn_unused_result)) const chan_sync_book *chan_setup_read_sync(const ev_view *view);
__attribute__((warn_unused_result)) const chan_watch_book *chan_setup_read_watch(const ev_view *view);
__attribute__((warn_unused_result)) const posting_content_state *chan_setup_read_content(const ev_view *view);

__attribute__((warn_unused_result)) bool chan_setup_emit_switch_set(ev_out *out, const channels_switch_set *event);
void chan_setup_emit_switch_asked(ev_out *out, const channels_switch_asked *event);
__attribute__((warn_unused_result)) bool chan_setup_emit_watch_config(ev_out *out, const channels_watch_config *event);
__attribute__((warn_unused_result)) bool chan_setup_emit_watch_until_set(ev_out *out, const channels_watch_until_set *event);
void chan_setup_emit_setup_audited(ev_out *out, const channels_setup_audited *event);
__attribute__((warn_unused_result)) unsigned char *chan_setup_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

__attribute__((warn_unused_result)) bool chan_setup_all_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) bool chan_setup_narrow_u8(uint64_t value, uint8_t *out);
__attribute__((warn_unused_result)) bool chan_setup_narrow_u16(uint64_t value, uint16_t *out);
__attribute__((warn_unused_result)) bool chan_setup_narrow_u32(uint64_t value, uint32_t *out);
__attribute__((warn_unused_result)) bool chan_setup_parse_hex_id(core_str_t text, uint8_t out[CHANNELS_ID_BYTES]);
void chan_setup_hash_bytes(const void *bytes, size_t len, uint8_t out[32]);
void chan_setup_send_reply(ev_out *out, uint64_t conn, core_str_t text, uint8_t is_error);
void chan_setup_finish(chan_setup_run *run, const chan_setup_audit_spec *spec);
void chan_setup_finish_fail(chan_setup_run *run, uint8_t outcome, uint8_t reason, const char *fallback);

void chan_setup_buf_raw(chan_setup_buf *buf, const char *text, size_t len);
void chan_setup_buf_cstr(chan_setup_buf *buf, const char *text);
void chan_setup_buf_u64(chan_setup_buf *buf, uint64_t value);
void chan_setup_buf_kv(chan_setup_buf *buf, const char *label, uint64_t value);
void chan_setup_buf_i64(chan_setup_buf *buf, int64_t value);
void chan_setup_buf_plain(chan_setup_buf *buf, const char *text, size_t len);

void chan_setup_do_show(chan_setup_run *run);
void chan_setup_do_switch(chan_setup_run *run);
__attribute__((warn_unused_result)) bool chan_setup_has_route_and_ids(const posting_content_state *content, uint8_t channel, bool *has_route, bool *has_ids);
void chan_setup_do_agreed(chan_setup_run *run, const editorial_switch_agreed *agreed);
void chan_setup_do_watch(chan_setup_run *run);
void chan_setup_put_no_channel(chan_setup_buf *buf);
void chan_setup_put_no_place(chan_setup_buf *buf, const posting_content_state *content, uint8_t channel);
void chan_setup_do_status(chan_setup_run *run);
__attribute__((warn_unused_result)) const char *chan_setup_halt_word(const chan_sync_book *sync, uint8_t channel);
__attribute__((warn_unused_result)) uint32_t chan_setup_missed_count(const chan_setup_facts *facts, uint8_t channel);

#endif
