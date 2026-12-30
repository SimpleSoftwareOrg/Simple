#ifndef SYSTEMS_INBOX_SYSTEM_INBOX_SYSTEM_H
#define SYSTEMS_INBOX_SYSTEM_INBOX_SYSTEM_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    INBOX_SYSTEM_NUMBER = 8,
    INBOX_MAIL_SLOT = 1,
    INBOX_MAIL_INSTANCES = 11,
    INBOX_MAIL_MESSAGES_AT = 0,
    INBOX_MAIL_REPLIES_AT = 1,
    INBOX_SOURCES_SLOT = 2,
    INBOX_SOURCES_INSTANCES = 11,
    INBOX_INPUT_COUNT = 39,
    INBOX_OUTLET_COUNT = 25,
    INBOX_STEP_BYTES = 4194304,
    INBOX_INBOX_BYTES = 196608,
    INBOX_INBOX_INPUTS = 8,
    INBOX_SCRATCH_BYTES = 266240
};

extern const ev_system inbox_system;

__attribute__((warn_unused_result)) uint32_t inbox_blob_fate(const void *context, const unsigned char *hash);

#endif
