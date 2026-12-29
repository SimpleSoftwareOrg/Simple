#ifndef SYSTEMS_INBOX_SYSTEM_TESTS_INBOX_BENCH_H
#define SYSTEMS_INBOX_SYSTEM_TESTS_INBOX_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evstep/evstep.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/sim/simclock/simclock.h"
#include "systems/inbox/mail/inbox_ask/inbox_ask.h"
#include "systems/inbox/mail/inbox_setup/inbox_setup.h"
#include "systems/inbox/mail/inbox_view/inbox_view.h"
#include "systems/inbox/mail/mail_actor/mail_actor.h"
#include "systems/inbox/mail/messages/messages.h"
#include "systems/inbox/mail/replies/replies.h"
#include "systems/inbox/sources/hooks_in/hooks_in.h"
#include "systems/inbox/sources/reviews_in/reviews_in.h"
#include "systems/inbox/sources/reviews_send/reviews_send.h"
#include "systems/inbox/sources/sources_setup/sources_setup.h"
#include "systems/inbox/sources/submit_ask/submit_ask.h"
#include "systems/inbox/sources/telegram_in/telegram_in.h"
#include "systems/inbox/sources/telegram_send/telegram_send.h"

enum {
    INBOX_BENCH_KINDS = 256,
    INBOX_BENCH_REFS = 512,
    INBOX_BENCH_INSTANCES = 24,
    INBOX_BENCH_AREA_BYTES = 4194304,
    INBOX_BENCH_SCRATCH_BYTES = 266240,
    INBOX_BENCH_REQUESTS_MAX = 16,
    INBOX_BENCH_REQ_TAIL_MAX = 4096,
    INBOX_BENCH_BLOBS_MAX = 16,
    INBOX_BENCH_BLOB_BYTES_MAX = 16384,
    INBOX_BENCH_HOOK_CFG_MAX = 512,
    INBOX_BENCH_FORWARD_MAX = 128,
    INBOX_BENCH_SYSTEM_NUM = 1,
    INBOX_BENCH_INBOX = 0,
    INBOX_BENCH_FRONT = 1,
    INBOX_BENCH_VENUE = 2,
    INBOX_BENCH_SYSTEMS = 3,
    INBOX_BENCH_ROUTES = 11,
    INBOX_BENCH_START_UTC = 1769940000
};

typedef struct inbox_bench_req {
    outcall_request fixed;
    unsigned char tail[INBOX_BENCH_REQ_TAIL_MAX];
    uint32_t tail_len;
    uint32_t reserved;
} inbox_bench_req;

typedef struct inbox_bench_blob {
    uint8_t hash[OUTCALL_HASH_BYTES];
    unsigned char bytes[INBOX_BENCH_BLOB_BYTES_MAX];
    uint32_t len;
    uint8_t used;
    uint8_t reserved[3];
} inbox_bench_blob;

typedef struct inbox_bench_answer_spec {
    uint64_t go_seq;
    const char *body;
    uint32_t retry_after_s;
    uint32_t captured;
    uint16_t status;
    uint8_t driver_outcome;
    uint8_t in_blob;
    uint8_t exchanged;
    uint8_t reserved[3];
} inbox_bench_answer_spec;

typedef struct inbox_bench_hook_account {
    uint8_t product;
    uint8_t reserved[7];
    const char *account_id;
} inbox_bench_hook_account;

typedef struct inbox_bench_hook_cfg {
    uint32_t dm_window_s;
    uint32_t comment_window_s;
    const inbox_bench_hook_account *accounts;
    uint8_t count;
    uint8_t reserved[7];
} inbox_bench_hook_cfg;

typedef struct inbox_bench_hook_spec {
    const char *body;
    uint32_t claimed_bytes;
    uint8_t product;
    uint8_t store_blob;
    uint8_t override_bytes;
    uint8_t reserved;
} inbox_bench_hook_spec;

typedef struct inbox_bench_forward {
    uint16_t kind;
    uint16_t len;
    uint8_t reserved[4];
    uint8_t bytes[MAIL_SEND_WANTED_PAGE_BYTES];
} inbox_bench_forward;

typedef struct inbox_bench {
    const ev_system *systems[INBOX_BENCH_SYSTEMS];
    ev_system front;
    ev_subsystem front_sub;
    ev_module front_mod;
    ev_handler front_handlers[3];
    ev_emit front_emits[2];
    ev_instance front_inst;
    ev_system venue;
    ev_subsystem venue_sub;
    ev_module venue_mod;
    ev_handler venue_handler;
    ev_emit venue_emits[5];
    ev_instance venue_inst;
    ev_route routes[INBOX_BENCH_ROUTES];
    ev_application application;
    evplan_kind kinds[INBOX_BENCH_KINDS];
    evplan_ref refs[INBOX_BENCH_REFS];
    evplan_instance instances[INBOX_BENCH_INSTANCES];
    evplan plan;
    evstep_area area;
    simclock_t clock;
    uint64_t next_seq;
    inbox_bench_req requests[INBOX_BENCH_REQUESTS_MAX];
    uint32_t request_count;
    inbox_bench_blob blobs[INBOX_BENCH_BLOBS_MAX];
    uint32_t blob_count;
    inbox_bench_forward pending_mail[INBOX_BENCH_FORWARD_MAX];
    uint32_t pending_count;
    uint32_t total_records;
    uint32_t forwarded_count;
    uint32_t blob_stored_count;
} inbox_bench;

