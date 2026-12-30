#ifndef LIB_MOD_PASSKEYS_SRC_PASSKEYS_INNER_H
#define LIB_MOD_PASSKEYS_SRC_PASSKEYS_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/passkeys/passkeys.h"

__attribute__((warn_unused_result)) bool passkeys_removal_counts(const passkeys_keys *keys, const passkeys_removed *event);
__attribute__((warn_unused_result)) bool passkeys_opening_counts(const passkeys_sessions *sessions, const ev_head *head, const passkeys_session_opened *event);
__attribute__((warn_unused_result)) uint32_t passkeys_pushed_by(const passkeys_sessions *sessions, uint32_t person);
void passkeys_drop_session(passkeys_sessions *sessions, uint32_t session);

#endif
