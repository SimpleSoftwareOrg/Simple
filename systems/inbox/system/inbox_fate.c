#include <stddef.h>

#include "systems/inbox/mail/messages/messages.h"
#include "systems/inbox/mail/replies/replies.h"
#include "systems/inbox/system/inbox_system.h"

uint32_t inbox_blob_fate(const void *context, const unsigned char *hash) {
    const ev_system *system = context;
    if (system == NULL) return MAIL_FATE_UNKNOWN;
    const ev_instance *mail = system->subsystems[INBOX_MAIL_SLOT - 1].instances;
    const messages_state *messages = mail[INBOX_MAIL_MESSAGES_AT].state;
    const replies_state *replies = mail[INBOX_MAIL_REPLIES_AT].state;
    if (messages == NULL || replies == NULL) return MAIL_FATE_UNKNOWN;
    const uint32_t msg_fate = mail_messages_blob_fate(&messages->book, hash);
    const uint32_t rep_fate = mail_replies_blob_fate(&replies->book, hash);
    if (msg_fate == MAIL_FATE_PRESENT || rep_fate == MAIL_FATE_PRESENT) return MAIL_FATE_PRESENT;
    if (msg_fate == MAIL_FATE_REMOVED || rep_fate == MAIL_FATE_REMOVED) return MAIL_FATE_REMOVED;
    return MAIL_FATE_UNKNOWN;
}
