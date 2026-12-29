#ifndef LIB_RT_EVSAVED_SRC_EVSAVED_INTERNAL_H
#define LIB_RT_EVSAVED_SRC_EVSAVED_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evsaved/evsaved.h"

enum {
    EVSAVED_ALIGN = 8,
    EVSAVED_MAGIC_BYTES = 8,
    EVSAVED_VERSION_AT = 8,
    EVSAVED_HEAD_SIZE_AT = 12,
    EVSAVED_OFFSET_AT = 16,
    EVSAVED_GROUP_AT = 24,
    EVSAVED_GROUP_CRC_AT = 32,
    EVSAVED_PARTS_AT = 36,
    EVSAVED_RECORDS_AT = 40,
    EVSAVED_KEY_AT = 48,
    EVSAVED_ZERO_AT = 80,
    EVSAVED_HEAD_CRC_AT = 124,
    EVSAVED_LENGTH_AT = 48,
    EVSAVED_INDEX_AT = 56,
    EVSAVED_PART_ZERO_AT = 60,
    EVSAVED_END_SIZE_AT = 8,
    EVSAVED_END_PARTS_AT = 16,
    EVSAVED_END_HEAD_CRC_AT = 20,
    EVSAVED_END_ZERO_AT = 24,
    EVSAVED_END_CRC_AT = 28
};

typedef struct evsaved_look {
    evsaved_head head;
    uint64_t size;
    uint32_t head_crc;
    bool whole;
    bool fits;
} evsaved_look;

typedef struct evsaved_entry {
    uint32_t count;
    uint32_t body;
    char name[EVSAVED_NAME_MOST + 1];
} evsaved_entry;

__attribute__((warn_unused_result)) uint32_t evsaved_load32(const unsigned char *bytes);
__attribute__((warn_unused_result)) uint64_t evsaved_load64(const unsigned char *bytes);
void evsaved_store32(unsigned char *bytes, uint32_t value);
void evsaved_store64(unsigned char *bytes, uint64_t value);
__attribute__((warn_unused_result)) uint32_t evsaved_round8(uint32_t value);
__attribute__((warn_unused_result)) bool evsaved_all_zero(const unsigned char *bytes, uint32_t from, uint32_t until);
__attribute__((warn_unused_result)) bool evsaved_name_sound(core_str_t name);
__attribute__((warn_unused_result)) core_str_t evsaved_file_name(uint32_t file);
__attribute__((warn_unused_result)) evsaved_rc evsaved_rc_of(ports_kfs_err_t err);
__attribute__((warn_unused_result)) uint32_t evsaved_chain(uint32_t before, unsigned char *bytes, uint32_t count);

void evsaved_head_put(unsigned char *window, const evsaved_head *head);
__attribute__((warn_unused_result)) bool evsaved_head_read(const unsigned char *window, evsaved_look *look);
void evsaved_end_put(unsigned char *window, uint64_t size, uint32_t parts, uint32_t head_crc);
__attribute__((warn_unused_result)) bool evsaved_end_read(const unsigned char *window, const evsaved_look *look);

__attribute__((warn_unused_result)) bool evsaved_exact(const evsaved *saved, uint32_t file, uint64_t place, uint32_t count);
__attribute__((warn_unused_result)) bool evsaved_entry_read(const evsaved *saved, const evsaved_reading *reading, evsaved_entry *entry);
__attribute__((warn_unused_result)) bool evsaved_body_read(const evsaved *saved, evsaved_reading *reading, const evsaved_entry *entry, unsigned char *into);

#endif
