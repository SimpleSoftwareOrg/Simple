#ifndef LIB_DRV_OUTSTORE_TESTS_OUTSTORE_KIT_H
#define LIB_DRV_OUTSTORE_TESTS_OUTSTORE_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/outstore/outstore.h"
#include "lib/sim/simfs/simfs.h"

enum {
    OUTSTORE_KIT_PROGRAMS = 2,
    OUTSTORE_KIT_FOLDERS = 3,
    OUTSTORE_KIT_INDEX = 2,
    OUTSTORE_KIT_ROOM_BYTES = 4096,
    OUTSTORE_KIT_HOUR = 496000,
    OUTSTORE_KIT_INDEX_FILES = 80,
    OUTSTORE_KIT_INDEX_BYTES = 100663296,
    OUTSTORE_KIT_STORE_FILES = 4096,
    OUTSTORE_KIT_STORE_BYTES = 1048576,
    OUTSTORE_KIT_EVENTS = 64
};

typedef void (*outstore_kit_hook_fn)(void *context);

typedef enum outstore_kit_event_kind {
    OUTSTORE_KIT_EV_REMOVE = 1
} outstore_kit_event_kind;

typedef struct outstore_kit_event {
    outstore_kit_event_kind kind;
    outbook_place place;
    outindex_digest digest;
    bool on_disk;
} outstore_kit_event;

void outstore_kit_reset(void);
outindex_rc outstore_kit_open_index(size_t program);
bool outstore_kit_init_store(size_t program, uint64_t memory_limit, uint64_t disk_limit);
bool outstore_kit_seed_abc(void);
outstore *outstore_kit_store(size_t program);
outindex *outstore_kit_index(size_t program);
uint8_t *outstore_kit_room(size_t program);

void outstore_kit_revive(size_t dead_program);
bool outstore_kit_fault(uint32_t folder, simfs_fault_kind_t kind, uint64_t arg);
uint64_t outstore_kit_steps(uint32_t folder);
simfs_t *outstore_kit_disk(uint32_t folder);
uint64_t outstore_kit_now(void);

void outstore_kit_hook_io(size_t program, uint32_t call_number, outstore_kit_hook_fn hook_fn, void *context);
void outstore_kit_hook_lock(size_t program, uint32_t call_number, outstore_kit_hook_fn hook_fn, void *context);
bool outstore_kit_hooked(void);

void outstore_kit_clear_events(void);
uint32_t outstore_kit_event_count(void);
outstore_kit_event outstore_kit_event_at(uint32_t index);

outindex_digest outstore_kit_digest(const void *bytes, size_t len);
outindex_digest outstore_kit_letter(char symbol);
void outstore_kit_hex(char text[OUTSTORE_NAME_BYTES], const outindex_digest *digest);
bool outstore_kit_has(outbook_place place, const outindex_digest *digest);
bool outstore_kit_has_name(uint32_t folder, const char *name);
bool outstore_kit_write_raw(outbook_place place, const outindex_digest *digest, core_str_t bytes);
bool outstore_kit_write_name(uint32_t folder, const char *name, core_str_t bytes);
bool outstore_kit_remove_raw(outbook_place place, const outindex_digest *digest);
size_t outstore_kit_read_raw(outbook_place place, const outindex_digest *digest, uint8_t *buffer, size_t cap);
size_t outstore_kit_read_name(uint32_t folder, const char *name, uint8_t *buffer, size_t cap);

bool outstore_kit_lock_free(size_t program);
bool outstore_kit_row_found(size_t program, const outindex_digest *key, outindex_result *result);
uint32_t outstore_kit_row_count(size_t program);
bool outstore_kit_digest_eq(const outindex_digest *first, const outindex_digest *second);
bool outstore_kit_state_eq(const char *memory_letters, const char *disk_letters);
bool outstore_kit_rows_eq(size_t program, const char *letters);

#endif
