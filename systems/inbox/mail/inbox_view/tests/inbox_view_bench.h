#ifndef SYSTEMS_INBOX_MAIL_INBOX_VIEW_TESTS_INBOX_VIEW_BENCH_H
#define SYSTEMS_INBOX_MAIL_INBOX_VIEW_TESTS_INBOX_VIEW_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/mail/inbox_view/inbox_view.h"
#include "systems/inbox/mail/messages/messages.h"
#include "systems/inbox/mail/replies/replies.h"

enum {
    INBOX_VIEW_BENCH_AREA = 1048576,
    INBOX_VIEW_BENCH_JOURNAL = 2097152,
    INBOX_VIEW_BENCH_START_S = 1769940000
};

typedef struct inbox_view_bench {
    evtest_kit kit;
    int64_t time_us;
} inbox_view_bench;

__attribute__((warn_unused_result)) bool inbox_view_bench_open(inbox_view_bench *bench);
void inbox_view_bench_reset(inbox_view_bench *bench);
__attribute__((warn_unused_result)) bool inbox_view_bench_step(inbox_view_bench *bench, uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool inbox_view_bench_step_stored(inbox_view_bench *bench, uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool inbox_view_bench_add_person(inbox_view_bench *bench, uint32_t person, const char *name, const char *email);
__attribute__((warn_unused_result)) bool inbox_view_bench_seed_owner(inbox_view_bench *bench, const char *email);
__attribute__((warn_unused_result)) bool inbox_view_bench_remove_person(inbox_view_bench *bench, uint32_t person);
__attribute__((warn_unused_result)) bool inbox_view_bench_receive_msg(inbox_view_bench *bench, uint8_t channel, uint8_t tag, uint32_t text_bytes);
__attribute__((warn_unused_result)) bool inbox_view_bench_last_reply(const inbox_view_bench *bench, call_reply *fixed, char *text, size_t cap);
__attribute__((warn_unused_result)) uint32_t inbox_view_bench_count_kind(const inbox_view_bench *bench, uint16_t kind);
__attribute__((warn_unused_result)) bool inbox_view_bench_reassemble_blob(const inbox_view_bench *bench, char *buf, size_t cap, uint32_t *len_out);
__attribute__((warn_unused_result)) const inbox_view_roles_book *inbox_view_bench_roles(const inbox_view_bench *bench);
__attribute__((warn_unused_result)) const inbox_view_access_book *inbox_view_bench_access(const inbox_view_bench *bench);
__attribute__((warn_unused_result)) const inbox_view_audit_book *inbox_view_bench_audit(const inbox_view_bench *bench);
__attribute__((warn_unused_result)) const mail_messages_book *inbox_view_bench_messages(const inbox_view_bench *bench);
__attribute__((warn_unused_result)) const mail_replies_book *inbox_view_bench_replies(const inbox_view_bench *bench);

#endif
