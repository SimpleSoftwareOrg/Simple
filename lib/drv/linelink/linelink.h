#ifndef LIB_DRV_LINELINK_LINELINK_H
#define LIB_DRV_LINELINK_LINELINK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/linelink/linewire.h"
#include "lib/drv/loop/drvport.h"
#include "lib/io/posix_unix/posix_unix.h"
#include "lib/mod/line/catalog/line_catalog.h"
#include "lib/mod/line/catalog/linebook_book.h"
#include "lib/rt/evhost/evhost.h"

enum {
    LINELINK_MODE = 0600,
    LINELINK_POLL_MS = 50,
    LINELINK_STALL_MS = 10000,
    LINELINK_SLOTS = LINE_CONNECTIONS + 1,
    LINELINK_RECVS = 4,
    LINELINK_SENDS = 32,
    LINELINK_EVENT_BYTES = LINE_TEXT_BYTES + LINE_TEXT_MOST
};

typedef struct linelink_kinds {
    uint16_t system;
    uint16_t opened;
    uint16_t came;
    uint16_t closed;
    uint16_t taken;
    uint16_t refused;
} linelink_kinds;

typedef struct linelink_config {
    evhost *host;
    ports_clock_t clock;
    const punix_sys_t *sys;
    void *sys_ctx;
    const char *path;
    linelink_kinds kinds;
} linelink_config;

typedef struct linelink_place {
    uint64_t asked;
    uint64_t opened;
    uint64_t heard;
    uint64_t told;
    uint64_t told_fault;
} linelink_place;

typedef struct linelink_slot {
    uint64_t next;
    uint64_t said;
    uint64_t moved_ms;
    uint64_t order;
    uint32_t connection;
    uint32_t read_off;
    uint32_t read_len;
    uint32_t send_off;
    uint32_t send_len;
    uint8_t doom;
    bool greets;
    bool repeats;
    unsigned char read[LINEWIRE_MOST];
    unsigned char send[LINEWIRE_MOST];
} linelink_slot;

typedef struct linelink {
    linelink_config config;
    punix_t listener;
    int32_t fds[LINELINK_SLOTS];
    int32_t wait_fds[LINELINK_SLOTS + 1];
    drv_inlet inlet;
    uint64_t now_ms;
    bool ready;
    bool more;
    uint16_t selector;
    uint64_t synced;
    uint64_t accepted;
    const linebook_state *book;
    linelink_place places[LINE_CONNECTIONS];
    linelink_slot slots[LINELINK_SLOTS];
    _Alignas(8) unsigned char held[LINELINK_EVENT_BYTES];
    _Alignas(8) unsigned char event[LINELINK_EVENT_BYTES];
} linelink;

__attribute__((warn_unused_result)) bool linelink_init(linelink *link, const linelink_config *config);
__attribute__((warn_unused_result)) drv linelink_driver(linelink *link);

#endif
