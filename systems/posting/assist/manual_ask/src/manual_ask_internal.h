#ifndef SYSTEMS_POSTING_ASSIST_MANUAL_ASK_SRC_MANUAL_ASK_INTERNAL_H
#define SYSTEMS_POSTING_ASSIST_MANUAL_ASK_SRC_MANUAL_ASK_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/posting/assist/manual_ask/manual_ask.h"

enum {
    MANUAL_ASK_SLOT_EDITOR = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    MANUAL_ASK_SLOT_APPROVER = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    MANUAL_ASK_SLOT_CHAN_SET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    MANUAL_ASK_SLOT_CHAN_DESC = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3
};

static const uint32_t MANUAL_ASK_NO_SLOT = 0xFFFFFFFFu;

typedef struct manual_ask_facts {
    const manual_ask_state *state;
    const manual_state *manual;
    const desk_setup_state *owners;
    const posting_content_state *content;
} manual_ask_facts;

typedef struct manual_ask_run {
    const call_request *call;
    ev_out *out;
    manual_ask_facts facts;
    manual_ask_scratch *scratch;
    args_reader *reader;
    int64_t now_utc;
    uint8_t action;
    uint8_t reserved[7];
} manual_ask_run;

typedef struct manual_ask_audit_spec {
    const uint8_t *pub_id;
    uint8_t outcome;
    uint8_t reason;
    uint8_t reserved[6];
} manual_ask_audit_spec;

typedef struct manual_ask_pack_json {
    const manual_pack_summary *summary;
    const posting_content_view *content;
    core_str_t site;
    uint32_t text_max_chars;
    uint32_t title_max_chars;
    uint8_t text_hash[ASSIST_HASH_BYTES];
    uint32_t text_bytes;
    uint8_t checklist_count;
    uint8_t reserved[3];
    const uint8_t *checklist;
} manual_ask_pack_json;

typedef struct manual_ask_posted_json {
    const uint8_t *pub_id;
    core_str_t url;
    bool duplicate;
    uint8_t reserved[7];
} manual_ask_posted_json;

__attribute__((warn_unused_result)) bool manual_ask_all_zero(const void *bytes, size_t len);
__attribute__((warn_unused_result)) bool manual_ask_parse_hex(core_str_t text, uint8_t *out, size_t out_bytes);
void manual_ask_format_hex(const uint8_t *bytes, size_t len, char *out);
__attribute__((warn_unused_result)) bool manual_ask_narrow_u8(uint64_t value, uint8_t *out);
__attribute__((warn_unused_result)) bool manual_ask_narrow_u16(size_t value, uint16_t *out);
__attribute__((warn_unused_result)) bool manual_ask_narrow_u32(size_t value, uint32_t *out);
__attribute__((warn_unused_result)) int64_t manual_ask_now_utc(const ev_head *head);
__attribute__((warn_unused_result)) manual_ask_site manual_ask_limits_of(const manual_ask_state *state, uint8_t channel);
__attribute__((warn_unused_result)) core_str_t manual_ask_site_name(const manual_ask_state *state, uint8_t channel);

void manual_ask_reply_text(const manual_ask_run *run, core_str_t text, uint8_t is_error,
                           const manual_ask_audit_spec *audit);
void manual_ask_reply_post(const manual_ask_run *run, core_str_t head, core_str_t post,
                           const manual_ask_audit_spec *audit);
void manual_ask_refuse(const manual_ask_run *run, const uint8_t *pub_id, const char *word,
                       const manual_ask_audit_spec *audit);
void manual_ask_reply_broken(const call_request *call, ev_out *out, uint8_t action);
__attribute__((warn_unused_result)) bool manual_ask_emit_text_blob(const manual_ask_run *run, const unsigned char *bytes, uint32_t len,
                                                                   uint8_t out_hash[IO_HASH_BYTES]);

typedef struct manual_ask_list_json {
    const manual_summary_page *page;
    size_t offset;
} manual_ask_list_json;

typedef struct manual_ask_skip_json {
    const uint8_t *pub_id;
    uint8_t reason;
    uint8_t reserved[7];
} manual_ask_skip_json;

__attribute__((warn_unused_result)) bool manual_ask_build_list_json(char *buf, size_t cap, const manual_ask_list_json *spec, core_str_t *out);
__attribute__((warn_unused_result)) bool manual_ask_build_pack_json(char *buf, size_t cap, const manual_ask_pack_json *spec, core_str_t *out);
__attribute__((warn_unused_result)) bool manual_ask_build_posted_json(char *buf, size_t cap, const manual_ask_posted_json *spec, core_str_t *out);
__attribute__((warn_unused_result)) bool manual_ask_build_skip_json(char *buf, size_t cap, const manual_ask_skip_json *spec, core_str_t *out);

void manual_ask_do_list(const manual_ask_run *run);
void manual_ask_do_pack(const manual_ask_run *run);
void manual_ask_do_posted(const manual_ask_run *run);
void manual_ask_do_skip(const manual_ask_run *run);

void manual_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
void manual_ask_on_blob_stored(const ev_view *view, const ev_head *head, const io_blob_stored *event,
                               ev_out *out);

void manual_ask_state_on_editor_set(void *raw_state, const ev_head *head,
                                    const editorial_posting_editor_set *event);
void manual_ask_state_on_approver_set(void *raw_state, const ev_head *head,
                                      const editorial_posting_approver_set *event);
void manual_ask_state_on_chan_set(void *raw_state, const ev_head *head,
                                  const editorial_channel_set *event, ev_bytes tail);
void manual_ask_state_on_chan_desc(void *raw_state, const ev_head *head,
                                   const editorial_channel_desc *event, ev_bytes tail);
void manual_ask_state_on_audited(void *raw_state, const ev_head *head, const assist_manual_audited *event);

__attribute__((warn_unused_result)) const manual_ask_state *manual_ask_read_state(const ev_view *view);
__attribute__((warn_unused_result)) const manual_state *manual_ask_read_manual(const ev_view *view);
__attribute__((warn_unused_result)) const desk_setup_state *manual_ask_read_owners(const ev_view *view);
__attribute__((warn_unused_result)) const posting_content_state *manual_ask_read_content(const ev_view *view);

__attribute__((warn_unused_result)) unsigned char *manual_ask_emit_link_recorded(ev_out *out, const assist_manual_link_recorded *event,
                                                                                 uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool manual_ask_emit_closed(ev_out *out, const assist_manual_closed *event);
__attribute__((warn_unused_result)) unsigned char *manual_ask_emit_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool manual_ask_emit_blob_close(ev_out *out, const io_blob_close *event);
__attribute__((warn_unused_result)) bool manual_ask_emit_audited(ev_out *out, const assist_manual_audited *event);
__attribute__((warn_unused_result)) unsigned char *manual_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

#endif
