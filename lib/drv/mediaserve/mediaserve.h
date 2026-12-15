#ifndef LIB_DRV_MEDIASERVE_MEDIASERVE_H
#define LIB_DRV_MEDIASERVE_MEDIASERVE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"
#include "lib/drv/media/media.h"
#include "lib/drv/mediabook/mediabook.h"
#include "lib/io/posix_listen/posix_listen.h"
#include "lib/mod/upload/catalog/upload_catalog.h"

enum {
    MSERVE_CONNECTIONS = 4,
    MSERVE_INBOX = 2,
    MSERVE_REQUEST_MS = 10000,
    MSERVE_ANSWER_MS = 10000,
    MSERVE_STALL_MS = 10000,
    MSERVE_STREAM_MS = 600000,
    MSERVE_DRAIN_MS = 2000,
    MSERVE_LISTEN_MS = 50,
    MSERVE_POLL_MS = 10
};

typedef const signin_store *(*mserve_keys_fn)(void *context);

typedef struct mserve_kinds {
    uint16_t system;
    uint16_t asked_kind;
    uint16_t sent_kind;
    uint16_t answer_kind;
    uint16_t serve_kind;
    uint16_t revoked_kind;
} mserve_kinds;

typedef struct mserve_text {
    const unsigned char *bytes;
    size_t len;
} mserve_text;

typedef struct mserve_config {
    evhost *host;
    plis_t *listener;
    ports_clock_t mono;
    ports_wall_t wall;
    media_site site;
    mserve_keys_fn keys;
    void *keys_context;
    mserve_kinds kinds;
    const media_store *media;
    const media_store *exports;
    mserve_text page;
    mserve_text script;
} mserve_config;

typedef enum mserve_phase {
    MSERVE_FREE = 0,
    MSERVE_READING = 1,
    MSERVE_ASKING = 2,
    MSERVE_SENDING = 3,
    MSERVE_DRAINING = 4
} mserve_phase;

typedef struct mserve_stream {
    uint32_t permit;
    bool held;
    bool whole;
    uint64_t grant;
    uint64_t next;
    uint64_t left;
} mserve_stream;

typedef struct mserve_slot {
    uint64_t conn;
    uint64_t deadline_ms;
    uint64_t until_ms;
    mserve_phase phase;
    bool pushed;
    bool drain;
    bool blocked;
    size_t head_len;
    size_t head_sent;
    const unsigned char *body;
    size_t body_len;
    mserve_stream stream;
    media_request request;
    mbook_email email;
    unsigned char head[MEDIA_HEAD_BYTES_MAX];
    media_window window;
} mserve_slot;

typedef struct mserve_flight {
    uint64_t conn;
    uint64_t seq;
    uint16_t kind;
    bool used;
    bool seen;
    mbook_email email;
} mserve_flight;

typedef struct mserve {
    mserve_config config;
    uint64_t starts;
    uint32_t counter;
    uint32_t dropped;
    mserve_flight flights[MSERVE_INBOX];
    mbook_permits permits;
    mbook_rates rates;
    media_work work;
    mserve_slot slots[MSERVE_CONNECTIONS];
} mserve;

bool mserve_init(mserve *driver, const mserve_config *config);
bool mserve_listen(mserve *driver, uint16_t *port);
drv mserve_driver(mserve *driver);

#endif
