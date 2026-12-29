#ifndef LIB_DRV_HTTPS_TESTS_STORE_KIT_H
#define LIB_DRV_HTTPS_TESTS_STORE_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/https/tests/fixture.h"
#include "lib/drv/keystore/tests/made_store.h"

extern keystore https_kit_store;
extern made_store https_kit_made;

__attribute__((warn_unused_result)) bool https_kit_start(const keybook_rule *rules, size_t count, const char *credentials);
__attribute__((warn_unused_result)) bool https_kit_nothing_held(const char *key);

#endif