typedef struct inbox_bench_event {
    const rawfile_origin *origin;
    const void *payload;
    uint32_t len;
    uint16_t kind;
    uint16_t reserved;
} inbox_bench_event;

typedef struct inbox_bench_call_spec {
    uint64_t starts;
    uint32_t person;
    uint16_t tool;
    uint16_t reserved;
    const char *args_json;
} inbox_bench_call_spec;

typedef struct inbox_bench_verdict_spec {
    const uint8_t *hash;
    uint16_t row;
    uint8_t row_kind;
    uint8_t verdict;
    uint32_t reserved;
} inbox_bench_verdict_spec;

__attribute__((warn_unused_result)) bool inbox_bench_open(inbox_bench *bench, evwire_mode mode, evwire_report *report);
void inbox_bench_wire_front(inbox_bench *bench);
__attribute__((warn_unused_result)) bool inbox_bench_start(inbox_bench *bench);
__attribute__((warn_unused_result)) evstep_rc inbox_bench_step(inbox_bench *bench, uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) evstep_rc inbox_bench_step_event(inbox_bench *bench, const inbox_bench_event *event);
__attribute__((warn_unused_result)) bool inbox_bench_tick(inbox_bench *bench, uint32_t advance_s);
__attribute__((warn_unused_result)) bool inbox_bench_enable_source(inbox_bench *bench, uint8_t channel);
__attribute__((warn_unused_result)) bool inbox_bench_enable_sources(inbox_bench *bench);
__attribute__((warn_unused_result)) bool inbox_bench_add_chat(inbox_bench *bench, int64_t chat_id);
__attribute__((warn_unused_result)) bool inbox_bench_set_tg_settings(inbox_bench *bench, uint32_t period_s, uint16_t timeout_s, uint8_t limit);
__attribute__((warn_unused_result)) bool inbox_bench_set_reviews_settings(inbox_bench *bench, uint32_t period_s, uint16_t cold_start_days);
__attribute__((warn_unused_result)) bool inbox_bench_set_hook_settings(inbox_bench *bench, const inbox_bench_hook_cfg *cfg);
__attribute__((warn_unused_result)) bool inbox_bench_set_submit_settings(inbox_bench *bench, uint32_t worker_person, const char *site);
__attribute__((warn_unused_result)) bool inbox_bench_submit_call(inbox_bench *bench, uint16_t tool, uint32_t person, const char *args_json);
__attribute__((warn_unused_result)) bool inbox_bench_submit_call_spec(inbox_bench *bench, const inbox_bench_call_spec *spec);
__attribute__((warn_unused_result)) bool inbox_bench_send_verdict(inbox_bench *bench, const inbox_bench_verdict_spec *spec);
__attribute__((warn_unused_result)) bool inbox_bench_last_submit_answered(const inbox_bench *bench, sources_submit_answered *out_ans,
                                                                          char *out_text, size_t out_cap);
__attribute__((warn_unused_result)) bool inbox_bench_last_submit_seen(const inbox_bench *bench, sources_submit_seen *out_seen);
__attribute__((warn_unused_result)) bool inbox_bench_deliver_hook(inbox_bench *bench, const inbox_bench_hook_spec *spec);
__attribute__((warn_unused_result)) bool inbox_bench_hook_seen_at(const inbox_bench *bench, uint32_t occur, sources_hook_seen *out_seen);
__attribute__((warn_unused_result)) bool inbox_bench_last_hook_ended(const inbox_bench *bench, sources_hook_ended *out_ended);
__attribute__((warn_unused_result)) bool inbox_bench_set_retention(inbox_bench *bench, uint8_t channel, uint16_t open_days, uint16_t closed_days);
__attribute__((warn_unused_result)) bool inbox_bench_mark(inbox_bench *bench, uint16_t kind, const uint8_t message_id[MAIL_ID_BYTES], uint32_t person);
__attribute__((warn_unused_result)) bool inbox_bench_set_window(inbox_bench *bench, uint8_t channel, uint32_t window_s);
__attribute__((warn_unused_result)) bool inbox_bench_draft_reply(inbox_bench *bench, const mail_reply_draft *req);
__attribute__((warn_unused_result)) bool inbox_bench_edit_reply(inbox_bench *bench, const mail_reply_edit *req);
__attribute__((warn_unused_result)) bool inbox_bench_approve_reply(inbox_bench *bench, const mail_reply_approve *req);
__attribute__((warn_unused_result)) bool inbox_bench_reply_sent(inbox_bench *bench, const uint8_t reply_id[MAIL_ID_BYTES],
                                                                const uint8_t far_id_hash[MAIL_HASH_BYTES]);
