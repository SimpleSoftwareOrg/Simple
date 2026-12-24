#ifndef LIB_MOD_PASSKEYS_CATALOG_PASSKEYS_RULES_H
#define LIB_MOD_PASSKEYS_CATALOG_PASSKEYS_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/passkeys/catalog/passkeys_catalog.h"

enum { PASSKEYS_SESSIONS_PER_PERSON = 16, PASSKEYS_SESSION_DAYS = 30, PASSKEYS_OWNER_LEAST = 2 };

typedef enum passkeys_answer {
    PASSKEYS_ALLOWED = 0,
    PASSKEYS_NEEDS_A_SECOND,
    PASSKEYS_HAS_NONE,
    PASSKEYS_IS_THE_LAST,
    PASSKEYS_NOT_THEIRS,
    PASSKEYS_ID_KNOWN,
    PASSKEYS_ID_UNREADABLE,
    PASSKEYS_PERSON_FULL,
    PASSKEYS_ALL_FULL
} passkeys_answer;

typedef enum passkeys_touch { PASSKEYS_TOUCH_ADDS = 1, PASSKEYS_TOUCH_OTHER } passkeys_touch;

typedef struct passkeys_holder {
    uint32_t person;
    bool owner;
} passkeys_holder;

typedef struct passkeys_id {
    const uint8_t *bytes;
    uint32_t length;
} passkeys_id;

uint32_t passkeys_keys_held(const passkeys_keys *keys);
const passkeys_key *passkeys_key_of(const passkeys_keys *keys, uint32_t key);
uint32_t passkeys_count_of(const passkeys_keys *keys, uint32_t person);
bool passkeys_needs_second(const passkeys_keys *keys, passkeys_holder holder);
passkeys_answer passkeys_may_touch(const passkeys_keys *keys, passkeys_holder holder, passkeys_touch touch);
passkeys_answer passkeys_may_add(const passkeys_keys *keys, uint32_t person, passkeys_id key_id);
passkeys_answer passkeys_may_remove(const passkeys_keys *keys, passkeys_holder holder, uint32_t key);
uint32_t passkeys_day_of(int64_t time_us);
uint32_t passkeys_refused_on(const passkeys_key *key, int64_t now_us);

uint32_t passkeys_sessions_held(const passkeys_sessions *sessions);
const passkeys_session *passkeys_session_of(const passkeys_sessions *sessions, uint32_t session);
uint32_t passkeys_sessions_of(const passkeys_sessions *sessions, uint32_t person);
bool passkeys_session_good(const passkeys_session *session, int64_t now_us);
int64_t passkeys_session_end(int64_t last_use_us);
passkeys_answer passkeys_may_open(const passkeys_sessions *sessions, uint32_t person);
passkeys_answer passkeys_may_end(const passkeys_sessions *sessions, uint32_t person, uint32_t session);
uint32_t passkeys_other_session(const passkeys_sessions *sessions, const passkeys_session *own, uint32_t index);

#endif
