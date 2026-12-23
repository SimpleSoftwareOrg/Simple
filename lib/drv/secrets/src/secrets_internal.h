#ifndef LIB_DRV_SECRETS_SRC_SECRETS_INTERNAL_H
#define LIB_DRV_SECRETS_SRC_SECRETS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/secrets/secrets.h"

void secrets_wipe(void *memory, size_t bytes);
bool secrets_view_ok(core_str_t view);
bool secrets_same_host(core_str_t asked, core_str_t bound);
core_str_t secrets_none(void);
core_str_t secrets_taken_at(const secrets *store, core_str_t host, uint32_t position);
core_str_t secrets_giver(const secrets *store, core_str_t host);
bool secrets_outside(const secrets *store, core_str_t view);
bool secrets_rule_sends(const keybook_rule *rule, core_str_t host);
void secrets_drop_taken(secrets *store, const keybook_rule *rule);
const char *secrets_book_read(secrets *store);
core_str_t secrets_rule_value(const secrets *store, const keybook_rule *rule);
keybook_rc secrets_change_apply(keybook *book, const keybook_rule *rule, const secrets_change *change);
secrets_key_rc secrets_book_settle(secrets *store, const keybook_rule *rule, const secrets_change *change);
bool secrets_twin(const secrets *store, const keybook *book, const keybook_rule *rule);
bool secrets_withheld(const secrets *store, core_str_t name);
const keybook_rule *secrets_book_rule(const secrets *store, core_str_t name);
core_str_t secrets_book_for_host(const secrets *store, const keybook_rule *rule, core_str_t host);
secrets_held secrets_book_at(const secrets *store, core_str_t host, uint32_t *left);

#endif