__attribute__((warn_unused_result)) bool inbox_bench_last_reply_ready(const inbox_bench *bench, mail_reply_ready *out_ready);
__attribute__((warn_unused_result)) bool inbox_bench_last_reply_reject(const inbox_bench *bench, mail_reply_rejected *out_rejected);
__attribute__((warn_unused_result)) bool inbox_bench_answer(inbox_bench *bench, const inbox_bench_answer_spec *spec);
__attribute__((warn_unused_result)) bool inbox_bench_restart(inbox_bench *bench);

__attribute__((warn_unused_result)) const inbox_bench_req *inbox_bench_find_host(const inbox_bench *bench, const char *host, uint32_t occur);
__attribute__((warn_unused_result)) bool inbox_bench_req_host_is(const inbox_bench_req *req, const char *host);
__attribute__((warn_unused_result)) bool inbox_bench_req_has_text(const inbox_bench_req *req, const char *needle);
__attribute__((warn_unused_result)) uint32_t inbox_bench_count_log_kind(const inbox_bench *bench, uint16_t kind);
__attribute__((warn_unused_result)) bool inbox_bench_log_lacks(const inbox_bench *bench, const char *forbidden);
__attribute__((warn_unused_result)) bool inbox_bench_emitted_lacks(const inbox_bench *bench, const char *forbidden);

__attribute__((warn_unused_result)) const mail_messages_book *inbox_bench_mail(const inbox_bench *bench);
__attribute__((warn_unused_result)) const mail_replies_book *inbox_bench_replies(const inbox_bench *bench);
__attribute__((warn_unused_result)) const telegram_in_poll *inbox_bench_telegram(const inbox_bench *bench);
__attribute__((warn_unused_result)) const reviews_in_poll *inbox_bench_reviews(const inbox_bench *bench);
__attribute__((warn_unused_result)) const hooks_in_book *inbox_bench_hooks(const inbox_bench *bench);
__attribute__((warn_unused_result)) const submit_ask_book *inbox_bench_submit(const inbox_bench *bench);
__attribute__((warn_unused_result)) const inbox_view_audit_book *inbox_bench_audit(const inbox_bench *bench);
__attribute__((warn_unused_result)) const outcall_calls *inbox_bench_outcall(const inbox_bench *bench);
__attribute__((warn_unused_result)) const outcall_blobs *inbox_bench_outcall_blobs(const inbox_bench *bench);

__attribute__((warn_unused_result)) bool inbox_bench_seed_owner(inbox_bench *bench, const char *email);
__attribute__((warn_unused_result)) bool inbox_bench_seed_owners(inbox_bench *bench, const char *first, const char *second);
__attribute__((warn_unused_result)) bool inbox_bench_add_person(inbox_bench *bench, uint32_t person, const char *name, const char *email);
__attribute__((warn_unused_result)) bool inbox_bench_remove_person(inbox_bench *bench, uint32_t person);
__attribute__((warn_unused_result)) bool inbox_bench_grant(inbox_bench *bench, uint32_t person, const uint8_t thread_id[MAIL_ID_BYTES],
                                                           uint8_t enabled);
__attribute__((warn_unused_result)) bool inbox_bench_erase_thread(inbox_bench *bench, uint32_t person, const uint8_t thread_id[MAIL_ID_BYTES]);
typedef struct inbox_bench_mail_req {
    uint8_t caller;
    uint8_t reserved[3];
    uint32_t person;
    uint16_t tool;
    uint16_t reserved_tail[3];
    const char *args_json;
} inbox_bench_mail_req;
__attribute__((warn_unused_result)) bool inbox_bench_mail_call(inbox_bench *bench, const inbox_bench_mail_req *spec);
__attribute__((warn_unused_result)) bool inbox_bench_sources_call(inbox_bench *bench, const inbox_bench_mail_req *spec);
__attribute__((warn_unused_result)) bool inbox_bench_last_sources_reply(const inbox_bench *bench, call_reply *out_fixed, char *out_text,
                                                                        size_t out_cap);
__attribute__((warn_unused_result)) bool inbox_bench_last_call_reply(const inbox_bench *bench, call_reply *out_fixed, char *out_text,
                                                                     size_t out_cap);
__attribute__((warn_unused_result)) bool inbox_bench_last_inbox_viewed(const inbox_bench *bench, mail_inbox_viewed *out_viewed);
void inbox_bench_hex(const uint8_t *bytes, size_t count, char *out);
__attribute__((warn_unused_result)) bool inbox_bench_audit_lacks(const inbox_bench *bench, const char *forbidden);

#endif
