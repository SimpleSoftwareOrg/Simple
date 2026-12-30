#ifndef SYSTEMS_INBOX_MAIL_INBOX_ASK_TESTS_INBOX_ASK_BENCH_H
#define SYSTEMS_INBOX_MAIL_INBOX_ASK_TESTS_INBOX_ASK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/mail/inbox_ask/inbox_ask.h"
#include "systems/inbox/mail/inbox_view/inbox_view.h"
#include "systems/inbox/mail/messages/messages.h"
#include "systems/inbox/mail/replies/replies.h"

enum {
    INBOX_ASK_BENCH_AREA = 1048576,
    INBOX_ASK_BENCH_JOURNAL = 2097152,
    INBOX_ASK_BENCH_START_S = 1769940000
};

typedef struct inbox_ask_bench {
    evtest_kit kit;
    uint64_t next_conn;
    int64_t time_us;
} inbox_ask_bench;

typedef struct inbox_ask_bench_call_spec {
    uint8_t caller;
    uint8_t reserved[3];
    uint32_t person;
    uint16_t tool;
    uint16_t system;
    uint16_t slot;
    uint16_t reserved_tail;
    const char *args_json;
} inbox_ask_bench_call_spec;

__attribute__((warn_unused_result)) bool inbox_ask_bench_open(inbox_ask_bench *bench);
void inbox_ask_bench_reset(inbox_ask_bench *bench);
__attribute__((warn_unused_result)) bool inbox_ask_bench_step(inbox_ask_bench *bench, uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool inbox_ask_bench_add_person(inbox_ask_bench *bench, uint32_t person, const char *name, const char *email);
__attribute__((warn_unused_result)) bool inbox_ask_bench_seed_owner(inbox_ask_bench *bench, const char *email);
__attribute__((warn_unused_result)) bool inbox_ask_bench_remove_person(inbox_ask_bench *bench, uint32_t person);
__attribute__((warn_unused_result)) bool inbox_ask_bench_grant(inbox_ask_bench *bench, uint32_t person, const uint8_t thread_id[MAIL_ID_BYTES],
                                                               uint8_t enabled);
__attribute__((warn_unused_result)) bool inbox_ask_bench_receive(inbox_ask_bench *bench, uint8_t channel, uint8_t tag,
                                                                 uint8_t out_thread[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) bool inbox_ask_bench_call(uint8_t caller, uint32_t person, uint16_t tool, const char *args_json);
__attribute__((warn_unused_result)) bool inbox_ask_bench_call_with(inbox_ask_bench *bench, const inbox_ask_bench_call_spec *spec);
__attribute__((warn_unused_result)) bool inbox_ask_bench_fold_stored(inbox_ask_bench *bench, uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool inbox_ask_bench_last_reply(call_reply *fixed, char *text, size_t cap);
__attribute__((warn_unused_result)) bool inbox_ask_bench_last_viewed(mail_inbox_viewed *viewed);
__attribute__((warn_unused_result)) bool inbox_ask_bench_last_answered(mail_inbox_answered *answered);
__attribute__((warn_unused_result)) uint32_t inbox_ask_bench_count_kind(uint16_t kind);
__attribute__((warn_unused_result)) uint32_t inbox_ask_bench_action_count(void);
void inbox_ask_bench_hex(const uint8_t *bytes, size_t count, char *result);
__attribute__((warn_unused_result)) const mail_messages_book *inbox_ask_bench_messages(const inbox_ask_bench *bench);
__attribute__((warn_unused_result)) const mail_replies_book *inbox_ask_bench_replies(const inbox_ask_bench *bench);
__attribute__((warn_unused_result)) const inbox_view_audit_book *inbox_ask_bench_audit(const inbox_ask_bench *bench);

#endif
