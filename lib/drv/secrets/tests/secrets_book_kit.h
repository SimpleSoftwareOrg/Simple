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

simfs_t *book_kit_disk(void);
ports_kfs_t book_kit_dir(void);
secrets_keys_config book_kit_config(void);
bool book_kit_disk_clear(void);
bool book_kit_disk_put(const void *bytes, size_t len);
bool book_kit_disk_empty(void);
bool book_kit_disk_take(uint8_t *bytes);
secrets_rc book_kit_reopen(void);
bool book_kit_fresh(void);
secrets_key_rc book_kit_apply(secrets_key_kind kind, uint32_t number, const char *value);
secrets_key_rc book_kit_set(uint32_t number, const char *value);
const keybook_fact *book_kit_facts(void);
const keybook_row *book_kit_row(const char *name);
size_t book_kit_count(const char *needle);
bool book_kit_scratch_zero(void);

#endif
