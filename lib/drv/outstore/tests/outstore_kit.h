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

typedef struct outstore_kit_hook_ops {
    void (*run)(void *context);
} outstore_kit_hook_ops;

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
__attribute__((warn_unused_result)) outindex_rc outstore_kit_open_index(size_t program);
__attribute__((warn_unused_result)) bool outstore_kit_init_store(size_t program, uint64_t memory_limit, uint64_t disk_limit);
__attribute__((warn_unused_result)) bool outstore_kit_seed_abc(void);
__attribute__((warn_unused_result)) outstore *outstore_kit_store(size_t program);
__attribute__((warn_unused_result)) outindex *outstore_kit_index(size_t program);
__attribute__((warn_unused_result)) uint8_t *outstore_kit_room(size_t program);

void outstore_kit_revive(size_t dead_program);
__attribute__((warn_unused_result)) bool outstore_kit_fault(uint32_t folder, simfs_fault_kind_t kind, uint64_t arg);
__attribute__((warn_unused_result)) uint64_t outstore_kit_steps(uint32_t folder);
__attribute__((warn_unused_result)) simfs_t *outstore_kit_disk(uint32_t folder);
__attribute__((warn_unused_result)) uint64_t outstore_kit_now(void);

void outstore_kit_hook_io(size_t program, uint32_t call_number, const outstore_kit_hook_ops *hook_ops, void *context);
void outstore_kit_hook_lock(size_t program, uint32_t call_number, const outstore_kit_hook_ops *hook_ops, void *context);
__attribute__((warn_unused_result)) bool outstore_kit_hooked(void);

void outstore_kit_clear_events(void);
__attribute__((warn_unused_result)) uint32_t outstore_kit_event_count(void);
__attribute__((warn_unused_result)) outstore_kit_event outstore_kit_event_at(uint32_t index);

__attribute__((warn_unused_result)) outindex_digest outstore_kit_digest(const void *bytes, size_t len);
__attribute__((warn_unused_result)) outindex_digest outstore_kit_letter(char symbol);
void outstore_kit_hex(char text[OUTSTORE_NAME_BYTES], const outindex_digest *digest);
__attribute__((warn_unused_result)) bool outstore_kit_has(outbook_place place, const outindex_digest *digest);
__attribute__((warn_unused_result)) bool outstore_kit_has_name(uint32_t folder, const char *name);
__attribute__((warn_unused_result)) bool outstore_kit_write_raw(outbook_place place, const outindex_digest *digest, core_str_t bytes);
__attribute__((warn_unused_result)) bool outstore_kit_write_name(uint32_t folder, const char *name, core_str_t bytes);
__attribute__((warn_unused_result)) bool outstore_kit_remove_raw(outbook_place place, const outindex_digest *digest);
__attribute__((warn_unused_result)) size_t outstore_kit_read_raw(outbook_place place, const outindex_digest *digest, uint8_t *buffer, size_t cap);
__attribute__((warn_unused_result)) size_t outstore_kit_read_name(uint32_t folder, const char *name, uint8_t *buffer, size_t cap);

__attribute__((warn_unused_result)) bool outstore_kit_lock_free(size_t program);
__attribute__((warn_unused_result)) bool outstore_kit_row_found(size_t program, const outindex_digest *key, outindex_result *result);
__attribute__((warn_unused_result)) uint32_t outstore_kit_row_count(size_t program);
__attribute__((warn_unused_result)) bool outstore_kit_digest_eq(const outindex_digest *first, const outindex_digest *second);
__attribute__((warn_unused_result)) bool outstore_kit_state_eq(const char *memory_letters, const char *disk_letters);
__attribute__((warn_unused_result)) bool outstore_kit_rows_eq(size_t program, const char *letters);

#endif
