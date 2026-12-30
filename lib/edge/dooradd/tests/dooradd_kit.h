#ifndef LIB_EDGE_DOORADD_TESTS_DOORADD_KIT_H
#define LIB_EDGE_DOORADD_TESTS_DOORADD_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/edge/dooradd/dooradd.h"
#include "lib/sim/passkeysim/passkeysim.h"

enum {
    DOORADD_KIT_DIGEST_KEY = 7,
    DOORADD_KIT_OLDER_KEY = 6,
    DOORADD_KIT_FIRST_ACT = 500,
    DOORADD_KIT_BODY_ROOM = 9000,
    DOORADD_KIT_LOG_ROOM = 65536
};

typedef struct dooradd_kit_world {
    people_owners owners;
    people_members members;
    people_invites invites;
    passkeys_keys keys;
    passkeys_sessions sessions;
    acts_waiting acts;
    doortalk_numbers numbers;
    dooradd_setup setup;
    doortalk_request request;
    dooradd_memory memory;
    passkeysim phones;
    passkeysim_answer sent;
    uint8_t browser[DOORTALK_RANDOM_BYTES];
    uint8_t random[DOORTALK_RANDOM_BYTES];
    char signs[DOORADD_CODE_SIGNS + 1];
    char body[DOORADD_KIT_BODY_ROOM];
    unsigned char log[DOORADD_KIT_LOG_ROOM];
    size_t log_bytes;
    uint64_t next_act;
    uint32_t seals;
    bool seal_fails;
    bool version_moves;
    bool two_digests;
} dooradd_kit_world;

extern const int64_t dooradd_kit_now;
extern const char dooradd_kit_ada[];
extern const char dooradd_kit_cyd[];
extern const char dooradd_kit_ben[];

__attribute__((warn_unused_result)) dooradd_kit_world *dooradd_kit_fresh(void);
__attribute__((warn_unused_result)) dooradd_kit_world *dooradd_kit_same(void);
void dooradd_kit_random(dooradd_kit_world *world, uint8_t first);
__attribute__((warn_unused_result)) uint16_t dooradd_kit_begin(dooradd_kit_world *world, const char *body);
__attribute__((warn_unused_result)) uint16_t dooradd_kit_begin_code(dooradd_kit_world *world, const char *address, const char *signs);
__attribute__((warn_unused_result)) uint16_t dooradd_kit_begin_link(dooradd_kit_world *world);
__attribute__((warn_unused_result)) uint16_t dooradd_kit_invite(dooradd_kit_world *world, uint32_t person, const char *body);
__attribute__((warn_unused_result)) dooradd_code_answer dooradd_kit_code(dooradd_kit_world *world, const char *rescue);
__attribute__((warn_unused_result)) acts_open *dooradd_kit_yes(dooradd_kit_world *world);
__attribute__((warn_unused_result)) passkeysim_code dooradd_kit_make(dooradd_kit_world *world, size_t phone, passkeysim_fault fault);
__attribute__((warn_unused_result)) uint16_t dooradd_kit_finish(dooradd_kit_world *world, const char *name);
void dooradd_kit_fold(dooradd_kit_world *world);
void dooradd_kit_first_owner(dooradd_kit_world *world);
void dooradd_kit_ask_second(dooradd_kit_world *world);
void dooradd_kit_second(dooradd_kit_world *world, size_t phone);
void dooradd_kit_invited(dooradd_kit_world *world, const char *body, uint8_t random);
void dooradd_kit_bytes(const char *digits, uint8_t digest[PEOPLE_DIGEST_BYTES]);
__attribute__((warn_unused_result)) bool dooradd_kit_digest(const uint8_t digest[PEOPLE_DIGEST_BYTES], const char *wanted);
__attribute__((warn_unused_result)) bool dooradd_kit_answered(const dooradd_kit_world *world, const char *wanted);
__attribute__((warn_unused_result)) bool dooradd_kit_refused(const dooradd_kit_world *world, uint16_t status);
__attribute__((warn_unused_result)) bool dooradd_kit_logged(const dooradd_kit_world *world, core_str_t needle);
__attribute__((warn_unused_result)) const doortalk_event *dooradd_kit_event(const dooradd_kit_world *world, size_t place, const ev_entry *entry);

#endif
