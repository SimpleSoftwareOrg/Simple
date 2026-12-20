#ifndef SYSTEMS_INBOX_MAIL_INBOX_ASK_INBOX_ASK_H
#define SYSTEMS_INBOX_MAIL_INBOX_ASK_INBOX_ASK_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"

enum {
    INBOX_ASK_ARENA_BYTES = 262144,
    INBOX_ASK_TEXT_BYTES = 4096,
    INBOX_ASK_SCRATCH_BYTES = 266240,
    INBOX_ASK_MARK_BATCH = 8
};

typedef struct inbox_ask_scratch {
    _Alignas(16) unsigned char arena[INBOX_ASK_ARENA_BYTES];
    char text[INBOX_ASK_TEXT_BYTES];
} inbox_ask_scratch;

_Static_assert(sizeof(inbox_ask_scratch) == INBOX_ASK_SCRATCH_BYTES, "inbox_ask_scratch is 266240 bytes");

extern const ev_module inbox_ask_module;

#endif
