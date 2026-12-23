#ifndef SYSTEMS_FACTORY_WORK_RUN_CATALOG_RECORDS_RUN_FOLLOW_RECORDS_H
#define SYSTEMS_FACTORY_WORK_RUN_CATALOG_RECORDS_RUN_FOLLOW_RECORDS_H

#include <stddef.h>
#include <stdint.h>

enum {
    RUN_AGAIN_ASKED_BYTES = 56,
    RUN_FOLLOWS_BYTES = 96,
    RUN_CLONE_CHECK_BYTES = 48,
    RUN_FOLLOW_HASH_BYTES = 32,
    RUN_FOLLOW_HEX = 40,
    RUN_NOTE_MAX = 2048,
    RUN_TRIES_MAX = 3,
    RUN_AGAIN_ASKED_RESERVED = 5,
    RUN_CLONE_CHECK_RESERVED = 4
};

typedef struct run_again_asked {
    uint64_t call_seq;
    uint64_t run_id;
    uint16_t note_bytes;
    uint8_t source;
    uint8_t reserved[RUN_AGAIN_ASKED_RESERVED];
    uint8_t patch[RUN_FOLLOW_HASH_BYTES];
} run_again_asked;

typedef struct run_follows {
    uint64_t run_id;
    uint64_t parent;
    uint32_t patch_bytes;
    uint16_t note_bytes;
    uint8_t tries;
    uint8_t reserved;
    char base[RUN_FOLLOW_HEX];
    uint8_t patch[RUN_FOLLOW_HASH_BYTES];
} run_follows;

typedef struct run_clone_check {
    uint64_t run_id;
    uint32_t patch_bytes;
    uint8_t reserved[RUN_CLONE_CHECK_RESERVED];
    uint8_t patch[RUN_FOLLOW_HASH_BYTES];
} run_clone_check;

_Static_assert(sizeof(run_again_asked) == RUN_AGAIN_ASKED_BYTES, "run.again.asked is 56 bytes");
_Static_assert(offsetof(run_again_asked, note_bytes) == 16, "run.again.asked.note_bytes at 16");
_Static_assert(offsetof(run_again_asked, source) == 18, "run.again.asked.source at 18");
_Static_assert(offsetof(run_again_asked, reserved) == 19, "run.again.asked.reserved at 19");
_Static_assert(offsetof(run_again_asked, patch) == 24, "run.again.asked.patch at 24");
_Static_assert(sizeof(run_follows) == RUN_FOLLOWS_BYTES, "run.follows is 96 bytes");
_Static_assert(offsetof(run_follows, note_bytes) == 20, "run.follows.note_bytes at 20");
_Static_assert(offsetof(run_follows, tries) == 22, "run.follows.tries at 22");
_Static_assert(offsetof(run_follows, base) == 24, "run.follows.base at 24");
_Static_assert(offsetof(run_follows, patch) == 64, "run.follows.patch at 64");
_Static_assert(sizeof(run_clone_check) == RUN_CLONE_CHECK_BYTES, "run.clone.check is 48 bytes");
_Static_assert(offsetof(run_clone_check, reserved) == 12, "run.clone.check.reserved at 12");
_Static_assert(offsetof(run_clone_check, patch) == 16, "run.clone.check.patch at 16");

#endif
