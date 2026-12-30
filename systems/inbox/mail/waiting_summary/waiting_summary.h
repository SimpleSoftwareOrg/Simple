#ifndef SYSTEMS_INBOX_MAIL_WAITING_SUMMARY_WAITING_SUMMARY_H
#define SYSTEMS_INBOX_MAIL_WAITING_SUMMARY_WAITING_SUMMARY_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/mail/messages/messages.h"
#include "systems/inbox/mail/replies/replies.h"

enum { WAITING_SUMMARY_SCRATCH_BYTES = 4096 };

typedef struct waiting_summary_book {
    mail_waiting_summary emitted;
    uint8_t emitted_once;
    uint8_t reserved[7];
} waiting_summary_book;

typedef struct waiting_summary_state {
    waiting_summary_book book;
} waiting_summary_state;

_Static_assert(sizeof(waiting_summary_book) == 24, "waiting_summary_book is 24 bytes");
_Static_assert(sizeof(waiting_summary_state) == 24, "waiting_summary_state is 24 bytes");

extern const ev_module waiting_summary_module;

__attribute__((warn_unused_result)) mail_waiting_summary waiting_summary_compute(const mail_messages_book *messages, const mail_replies_book *replies);
__attribute__((warn_unused_result)) bool waiting_summary_same(const mail_waiting_summary *left, const mail_waiting_summary *right);

#endif
