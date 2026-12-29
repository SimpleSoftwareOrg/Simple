#ifndef LIB_DRV_USEKEY_TESTS_USEKEY_KIT_H
#define LIB_DRV_USEKEY_TESTS_USEKEY_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/usekey/usekey.h"

enum {
    USEKEY_KIT_APPLICATION = 3,
    USEKEY_KIT_BUILD = 41,
    USEKEY_KIT_KEYS = 8,
    USEKEY_KIT_MIDNIGHT = 1798070400,
    USEKEY_KIT_DAY = 20811,
    USEKEY_KIT_JOURNAL_BYTES = 65536
};

typedef struct usekey_kit_key {
    uint32_t day;
    char hex[USEMARK_KEY_BYTES * 2 + 1];
    uint8_t reserved[3];
} usekey_kit_key;

typedef struct usekey_kit {
    usekey key;
    const char *answer;
    size_t piece;
    uint64_t lives;
    size_t held;
    size_t answer_given;
    size_t took_given;
    size_t journal_bytes;
    usekey_place place;
    uint32_t turns;
    uint32_t tries;
    uint32_t closes;
    uint32_t sends;
    uint32_t receives;
    uint32_t told;
    uint32_t lines_said;
    uint32_t filled;
    uint32_t got;
    uint32_t key_count;
    uint32_t waiting_count;
    uint32_t ready_count;
    uint32_t waiting[USEKEY_KIT_KEYS];
    usekey_kit_key keys[USEKEY_KIT_KEYS];
    bool is_there;
    bool takes;
    bool answers;
    bool is_ours;
    bool answers_late;
    bool waits_after_send;
    bool random_fails;
    bool is_connected;
    bool has_sent;
    char line[USEKEY_LINE_BYTES];
    char journal[USEKEY_KIT_JOURNAL_BYTES];
    uint8_t reserved[3];
} usekey_kit;

void usekey_kit_open(usekey_kit *kit);
__attribute__((warn_unused_result)) usekey_settings usekey_kit_settings(usekey_kit *kit);
void usekey_kit_turn(usekey_kit *kit, int64_t utc_s);
__attribute__((warn_unused_result)) uint8_t usekey_kit_ticket(usekey_kit *kit, uint8_t word, char text[USEMARK_TICKET_SIGNS + 1]);
__attribute__((warn_unused_result)) bool usekey_kit_gate_opens(const usekey_kit *kit, const char *ticket, int64_t utc_s);
void usekey_kit_gate_dies(usekey_kit *kit);
__attribute__((warn_unused_result)) const char *usekey_kit_day_hex(const usekey_kit *kit, uint32_t day);
__attribute__((warn_unused_result)) bool usekey_kit_is_zero(const void *bytes, size_t size);
__attribute__((warn_unused_result)) bool usekey_kit_has_bytes(const void *haystack, size_t size, const void *needle, size_t length);
__attribute__((warn_unused_result)) bool usekey_kit_has_text(const usekey_kit *kit, const char *needle);
__attribute__((warn_unused_result)) bool usekey_kit_has_key_bytes(const usekey_kit *kit, uint32_t number);
void usekey_kit_fill_pattern(uint32_t number, uint8_t out[USEMARK_KEY_BYTES]);

#endif
