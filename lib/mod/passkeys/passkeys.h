#ifndef LIB_MOD_PASSKEYS_PASSKEYS_H
#define LIB_MOD_PASSKEYS_PASSKEYS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/passkeys/catalog/passkeys_catalog.h"
#include "lib/mod/passkeys/catalog/passkeys_rules.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct passkeys_clock {
    uint32_t wake_s;
    uint32_t reserved;
} passkeys_clock;

typedef struct passkeys_state {
    passkeys_keys keys;
    passkeys_sessions sessions;
    passkeys_clock clock;
} passkeys_state;

_Static_assert(offsetof(passkeys_state, sessions) == sizeof(passkeys_keys), "the sessions follow the passkeys");
_Static_assert(sizeof(passkeys_state) == sizeof(passkeys_keys) + sizeof(passkeys_sessions) + 8, "the state is its three parts");

extern const ev_module passkeys_module;
extern const clockwake_probe passkeys_clock_probe;

__attribute__((warn_unused_result)) clockwake_need passkeys_need(const passkeys_sessions *sessions, int64_t time_us);
__attribute__((warn_unused_result)) clockwake_need passkeys_need_view(const ev_view *view, int64_t time_us);

#endif
