#ifndef LIB_EDGE_DOORADD_DOORADD_H
#define LIB_EDGE_DOORADD_DOORADD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/edge/doorsign/doortalk.h"
#include "lib/edge/passkeycheck/passkeycheck.h"
#include "lib/fmt/personseal/personseal.h"
#include "lib/mod/acts/catalog/acts_catalog.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/mod/passkeys/catalog/passkeys_catalog.h"

enum {
    DOORADD_CODE_SIGNS = 8,
    DOORADD_CODE_MINUTES = 10,
    DOORADD_CODE_TRIES = 5,
    DOORADD_ACT_MINUTES = 10,
    DOORADD_DEVICE_MOST = 1200,
    DOORADD_ORIGIN_MOST = 300,
    DOORADD_MARKS_MOST = 2
};

typedef struct dooradd_mark_row {
    uint16_t number;
    uint8_t digest[PEOPLE_DIGEST_BYTES];
} dooradd_mark_row;

typedef struct dooradd_marks {
    size_t count;
    dooradd_mark_row rows[DOORADD_MARKS_MOST];
} dooradd_marks;

typedef bool (*dooradd_seal_fn)(void *context, personseal_label *label, core_str_t text, personseal_room *sealed);
typedef bool (*dooradd_open_fn)(void *context, const personseal_label *label, core_str_t sealed, personseal_room *text);
typedef bool (*dooradd_marks_fn)(void *context, core_str_t address, dooradd_marks *marks);

typedef struct dooradd_seals {
    dooradd_seal_fn seal;
    dooradd_open_fn open;
    dooradd_marks_fn marks;
    void *context;
} dooradd_seals;

typedef struct dooradd_setup {
    core_str_t address;
    core_str_t origin;
    const people_owners *owners;
    const people_members *members;
    const people_invites *invites;
    const passkeys_keys *keys;
    const passkeys_sessions *sessions;
    const acts_waiting *acts;
    dooradd_seals seals;
    doortalk_numbers *numbers;
} dooradd_setup;

typedef struct dooradd_text {
    char bytes[PEOPLE_ADDRESS_HELD_MOST];
    size_t size;
} dooradd_text;

typedef struct dooradd_code {
    int64_t until_us;
    uint64_t number;
    dooradd_text address;
    uint8_t address_digest[PEOPLE_DIGEST_BYTES];
    char signs[DOORADD_CODE_SIGNS];
    uint8_t wrong;
    bool rescue;
    bool alive;
} dooradd_code;

typedef struct dooradd_use_row {
    uint64_t number;
    uint64_t sort;
} dooradd_use_row;

typedef struct dooradd_given {
    uint32_t person;
    uint32_t person_added;
    uint32_t key;
    uint32_t invite;
    bool owner_made;
    size_t used_count;
    dooradd_use_row used[ACTS_OPEN_MOST + PEOPLE_INVITES_MOST];
} dooradd_given;

typedef struct dooradd_parts {
    uint8_t key_id[PASSKEYS_ID_MOST];
    uint8_t client[ACTS_CLIENT_MOST];
    uint8_t device[DOORADD_DEVICE_MOST];
    size_t key_id_bytes;
    size_t client_bytes;
    size_t device_bytes;
    core_str_t name;
    dooradd_text address;
    dooradd_text person_name;
    dooradd_text sealed_address;
    dooradd_text sealed_name;
    dooradd_text sealed_key_name;
} dooradd_parts;

typedef struct dooradd_now {
    dooradd_marks marks;
    passkeycheck_passkey made;
    uint8_t digest[PEOPLE_DIGEST_BYTES];
} dooradd_now;

typedef struct dooradd_memory {
    doortalk_table table;
    doortalk_work work;
    dooradd_parts parts;
    dooradd_now now;
    dooradd_code code;
    dooradd_given given;
    doortalk_result result;
} dooradd_memory;

typedef enum dooradd_code_answer {
    DOORADD_CODE_MADE = 0,
    DOORADD_NOT_NOW,
    DOORADD_HAS_AN_OWNER,
    DOORADD_NO_SUCH_OWNER
} dooradd_code_answer;

typedef struct dooradd_wish {
    core_str_t rescue;
    const uint8_t *random;
    int64_t now_us;
} dooradd_wish;

__attribute__((warn_unused_result)) dooradd_code_answer dooradd_code_make(const dooradd_setup *setup, const dooradd_wish *wish, dooradd_memory *memory,
                                                                          char signs[DOORADD_CODE_SIGNS + 1]);

void dooradd_invite(const dooradd_setup *setup, const doortalk_request *request, dooradd_memory *memory);
void dooradd_begin(const dooradd_setup *setup, const doortalk_request *request, dooradd_memory *memory);
void dooradd_finish(const dooradd_setup *setup, const doortalk_request *request, dooradd_memory *memory);
void dooradd_act_told(uint64_t act, doortalk_result *result);

#endif
