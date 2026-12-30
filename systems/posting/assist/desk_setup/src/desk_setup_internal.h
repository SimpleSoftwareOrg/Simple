#ifndef SYSTEMS_POSTING_ASSIST_DESK_SETUP_SRC_DESK_SETUP_INTERNAL_H
#define SYSTEMS_POSTING_ASSIST_DESK_SETUP_SRC_DESK_SETUP_INTERNAL_H

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/posting/assist/desk_setup/desk_setup.h"
#include "systems/posting/foreign/posting_foreign.h"

enum {
    DESK_SETUP_REASON_OK = 0,
    DESK_SETUP_REASON_CALLER = 1,
    DESK_SETUP_REASON_NOT_OWNER = 2,
    DESK_SETUP_REASON_BAD_ARGS = 3,
    DESK_SETUP_REASON_UNAVAILABLE = 4,
    DESK_SETUP_REASON_OUT_OF_RANGE = 5,
    DESK_SETUP_REASON_FULL = 6
};

enum { DESK_SETUP_REPLY_SPARE = 16, DESK_SETUP_REPLY_TEXT_MAX = DESK_SETUP_REPLY_BYTES - DESK_SETUP_REPLY_SPARE };

typedef struct desk_setup_facts {
    const desk_setup_state *owners;
    const desk_ask_state *ask;
    const desk_jobs_state *jobs;
} desk_setup_facts;

typedef struct desk_setup_run {
    const call_request *call;
    ev_out *out;
    args_reader *reader;
    desk_setup_scratch *scratch;
    desk_setup_facts facts;
    uint16_t action;
    uint8_t setting;
    uint8_t has_hash;
    uint8_t value_hash[ASSIST_HASH_BYTES];
    uint8_t pad[4];
} desk_setup_run;

typedef struct desk_setup_buf {
    char *data;
    size_t cap;
    size_t used;
    bool overflow;
    uint8_t reserved[7];
} desk_setup_buf;

typedef struct desk_setup_audit_spec {
    uint8_t outcome;
    uint8_t reason;
    uint8_t is_error;
    uint8_t reserved[5];
    const char *text;
} desk_setup_audit_spec;

void desk_setup_owners_on_added(void *state, const ev_head *head, const people_added *event, ev_bytes tail);
void desk_setup_owners_on_email_set(void *state, const ev_head *head, const people_email_set *event, ev_bytes tail);
void desk_setup_owners_on_removed(void *state, const ev_head *head, const people_removed *event);
void desk_setup_owners_on_owners_seeded(void *state, const ev_head *head, const people_owners_seeded *event,
                                        ev_bytes tail);
void desk_setup_owners_on_audited(void *state, const ev_head *head, const assist_setup_audited *event);

void desk_setup_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

__attribute__((warn_unused_result)) const desk_setup_state *desk_setup_read_owners(const ev_view *view);
__attribute__((warn_unused_result)) const desk_ask_state *desk_setup_read_ask(const ev_view *view);
__attribute__((warn_unused_result)) const desk_jobs_state *desk_setup_read_jobs(const ev_view *view);

__attribute__((warn_unused_result)) bool desk_setup_emit_caller_set(ev_out *out, const assist_desk_caller_set *event);
__attribute__((warn_unused_result)) bool desk_setup_emit_site_set(ev_out *out, const assist_desk_site_set *event);
__attribute__((warn_unused_result)) bool desk_setup_emit_lease_set(ev_out *out, const assist_desk_lease_minutes_set *event);
__attribute__((warn_unused_result)) unsigned char *desk_setup_emit_playbook_set(ev_out *out, const assist_playbook_set *event, uint32_t tail_bytes);
void desk_setup_emit_setup_audited(ev_out *out, const assist_setup_audited *event);
__attribute__((warn_unused_result)) unsigned char *desk_setup_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

__attribute__((warn_unused_result)) bool desk_setup_all_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) bool desk_setup_narrow_u8(uint64_t value, uint8_t *out);
__attribute__((warn_unused_result)) bool desk_setup_narrow_u16(uint64_t value, uint16_t *out);
__attribute__((warn_unused_result)) bool desk_setup_narrow_u32(uint64_t value, uint32_t *out);
__attribute__((warn_unused_result)) bool desk_setup_valid_playbook_name(core_str_t text);
__attribute__((warn_unused_result)) bool desk_setup_parse_hex_hash(core_str_t text, uint8_t out[ASSIST_HASH_BYTES]);
void desk_setup_send_reply(ev_out *out, uint64_t conn, core_str_t text, uint8_t is_error);
void desk_setup_finish(desk_setup_run *run, const desk_setup_audit_spec *spec);
void desk_setup_finish_fail(desk_setup_run *run, uint8_t outcome, uint8_t reason, const char *fallback);

void desk_setup_buf_raw(desk_setup_buf *buf, const char *text, size_t len);
void desk_setup_buf_cstr(desk_setup_buf *buf, const char *text);
void desk_setup_buf_u64(desk_setup_buf *buf, uint64_t value);
void desk_setup_buf_kv(desk_setup_buf *buf, const char *label, uint64_t value);
void desk_setup_buf_hex(desk_setup_buf *buf, const uint8_t *bytes, size_t len);

void desk_setup_do_show(desk_setup_run *run);
void desk_setup_do_caller(desk_setup_run *run);
void desk_setup_do_site(desk_setup_run *run);
void desk_setup_do_lease(desk_setup_run *run);
void desk_setup_do_playbook(desk_setup_run *run);

#endif
