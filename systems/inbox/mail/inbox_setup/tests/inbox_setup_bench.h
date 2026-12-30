#ifndef SYSTEMS_INBOX_MAIL_INBOX_SETUP_TESTS_INBOX_SETUP_BENCH_H
#define SYSTEMS_INBOX_MAIL_INBOX_SETUP_TESTS_INBOX_SETUP_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/mail/inbox_setup/inbox_setup.h"
#include "systems/inbox/mail/inbox_view/inbox_view.h"
#include "systems/inbox/mail/messages/messages.h"
#include "systems/inbox/mail/replies/replies.h"

enum {
    INBOX_SETUP_BENCH_AREA = 1048576,
    INBOX_SETUP_BENCH_JOURNAL = 2097152,
    INBOX_SETUP_BENCH_START_S = 1769940000
};

typedef struct inbox_setup_bench {
    evtest_kit kit;
    uint64_t next_conn;
    int64_t time_us;
} inbox_setup_bench;

__attribute__((warn_unused_result)) bool inbox_setup_bench_open(inbox_setup_bench *bench);
__attribute__((warn_unused_result)) bool inbox_setup_bench_seed_owner(inbox_setup_bench *bench, const char *email);
__attribute__((warn_unused_result)) bool inbox_setup_bench_add_person(inbox_setup_bench *bench, uint32_t person, const char *name, const char *email);
__attribute__((warn_unused_result)) bool inbox_setup_bench_remove_person(inbox_setup_bench *bench, uint32_t person);
typedef struct inbox_setup_msg_spec {
    uint8_t channel;
    uint8_t msg_tag;
    uint8_t thread_tag;
    uint8_t reserved[5];
    uint8_t *out_thread;
} inbox_setup_msg_spec;

typedef struct inbox_setup_call_spec {
    uint8_t caller;
    uint8_t reserved[3];
    uint32_t person;
    uint16_t tool;
    uint16_t pad[3];
    const char *args_json;
} inbox_setup_call_spec;

__attribute__((warn_unused_result)) bool inbox_setup_bench_receive(inbox_setup_bench *bench, const inbox_setup_msg_spec *spec);
__attribute__((warn_unused_result)) bool inbox_setup_bench_call(inbox_setup_bench *bench, const inbox_setup_call_spec *spec);
__attribute__((warn_unused_result)) bool inbox_setup_bench_last_reply(call_reply *fixed, char *text, size_t cap);
__attribute__((warn_unused_result)) bool inbox_setup_bench_last_viewed(mail_setup_viewed *viewed);
__attribute__((warn_unused_result)) uint32_t inbox_setup_bench_viewed_count(void);
__attribute__((warn_unused_result)) uint32_t inbox_setup_bench_removed_count(void);
__attribute__((warn_unused_result)) uint32_t inbox_setup_bench_erased_count(void);
__attribute__((warn_unused_result)) uint32_t inbox_setup_bench_access_count(void);
__attribute__((warn_unused_result)) uint32_t inbox_setup_bench_window_count(void);
__attribute__((warn_unused_result)) uint32_t inbox_setup_bench_retention_count(void);
__attribute__((warn_unused_result)) const mail_messages_book *inbox_setup_bench_messages(void);
__attribute__((warn_unused_result)) const mail_replies_book *inbox_setup_bench_replies(void);
__attribute__((warn_unused_result)) const inbox_view_access_book *inbox_setup_bench_access(void);
__attribute__((warn_unused_result)) const inbox_setup_audit_book *inbox_setup_bench_audit(void);
void inbox_setup_bench_hex(const uint8_t *bytes, size_t count, char *out);
__attribute__((warn_unused_result)) bool inbox_setup_audit_fold_viewed(inbox_setup_bench *bench, const mail_setup_viewed *event);
__attribute__((warn_unused_result)) bool inbox_setup_audit_fold_removed(inbox_setup_bench *bench, const mail_message_removed *event);
__attribute__((warn_unused_result)) uint32_t inbox_setup_audit_output_total(void);
__attribute__((warn_unused_result)) uint64_t inbox_setup_audit_state_digest(void);
__attribute__((warn_unused_result)) evtest_rc inbox_setup_audit_step_call(inbox_setup_bench *bench, const call_request *request,
                                     const char *args_json, bool stored);

#endif
