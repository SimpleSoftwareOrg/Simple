#ifndef LIB_DRV_KEYSTORE_TESTS_KIT_H
#define LIB_DRV_KEYSTORE_TESTS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/keystore/keystore.h"
#include "lib/drv/keystore/tests/made_store.h"

enum { KIT_PICTURES = 64, KIT_KEY_ONE = 0, KIT_KEY_TWO = 1, KIT_KEY_THREE = 2 };

typedef struct kit_picture {
    int64_t at_utc;
    uint8_t state;
    uint8_t reserved[7];
    uint8_t held[KEYSTORE_KEYS];
    uint32_t version[KEYSTORE_KEYS];
} kit_picture;

typedef struct kit_seen {
    uint32_t count;
    uint32_t reserved;
    kit_picture pictures[KIT_PICTURES];
} kit_seen;

extern keystore kit_keystore;
extern made_store kit_made;
extern simclock_t kit_clock;
extern kit_seen kit_folded;
extern evhost kit_host;
extern const keybook_rule kit_rules[MADE_ENTRIES];
extern const char kit_value_one[];
extern const char kit_value_two[];

__attribute__((warn_unused_result)) bool keystore_kit_start(void);
__attribute__((warn_unused_result)) keystore_config keystore_kit_config(void);
__attribute__((warn_unused_result)) keystore_rc kit_fetch(const char *name, const char *host);
__attribute__((warn_unused_result)) core_str_t kit_fetched(void);
void kit_forget_fetched(void);
void keystore_kit_turn(void);
void kit_run_ms(uint64_t wait_ms);
__attribute__((warn_unused_result)) const kit_picture *keystore_kit_last(void);
__attribute__((warn_unused_result)) bool keystore_kit_driver_holds(const char *text);
__attribute__((warn_unused_result)) bool kit_logged(const char *text);

#endif
