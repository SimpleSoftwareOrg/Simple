#ifndef SYSTEMS_INBOX_SYSTEM_TESTS_INBOX_ACTOR_BENCH_H
#define SYSTEMS_INBOX_SYSTEM_TESTS_INBOX_ACTOR_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/blobs/blobs.h"
#include "lib/drv/https/https.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/mail/mail_actor/mail_actor.h"
#include "systems/inbox/mail/messages/messages.h"
#include "systems/inbox/mail/replies/replies.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"
#include "systems/inbox/sources/telegram_in/telegram_in.h"
#include "systems/inbox/sources/telegram_send/telegram_send.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/inbox/system/tests/inbox_bench.h"

enum {
    ACTOR_REQ_CAP = 16384,
    ACTOR_BASE_UTC = 1769940000
};

typedef struct actor_twin_script {
    https_outcome outcome;
    uint16_t status;
    uint8_t exchanged;
    uint8_t reserved;
    uint32_t retry_after_s;
    const char *body;
} actor_twin_script;

typedef struct actor_twin_state {
    actor_twin_script send_scripts[4];
    actor_twin_script reply_scripts[4];
    uint32_t send_script_count;
    uint32_t reply_script_count;
    uint32_t send_calls;
    uint32_t reply_calls;
    uint32_t poll_calls;
    uint32_t review_poll_calls;
    uint32_t token_calls;
    uint32_t token_refusal;
    const char *poll_body;
    const char *review_poll_body;
    char last_method[16];
    char last_host[64];
    char last_path[128];
    char last_type[64];
    char last_body[ACTOR_REQ_CAP];
    uint32_t last_body_len;
    char last_reply_method[16];
    char last_reply_host[64];
    char last_reply_path[128];
    char last_reply_type[64];
    char last_reply_auth[ACTOR_REQ_CAP];
    char last_reply_body[ACTOR_REQ_CAP];
    char last_token_body[256];
    uint32_t last_reply_body_len;
    bool pause_send;
    bool pause_send_wanted;
    uint8_t reserved[6];
} actor_twin_state;

typedef struct actor_seed_spec {
    uint8_t channel;
    uint8_t tag;
    bool store_blob;
    uint8_t reserved[5];
    const char *chat_text;
} actor_seed_spec;

typedef struct actor_draft_spec {
    const uint8_t *thread_id;
    uint8_t nonce_tag;
    uint8_t author_kind;
    uint8_t reserved[6];
    const char *text;
} actor_draft_spec;

actor_twin_state *actor_bench_twin(void);
bool actor_bench_open_fresh(void);
bool actor_bench_open_without_key(void);
bool actor_bench_restart_without_key(void);
bool actor_bench_restart_host(void);
bool actor_bench_flush_all(void);
bool actor_bench_push(uint16_t kind, const void *payload, uint32_t len);
bool actor_bench_tick(uint32_t advance_s);
bool actor_bench_set_numbers(void);
bool actor_bench_put_blob(const char *text, uint8_t out_hash[32], uint32_t *out_len);
bool actor_bench_seed_thread(const actor_seed_spec *spec, uint8_t out_thread[16]);
bool actor_bench_draft(const actor_draft_spec *spec, uint8_t out_reply[16], uint8_t out_hash[32]);
bool actor_bench_approve(const uint8_t reply_id[16], const uint8_t text_hash[32]);
const mail_replies_book *actor_bench_replies_state(void);
const mail_messages_book *actor_bench_messages_state(void);
bool actor_bench_log_lacks(const char *needle);

#endif
