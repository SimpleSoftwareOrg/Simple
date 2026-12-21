#ifndef SYSTEMS_INBOX_MAIL_MAIL_BRIDGE_MAIL_BRIDGE_H
#define SYSTEMS_INBOX_MAIL_MAIL_BRIDGE_MAIL_BRIDGE_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"

enum { MAIL_BRIDGE_PENDING_CAP = 32 };

typedef struct mail_bridge_pending {
    uint8_t message_id[MAIL_ID_BYTES];
    mail_receive_window window;
    uint8_t used;
    uint8_t ready;
    uint8_t reserved[6];
} mail_bridge_pending;

typedef struct mail_bridge_state {
    mail_bridge_pending pending[MAIL_BRIDGE_PENDING_CAP];
    uint32_t next;
} mail_bridge_state;

_Static_assert(sizeof(mail_bridge_pending) == 72, "mail_bridge_pending is 72 bytes");

extern const ev_module mail_bridge_module;

#endif
