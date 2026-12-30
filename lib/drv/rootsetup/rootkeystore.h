#ifndef LIB_DRV_ROOTSETUP_ROOTKEYSTORE_H
#define LIB_DRV_ROOTSETUP_ROOTKEYSTORE_H

#include <stddef.h>

#include "lib/drv/keystore/keystore.h"
#include "lib/fmt/keybook/keybook.h"

typedef struct root_key_store {
    const keybook_rule *(*rules)(size_t *count);
    const char *folder;
    keystore_events events;
} root_key_store;

#endif
