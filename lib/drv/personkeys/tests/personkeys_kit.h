#ifndef LIB_DRV_PERSONKEYS_TESTS_PERSONKEYS_KIT_H
#define LIB_DRV_PERSONKEYS_TESTS_PERSONKEYS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/personkeys/personkeys.h"
#include "lib/sim/simfs/simfs.h"

enum {
    PERSONKEYS_KIT_IMAGE_BYTES = 32768,
    PERSONKEYS_KIT_BOOK_BYTES = sizeof(personkeys_book),
    PERSONKEYS_KIT_LIST_BYTES = sizeof(personkeys_list),
    PERSONKEYS_KIT_SEALED_BYTES = PERSONSEAL_ADDRESS_MOST + PERSONSEAL_ADDED_BYTES,
    PERSONKEYS_KIT_FIRST_ROW = 128,
    PERSONKEYS_KIT_ROW_BYTES = 264,
    PERSONKEYS_KIT_KEYS_PLACE = 8,
    PERSONKEYS_KIT_HEAD_BYTES = 48,
    PERSONKEYS_KIT_LAST_PLACE = 44,
    PERSONKEYS_KIT_DAY = 86400,
    PERSONKEYS_KIT_NOW = 20800 * PERSONKEYS_KIT_DAY
};

typedef struct personkeys_kit_image {
    size_t book_bytes;
    size_t list_bytes;
    uint8_t book[PERSONKEYS_KIT_IMAGE_BYTES];
    uint8_t list[PERSONKEYS_KIT_IMAGE_BYTES];
} personkeys_kit_image;

typedef struct personkeys_kit_text {
    personseal_label label;
    size_t length;
    uint8_t sealed[PERSONKEYS_KIT_SEALED_BYTES];
} personkeys_kit_text;

__attribute__((warn_unused_result)) personkeys *personkeys_kit_store(void);
__attribute__((warn_unused_result)) simfs_t *personkeys_kit_disk(void);
__attribute__((warn_unused_result)) personkeys_config personkeys_kit_config(void);
void personkeys_kit_random_fails(bool fails);

__attribute__((warn_unused_result)) bool personkeys_kit_empty_disk(void);
__attribute__((warn_unused_result)) bool personkeys_kit_fresh(void);
__attribute__((warn_unused_result)) personkeys_rc personkeys_kit_begin(void);
__attribute__((warn_unused_result)) personkeys_rc personkeys_kit_restart(void);
__attribute__((warn_unused_result)) bool personkeys_kit_fault(simfs_fault_kind_t kind, uint64_t step);

__attribute__((warn_unused_result)) bool personkeys_kit_look(personkeys_kit_image *image);
__attribute__((warn_unused_result)) bool personkeys_kit_same(const personkeys_kit_image *left, const personkeys_kit_image *right);
__attribute__((warn_unused_result)) bool personkeys_kit_put_book(const uint8_t *bytes, size_t length);
__attribute__((warn_unused_result)) bool personkeys_kit_put_list(const uint8_t *bytes, size_t length);
__attribute__((warn_unused_result)) bool personkeys_kit_remove(const char *name);
void personkeys_kit_sum(uint8_t *file, size_t length);
__attribute__((warn_unused_result)) bool personkeys_kit_holds(const void *memory, size_t length, core_str_t words);

__attribute__((warn_unused_result)) personkeys_owner personkeys_kit_person(uint32_t number);
__attribute__((warn_unused_result)) personkeys_owner personkeys_kit_invitation(uint32_t number);
__attribute__((warn_unused_result)) personkeys_owner personkeys_kit_waiting(uint32_t number);
__attribute__((warn_unused_result)) personkeys_owner personkeys_kit_installation(void);

__attribute__((warn_unused_result)) personkeys_rc personkeys_kit_seal(personkeys_owner owner, uint8_t text_sort, const char *words, personkeys_kit_text *text);
__attribute__((warn_unused_result)) personkeys_rc personkeys_kit_open(const personkeys_kit_text *text);
__attribute__((warn_unused_result)) bool personkeys_kit_reads(const personkeys_kit_text *text, const char *words);
__attribute__((warn_unused_result)) core_str_t personkeys_kit_opened(void);

#endif
