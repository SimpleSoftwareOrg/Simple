#ifndef LIB_DRV_SECRETS_SRC_SECRETS_INTERNAL_H
#define LIB_DRV_SECRETS_SRC_SECRETS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/secrets/secrets.h"

void secrets_wipe(void *memory, size_t bytes);
__attribute__((warn_unused_result)) bool secrets_view_ok(core_str_t view);
__attribute__((warn_unused_result)) bool secrets_same_host(core_str_t asked, core_str_t bound);
__attribute__((warn_unused_result)) core_str_t secrets_none(void);
__attribute__((warn_unused_result)) core_str_t secrets_taken_at(const secrets *store, core_str_t host, uint32_t position);
__attribute__((warn_unused_result)) core_str_t secrets_giver(const secrets *store, core_str_t host);
__attribute__((warn_unused_result)) bool secrets_outside(const secrets *store, core_str_t view);
__attribute__((warn_unused_result)) bool secrets_rule_sends(const keybook_rule *rule, core_str_t host);
void secrets_drop_taken(secrets *store, const keybook_rule *rule);
__attribute__((warn_unused_result)) const char *secrets_book_read(secrets *store);
__attribute__((warn_unused_result)) core_str_t secrets_rule_value(const secrets *store, const keybook_rule *rule);
__attribute__((warn_unused_result)) keybook_rc secrets_change_apply(keybook *book, const keybook_rule *rule, const secrets_change *change);
__attribute__((warn_unused_result)) secrets_key_rc secrets_book_settle(secrets *store, const keybook_rule *rule, const secrets_change *change);
__attribute__((warn_unused_result)) bool secrets_twin(const secrets *store, const keybook *book, const keybook_rule *rule);
__attribute__((warn_unused_result)) bool secrets_withheld(const secrets *store, core_str_t name);
__attribute__((warn_unused_result)) const keybook_rule *secrets_book_rule(const secrets *store, core_str_t name);
__attribute__((warn_unused_result)) core_str_t secrets_book_for_host(const secrets *store, const keybook_rule *rule, core_str_t host);
__attribute__((warn_unused_result)) secrets_held secrets_book_at(const secrets *store, core_str_t host, uint32_t *left);

#endif
