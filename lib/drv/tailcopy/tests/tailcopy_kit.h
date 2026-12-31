#ifndef LIB_DRV_TAILCOPY_TESTS_TAILCOPY_KIT_H
#define LIB_DRV_TAILCOPY_TESTS_TAILCOPY_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/tailcopy/tailcopy.h"
#include "lib/sim/simfs/simfs.h"

enum {
    TAILCOPY_KIT_MACHINES = 3,
    TAILCOPY_KIT_SLOTS = 24,
    TAILCOPY_KIT_PATTERNS = 140,
    TAILCOPY_KIT_FILES = TAILCOPY_KIT_SLOTS + TAILCOPY_KIT_PATTERNS,
    TAILCOPY_KIT_BYTES = 131072,
    TAILCOPY_KIT_QUEUE = 2048,
    TAILCOPY_KIT_TOLD = 512,
    TAILCOPY_KIT_BOOK = 4100000,
    TAILCOPY_KIT_COPIES = 5,
    TAILCOPY_KIT_SET_BASE = 10
};

typedef struct tailcopy_kit_blob {
    const void *bytes;
    uint64_t len;
} tailcopy_kit_blob;

typedef struct tailcopy_kit_file {
    char path[TAILCOPY_NAME_MOST + 16];
    uint32_t length;
    int32_t folder;
    uint64_t number;
    uint64_t device;
    uint64_t visible;
    uint64_t synced;
    uint64_t pending_vis;
    uint64_t pending_sync;
    uint32_t data_slot;
    bool used;
    bool plain;
    bool pattern;
    bool removed_vis;
    bool removed_sync;
    bool existed_sync;
} tailcopy_kit_file;

typedef struct tailcopy_kit_disk {
    tailcopy_kit_file files[TAILCOPY_KIT_FILES];
    unsigned char data[TAILCOPY_KIT_SLOTS][TAILCOPY_KIT_BYTES];
    uint64_t next_number;
    uint64_t die_at;
    uint64_t steps;
    int64_t inside_ab;
    int64_t inside_ba;
    uint64_t folder_dev;
    uint64_t copies_dev;
    bool dead;
} tailcopy_kit_disk;

typedef struct tailcopy_kit_queued {
    unsigned char bytes[LISTFRAME_MOST_BYTES];
    uint32_t length;
    uint32_t from;
    uint32_t into;
} tailcopy_kit_queued;

typedef struct tailcopy_kit_note {
    uint32_t machine;
    tailcopy_says what;
    char name[TAILCOPY_NAME_MOST + 1];
    uint32_t length;
} tailcopy_kit_note;

typedef struct tailcopy_kit_send_ops {
    void (*on_send)(uint32_t from, uint32_t into, const listframe *frame);
} tailcopy_kit_send_ops;

typedef struct tailcopy_kit_world {
    tailcopy copies[TAILCOPY_KIT_MACHINES];
    tailcopy_kit_disk disks[TAILCOPY_KIT_MACHINES];
    simfs_t books[TAILCOPY_KIT_MACHINES];
    _Alignas(16) unsigned char storage[TAILCOPY_KIT_MACHINES][TAILCOPY_KIT_BOOK];
    tailcopy_kit_queued queue[TAILCOPY_KIT_QUEUE];
    uint32_t qhead;
    uint32_t qcount;
    tailcopy_kit_note told[TAILCOPY_KIT_TOLD];
    uint32_t told_count;
    tailcopy_kit_queued kept;
    uint64_t now_ms;
    uint32_t drop_seen;
    uint32_t refuse_drop;
    uint32_t keep_kind;
    uint32_t keep_from;
    bool keep_data;
    uint32_t sent_total;
    bool cut[TAILCOPY_KIT_MACHINES + 1][TAILCOPY_KIT_MACHINES + 1];
    bool double_all;
    bool has_kept;
    bool queue_full;
    bool write_bad;
    bool judge_bad;
    bool one_disk[TAILCOPY_KIT_MACHINES];
    uint32_t peers[TAILCOPY_KIT_MACHINES];
    bool custom_send[TAILCOPY_KIT_MACHINES];
    const tailcopy_kit_send_ops *on_send;
} tailcopy_kit_world;

extern const tailcopy_sys tailcopy_kit_sys;

void tailcopy_kit_reset(tailcopy_kit_world *world, uint32_t machines_mask);
__attribute__((warn_unused_result)) tailcopy_rc tailcopy_kit_start(tailcopy_kit_world *world, uint32_t machine);
void tailcopy_kit_connect_all(tailcopy_kit_world *world);
void tailcopy_kit_deliver(tailcopy_kit_world *world);
void tailcopy_kit_pass(tailcopy_kit_world *world, uint64_t span_ms);
void tailcopy_kit_jump(tailcopy_kit_world *world, uint64_t span_ms);
void tailcopy_kit_cut(tailcopy_kit_world *world, uint32_t first, uint32_t second, bool cut);

__attribute__((warn_unused_result)) bool tailcopy_kit_put(tailcopy_kit_disk *disk, int32_t folder, core_str_t path, tailcopy_kit_blob blob);
__attribute__((warn_unused_result)) bool tailcopy_kit_put_pat(tailcopy_kit_disk *disk, int32_t folder, core_str_t path, uint64_t size);
__attribute__((warn_unused_result)) bool tailcopy_kit_replace(tailcopy_kit_disk *disk, int32_t folder, core_str_t path, tailcopy_kit_blob blob);
__attribute__((warn_unused_result)) bool tailcopy_kit_cut_file(tailcopy_kit_disk *disk, int32_t folder, core_str_t path, uint64_t size);
__attribute__((warn_unused_result)) bool tailcopy_kit_erase(tailcopy_kit_disk *disk, int32_t folder, core_str_t path);
__attribute__((warn_unused_result)) bool tailcopy_kit_has(const tailcopy_kit_disk *disk, int32_t folder, core_str_t path);
__attribute__((warn_unused_result)) bool tailcopy_kit_equal(const tailcopy_kit_disk *disk, int32_t folder, core_str_t path, tailcopy_kit_blob blob);
__attribute__((warn_unused_result)) bool tailcopy_kit_equal_pat(const tailcopy_kit_disk *disk, int32_t folder, core_str_t path, uint64_t size);
void tailcopy_kit_revive(tailcopy_kit_disk *disk);
__attribute__((warn_unused_result)) uint32_t tailcopy_kit_count_told(const tailcopy_kit_world *world, uint32_t machine, tailcopy_says what);
void tailcopy_kit_replay(tailcopy_kit_world *world);

#endif
