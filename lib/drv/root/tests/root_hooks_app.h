#ifndef LIB_DRV_ROOT_TESTS_ROOT_HOOKS_APP_H
#define LIB_DRV_ROOT_TESTS_ROOT_HOOKS_APP_H

#include <stdint.h>

#include "lib/mod/hooks/catalog/hooks_catalog.h"
#include "lib/rt/evhost/evhost.h"

enum { ROOT_HOOKS_APP_SYSTEM = 1, ROOT_HOOKS_APP_KIND_HOOK = EV_SCOPE_KINDS, ROOT_HOOKS_APP_KIND_STORED };

typedef struct root_hooks_app_book {
    uint64_t hooks;
    uint64_t stored;
    hooks_received last_hook;
    uint64_t reserved;
} root_hooks_app_book;

__attribute__((warn_unused_result)) const ev_application *root_hooks_app_with_front(void);
void root_hooks_app_reset(void);
__attribute__((warn_unused_result)) const root_hooks_app_book *root_hooks_app_book_state(void);

#endif
