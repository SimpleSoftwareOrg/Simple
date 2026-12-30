#ifndef LIB_EDGE_DOORSIGN_TESTS_DOORSIGN_KIT_H
#define LIB_EDGE_DOORSIGN_TESTS_DOORSIGN_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/edge/doorsign/doorsign.h"
#include "lib/sim/passkeysim/passkeysim.h"

enum {
    DOORSIGN_KIT_ADA = 3,
    DOORSIGN_KIT_BEN = 4,
    DOORSIGN_KIT_KEY_SYNCED = 11,
    DOORSIGN_KIT_KEY_SINGLE = 12,
    DOORSIGN_KIT_KEY_BEN = 13,
    DOORSIGN_KIT_LAST_SESSION = 40,
    DOORSIGN_KIT_ACT = 900,
    DOORSIGN_KIT_REFERENCE = 77,
    DOORSIGN_KIT_TEXT_ROOM = 43,
    DOORSIGN_KIT_BODY_ROOM = 9000
};

enum { DOORSIGN_KIT_PHONE_SYNCED = 0, DOORSIGN_KIT_PHONE_SINGLE = 1, DOORSIGN_KIT_PHONE_BEN = 2 };

typedef struct doorsign_kit_world {
    passkeys_keys keys;
    people_members members;
    people_teams teams;
    passkeys_sessions sessions;
    acts_waiting acts;
    doortalk_numbers numbers;
    doorsign_setup setup;
    doortalk_request request;
    doorsign_memory memory;
    passkeysim phones;
    passkeysim_answer sent;
    uint8_t browser[DOORTALK_RANDOM_BYTES];
    uint8_t random[DOORTALK_RANDOM_BYTES];
    char body[DOORSIGN_KIT_BODY_ROOM];
    const char *user;
    bool words_fail;
} doorsign_kit_world;

extern const char doorsign_kit_sign_in[];
extern const char doorsign_kit_act[];
extern const char doorsign_kit_text[DOORSIGN_KIT_TEXT_ROOM];
extern const int64_t doorsign_kit_now;

__attribute__((warn_unused_result)) doorsign_kit_world *doorsign_kit_fresh(void);
__attribute__((warn_unused_result)) uint16_t doorsign_kit_begin(doorsign_kit_world *world, const char *body);
__attribute__((warn_unused_result)) passkeysim_code doorsign_kit_touch(doorsign_kit_world *world, size_t phone, passkeysim_fault fault);
void doorsign_kit_ask(doorsign_kit_world *world, const char *body, size_t phone);
void doorsign_kit_write_body(doorsign_kit_world *world);
__attribute__((warn_unused_result)) uint16_t doorsign_kit_send(doorsign_kit_world *world);
__attribute__((warn_unused_result)) uint16_t doorsign_kit_finish(doorsign_kit_world *world);
__attribute__((warn_unused_result)) bool doorsign_kit_answered(const doorsign_kit_world *world, const char *wanted);
__attribute__((warn_unused_result)) const doortalk_event *doorsign_kit_event(const doorsign_kit_world *world, size_t place, const ev_entry *entry);
__attribute__((warn_unused_result)) bool doorsign_kit_refused(const doorsign_kit_world *world, passkeys_refused wanted);

#endif
