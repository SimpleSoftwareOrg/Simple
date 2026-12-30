#ifndef SYSTEMS_INBOX_MAIL_MAIL_ACTOR_TESTS_MAIL_ACTOR_BENCH_H
#define SYSTEMS_INBOX_MAIL_MAIL_ACTOR_TESTS_MAIL_ACTOR_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/mail/inbox_view/inbox_view.h"
#include "systems/inbox/mail/mail_actor/mail_actor.h"
#include "systems/inbox/mail/messages/messages.h"
#include "systems/inbox/mail/replies/replies.h"

enum { MAIL_ACTOR_BENCH_BLOBS_MAX = 32, MAIL_ACTOR_BENCH_BLOB_LEN = 64 };

typedef struct mail_actor_bench_blob {
    uint8_t hash[MAIL_HASH_BYTES];
    unsigned char bytes[MAIL_ACTOR_BENCH_BLOB_LEN];
    uint32_t len;
    uint8_t used;
    uint8_t reserved[3];
} mail_actor_bench_blob;

typedef struct mail_actor_bench_draft {
    const uint8_t *thread_id;
    uint32_t text_bytes;
    uint8_t author_kind;
    uint8_t tag;
    uint8_t reserved[2];
} mail_actor_bench_draft;

typedef struct mail_actor_bench {
    messages_state messages;
    replies_state replies;
    inbox_view_state view;
    mail_actor_state actor;
    evtest_kit kit;
    mail_actor_bench_blob blobs[MAIL_ACTOR_BENCH_BLOBS_MAX];
    uint32_t blob_count;
    int64_t time_us;
} mail_actor_bench;

__attribute__((warn_unused_result)) bool mail_actor_bench_open(mail_actor_bench *bench);
__attribute__((warn_unused_result)) bool mail_actor_bench_step(mail_actor_bench *bench, uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool mail_actor_bench_started(mail_actor_bench *bench, uint64_t starts);
__attribute__((warn_unused_result)) bool mail_actor_bench_put_blob(mail_actor_bench *bench, const char *text, uint8_t out_hash[MAIL_HASH_BYTES],
                                                                   uint32_t *out_bytes);
void mail_actor_bench_drop_blobs(mail_actor_bench *bench);
__attribute__((warn_unused_result)) bool mail_actor_bench_seed_thread(mail_actor_bench *bench, uint8_t channel, uint8_t tag,
                                                                      uint8_t out_thread_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) bool mail_actor_bench_add_recipient(mail_actor_bench *bench, uint8_t channel, uint8_t tag,
                                                                        const char *chat_text);
__attribute__((warn_unused_result)) bool mail_actor_bench_draft_only(mail_actor_bench *bench, const mail_actor_bench_draft *spec,
                                                                     uint8_t out_reply_id[MAIL_ID_BYTES],
                                                                     uint8_t out_text_hash[MAIL_HASH_BYTES]);
__attribute__((warn_unused_result)) bool mail_actor_bench_draft_and_approve(mail_actor_bench *bench, const mail_actor_bench_draft *spec,
                                                                            uint8_t out_reply_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) bool mail_actor_bench_find_kind(mail_actor_bench *bench, uint16_t kind, void *out_payload, uint32_t len);
__attribute__((warn_unused_result)) uint32_t mail_actor_bench_count_kind(mail_actor_bench *bench, uint16_t kind);
__attribute__((warn_unused_result)) bool mail_actor_bench_refold(mail_actor_bench *bench);

#endif
