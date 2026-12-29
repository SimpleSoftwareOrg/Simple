#ifndef LIB_DS_SLOTPICK_SLOTPICK_H
#define LIB_DS_SLOTPICK_SLOTPICK_H

#include <stdbool.h>
#include <stdint.h>

enum { SLOTPICK_SLOTS = 16, SLOTPICK_NO_SLOT = SLOTPICK_SLOTS, SLOTPICK_DIGEST_BYTES = 32, SLOTPICK_FREE_S = 60, SLOTPICK_KEEP_S = 3600 };

typedef struct slotpick_digest {
    uint8_t bytes[SLOTPICK_DIGEST_BYTES];
} slotpick_digest;

typedef struct slotpick_slot {
    uint64_t project;
    slotpick_digest engine;
    slotpick_digest tree;
    uint32_t modes;
    uint32_t trust_group;
    uint64_t used_s;
    bool busy;
} slotpick_slot;

typedef struct slotpick_table {
    const slotpick_slot *slots;
    uint32_t count;
} slotpick_table;

typedef enum slotpick_use { SLOTPICK_LANDING = 0, SLOTPICK_LOOK } slotpick_use;

typedef struct slotpick_question {
    uint64_t project;
    slotpick_digest engine;
    slotpick_digest tree;
    uint32_t modes;
    uint32_t trust_group;
    uint64_t now_s;
    slotpick_use use;
    bool room;
    uint32_t differ[SLOTPICK_SLOTS];
} slotpick_question;

typedef enum slotpick_kind { SLOTPICK_WAIT = 0, SLOTPICK_TAKE, SLOTPICK_NEW } slotpick_kind;

typedef enum slotpick_reason {
    SLOTPICK_NO_REASON = 0,
    SLOTPICK_OWN_PROJECT,
    SLOTPICK_OTHER_MODES,
    SLOTPICK_OTHER_PROJECT,
    SLOTPICK_FOR_LANDING,
    SLOTPICK_NO_WARM_ONE,
    SLOTPICK_ALL_BUSY,
    SLOTPICK_KEPT_FOR_OTHERS,
    SLOTPICK_NONE_FITS,
    SLOTPICK_TOO_MANY
} slotpick_reason;

typedef struct slotpick_answer {
    slotpick_kind kind;
    slotpick_reason reason;
    uint32_t slot;
} slotpick_answer;

__attribute__((warn_unused_result)) slotpick_answer slotpick_choose(const slotpick_table *table, const slotpick_question *question);

#endif
