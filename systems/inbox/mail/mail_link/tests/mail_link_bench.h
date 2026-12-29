#ifndef SYSTEMS_INBOX_MAIL_MAIL_LINK_TESTS_MAIL_LINK_BENCH_H
#define SYSTEMS_INBOX_MAIL_MAIL_LINK_TESTS_MAIL_LINK_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/mail/inbox_view/inbox_view.h"
#include "systems/inbox/mail/mail_link/mail_link.h"
#include "systems/inbox/mail/messages/messages.h"
#include "systems/inbox/mail/replies/replies.h"

enum {
    MAIL_LINK_BENCH_AREA = 1048576,
    MAIL_LINK_BENCH_JOURNAL = 2097152,
    MAIL_LINK_BENCH_START_S = 1769940000
};

typedef struct mail_link_bench {
    evtest_kit kit;
    uint64_t next_conn;
    int64_t time_us;
} mail_link_bench;

typedef struct mail_link_msg_spec {
    uint8_t channel;
    uint8_t msg_tag;
    uint8_t thread_tag;
    uint8_t reserved[5];
    uint8_t *out_thread;
} mail_link_msg_spec;

typedef struct mail_link_call_spec {
    uint8_t caller;
    uint8_t reserved[3];
    uint32_t person;
    uint16_t tool;
    uint16_t pad[3];
    const char *args_json;
} mail_link_call_spec;

__attribute__((warn_unused_result)) bool mail_link_bench_open(mail_link_bench *bench);
__attribute__((warn_unused_result)) bool mail_link_bench_seed_owner(mail_link_bench *bench, const char *email);
__attribute__((warn_unused_result)) bool mail_link_bench_add_person(mail_link_bench *bench, uint32_t person, const char *name, const char *email);
__attribute__((warn_unused_result)) bool mail_link_bench_remove_person(mail_link_bench *bench, uint32_t person);
__attribute__((warn_unused_result)) bool mail_link_bench_grant(mail_link_bench *bench, uint32_t person, const uint8_t thread_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) bool mail_link_bench_erase(mail_link_bench *bench, uint32_t person, const uint8_t thread_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) bool mail_link_bench_fold_raw(mail_link_bench *bench, uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool mail_link_bench_receive(mail_link_bench *bench, const mail_link_msg_spec *spec);
__attribute__((warn_unused_result)) bool mail_link_bench_call(mail_link_bench *bench, const mail_link_call_spec *spec);
__attribute__((warn_unused_result)) bool mail_link_audit_bench_call_raw(mail_link_bench *bench, const call_request *request,
                                                                        const char *args_json, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool mail_link_bench_last_reply(call_reply *fixed, char *text, size_t cap);
__attribute__((warn_unused_result)) bool mail_link_bench_last_viewed(mail_link_viewed *viewed);
__attribute__((warn_unused_result)) bool mail_link_bench_last_linked(mail_thread_linked *event);
__attribute__((warn_unused_result)) bool mail_link_bench_last_unlinked(mail_thread_unlinked *event);
__attribute__((warn_unused_result)) uint32_t mail_link_bench_viewed_count(void);
__attribute__((warn_unused_result)) uint32_t mail_link_bench_linked_count(void);
__attribute__((warn_unused_result)) uint32_t mail_link_bench_unlinked_count(void);
__attribute__((warn_unused_result)) const mail_messages_book *mail_link_bench_messages(void);
__attribute__((warn_unused_result)) const mail_link_audit_book *mail_link_bench_audit(void);
__attribute__((warn_unused_result)) const inbox_view_roles_book *mail_link_audit_bench_roles(void);
__attribute__((warn_unused_result)) const inbox_view_access_book *mail_link_audit_bench_access(void);
void mail_link_bench_hex(const uint8_t *bytes, size_t count, char *out);

#endif
