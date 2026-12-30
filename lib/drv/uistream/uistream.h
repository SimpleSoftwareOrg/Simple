#ifndef LIB_DRV_UISTREAM_UISTREAM_H
#define LIB_DRV_UISTREAM_UISTREAM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"
#include "lib/io/posix_unix/posix_unix.h"
#include "lib/mod/ui/catalog/ui_catalog.h"
#include "lib/rt/evhost/evhost.h"

enum {
    UISTREAM_READ_BYTES = UI_LINE_MAX + 1,
    UISTREAM_UNIT_ROOM = UI_OUT_LINE_MAX + 1,
    UISTREAM_EVENT_BYTES = UI_ACTION_BYTES + UI_LINE_MAX,
    UISTREAM_POLL_MS = 50,
    UISTREAM_RECVS = 4,
    UISTREAM_SENDS = 4,
    UISTREAM_CONN_SHIFT = 32,
    UISTREAM_LIVE_MS = 250,
    UISTREAM_UNITS = 2048,
    UISTREAM_SEND_BYTES = 2 * UI_QUEUE_BYTES,
    UISTREAM_VIEWER_LAST = (1 << UI_WAY_SHIFT) - 1,
    UISTREAM_NEWLINE = '\n'
};

_Static_assert(UI_MAX_CONN <= PUNIX_MAX_CONN, "every stream slot is a socket slot");

typedef enum uistream_op { UISTREAM_REFRESH = 1, UISTREAM_NEXT, UISTREAM_RESET, UISTREAM_SKIPPED } uistream_op;

typedef enum uistream_said { UISTREAM_NONE = 0, UISTREAM_UNIT, UISTREAM_ROOM } uistream_said;

typedef enum uistream_phase { UISTREAM_FREE = 0, UISTREAM_OPEN, UISTREAM_NOTICE } uistream_phase;

typedef struct uistream_ask {
    uistream_op verb;
    uistream_said said;
    uint32_t slot;
    uint32_t skipped;
    const void *state;
    uint32_t bytes;
    uint32_t room;
    char *unit;
    uint32_t unit_cap;
    uint32_t unit_len;
} uistream_ask;

typedef struct uistream_screens_ops {
    void (*ask)(void *context, uistream_ask *ask);
} uistream_screens_ops;

typedef struct uistream_screens {
    void *context;
    const uistream_screens_ops *ops;
} uistream_screens;

typedef enum uistream_way { UISTREAM_RECEIVED = 1, UISTREAM_SENT } uistream_way;

typedef struct uistream_note {
    uint64_t conn;
    uint64_t number;
    const unsigned char *line;
    uint32_t len;
    uistream_way way;
} uistream_note;

typedef struct uistream_watch {
    void *context;
    void (*noted)(void *context, const uistream_note *note);
    bool (*moved)(void *context);
} uistream_watch;

typedef struct uistream_who {
    uint32_t person;
    uint32_t session;
    uint32_t how;
} uistream_who;

typedef struct uistream_viewer {
    void *context;
    uistream_who (*person)(void *context, uint32_t slot);
} uistream_viewer;

typedef struct uistream_kinds {
    uint16_t system;
    uint16_t opened;
    uint16_t action;
    uint16_t closed;
    uint16_t viewer;
} uistream_kinds;

typedef struct uistream_config {
    evhost *host;
    ports_clock_t mono;
    const punix_sys_t *sys;
    void *sys_ctx;
    const char *path;
    uint32_t mode;
    uistream_kinds kinds;
    const char *selector;
    uistream_screens screens;
    uistream_watch watch;
    uistream_viewer viewer;
} uistream_config;

typedef struct uistream_slot {
    uint64_t conn;
    uistream_who who;
    uint64_t sent;
    uint64_t drain_ms;
    uint64_t stale_ms;
    uint64_t lines_in;
    uint64_t units_out;
    uint32_t phase;
    uint32_t stale;
    uint32_t reason;
    uint32_t skipped;
    uint32_t drop_bytes;
    uint32_t read_len;
    uint32_t send_start;
    uint32_t send_off;
    uint32_t send_len;
    uint8_t read[UISTREAM_READ_BYTES];
    uint32_t unit_count;
    uint32_t unit_lens[UISTREAM_UNITS];
    uint8_t send[UISTREAM_SEND_BYTES];
} uistream_slot;

typedef struct uistream {
    uistream_config config;
    punix_t listener;
    int32_t fds[UI_MAX_CONN];
    int32_t wait_fds[UI_MAX_CONN + 1];
    drv_inlet inlet;
    uint64_t starts;
    uint64_t synced;
    uint64_t now_ms;
    uint64_t drawn_ms;
    uint32_t counter;
    uint32_t viewers;
    uint16_t selector;
    bool drawn;
    bool live;
    uistream_slot slots[UI_MAX_CONN];
    _Alignas(8) unsigned char held[UISTREAM_EVENT_BYTES];
    _Alignas(8) unsigned char event[UISTREAM_EVENT_BYTES];
    char unit[UISTREAM_UNIT_ROOM];
} uistream;

__attribute__((warn_unused_result)) bool uistream_init(uistream *stream, const uistream_config *config);
__attribute__((warn_unused_result)) drv uistream_driver(uistream *stream);
__attribute__((warn_unused_result)) const drv_inlet *uistream_inlet(const uistream *stream);
__attribute__((warn_unused_result)) const uistream_slot *uistream_slot_of(const uistream *stream, uint32_t slot);

#endif
