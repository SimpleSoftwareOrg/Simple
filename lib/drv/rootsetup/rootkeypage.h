#ifndef LIB_DRV_ROOTSETUP_ROOTKEYPAGE_H
#define LIB_DRV_ROOTSETUP_ROOTKEYPAGE_H

#include <stddef.h>

#include "lib/drv/keyserve/keyserve.h"
#include "lib/fmt/keybook/keybook.h"

typedef struct root_key_page {
    const keybook_rule *(*rules)(size_t *count);
    keyserve_asks asks;
    keyserve_events events;
    keyserve_text page;
    keyserve_text script;
    keyserve_text style;
    keyserve_screen screen;
    keyserve_text shell;
} root_key_page;

#endif
