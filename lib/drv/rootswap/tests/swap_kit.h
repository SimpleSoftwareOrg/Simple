#ifndef LIB_DRV_ROOTSWAP_TESTS_SWAP_KIT_H
#define LIB_DRV_ROOTSWAP_TESTS_SWAP_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootswap/src/rootswap_internal.h"

enum { SWAP_KIT_TURNS = 200 };

typedef struct swap_kit_book {
    bool offered;
    bool refuses_the_place;
    bool has_no_room_aside;
    bool names_another;
    bool writes_late;
    bool does_not_fit;
    evhost_rc late;
    uint32_t settles_that_fail;
    uint32_t begins;
    uint32_t settles;
    uint32_t stops;
    int32_t code_at_start;
    uint32_t starts;
    bool held_at_start;
    uint32_t ends;
    bool begun;
    evhost_left left;
    rootswap_end end;
    char sentence[ROOT_HEARD_BYTES];
    uint64_t begun_ms;
    uint64_t settled_ms;
    uint32_t outside_calls_at_settle;
    uint32_t outside_calls_at_begin;
    uint64_t answers_at_begin;
    uint32_t keys_at_settle;
    uint64_t read_at_begin;
    uint64_t read_at_settle;
} swap_kit_book;

extern swap_kit_book swap_kit;

__attribute__((warn_unused_result)) bool swap_kit_starts(void);
__attribute__((warn_unused_result)) int32_t swap_kit_turns_until(uint32_t ends);
__attribute__((warn_unused_result)) int32_t swap_kit_turns(uint32_t turns);
__attribute__((warn_unused_result)) uint8_t swap_kit_running(void);
__attribute__((warn_unused_result)) uint32_t swap_kit_keys(void);

#endif
