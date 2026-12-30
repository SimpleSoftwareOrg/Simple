#ifndef LIB_DRV_SECRETS_TESTS_SECRETS_BOOK_KIT_H
#define LIB_DRV_SECRETS_TESTS_SECRETS_BOOK_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/secrets/secrets.h"
#include "lib/drv/secrets/tests/secrets_kit.h"
#include "lib/sim/simfs/simfs.h"

enum { BOOK_KIT_ALPHA = 7, BOOK_KIT_BETA = 2, BOOK_KIT_HOOK = 9, BOOK_KIT_GAMMA = 4 };

extern const char book_kit_credentials[];

__attribute__((warn_unused_result)) simfs_t *book_kit_disk(void);
__attribute__((warn_unused_result)) ports_kfs_t book_kit_dir(void);
__attribute__((warn_unused_result)) secrets_keys_config book_kit_config(void);
__attribute__((warn_unused_result)) bool book_kit_disk_clear(void);
__attribute__((warn_unused_result)) bool book_kit_disk_put(const void *bytes, size_t len);
__attribute__((warn_unused_result)) bool book_kit_disk_empty(void);
__attribute__((warn_unused_result)) bool book_kit_disk_take(uint8_t *bytes);
__attribute__((warn_unused_result)) secrets_rc book_kit_reopen(void);
__attribute__((warn_unused_result)) bool book_kit_fresh(void);
__attribute__((warn_unused_result)) secrets_key_rc secrets_book_kit_apply(secrets_key_kind kind, uint32_t number, const char *value);
__attribute__((warn_unused_result)) secrets_key_rc secrets_book_kit_set(uint32_t number, const char *value);
__attribute__((warn_unused_result)) const keybook_fact *book_kit_facts(void);
__attribute__((warn_unused_result)) const keybook_row *book_kit_row(const char *name);
__attribute__((warn_unused_result)) size_t book_kit_count(const char *needle);
__attribute__((warn_unused_result)) bool book_kit_scratch_zero(void);

#endif
