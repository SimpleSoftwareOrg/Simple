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
    MSERVE_PERSON_CONNECTIONS = 3,
    MSERVE_INBOX = 2,
    MSERVE_REQUEST_MS = 10000,
    MSERVE_ANSWER_MS = 10000,
    MSERVE_STALL_MS = 10000,
    MSERVE_STREAM_MS = 600000,
    MSERVE_RECEIVE_MS = 120000,
    MSERVE_STORE_MS = 60000,
    MSERVE_DRAIN_MS = 2000,
    MSERVE_LISTEN_MS = 50,
    MSERVE_POLL_MS = 10,
    MSERVE_TELLS = 3,
    MSERVE_OWED = 256,
    MSERVE_AGAIN_MS = 60000,
    MSERVE_TOLD_BYTES = UPLOAD_FINISHED_BYTES + UPLOAD_PARTS_MAX * UPLOAD_HASH_BYTES
};

enum { MSERVE_FATE_UNKNOWN = 0, MSERVE_FATE_USED = 1, MSERVE_FATE_ERASED = 2 };

typedef struct mserve_keys_ops {
    const signin_store *(*keys)(void *context);
} mserve_keys_ops;

typedef struct mserve_fate {
    const void *context;
    uint32_t (*look)(const void *context, const unsigned char *hash);
} mserve_fate;

typedef struct mserve_kinds {
    uint16_t system;
    uint16_t asked_kind;
    uint16_t sent_kind;
    uint16_t answer_kind;
    uint16_t serve_kind;
    uint16_t revoked_kind;
    uint16_t finished_kind;
    uint16_t sweep_kind;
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
    const mserve_keys_ops *keys_ops;
    void *keys_context;
    mserve_kinds kinds;
    media_store *media;
    const media_store *exports;
    mserve_fate fate;
    bool uploads;
    mserve_text page;
    mserve_text script;
} mserve_config;

typedef enum mserve_phase {
    MSERVE_FREE = 0,
    MSERVE_READING = 1,
    MSERVE_ASKING = 2,
    MSERVE_SENDING = 3,
    MSERVE_DRAINING = 4,
    MSERVE_RECEIVING = 5
} mserve_phase;

typedef struct mserve_stream {
    uint32_t permit;
    bool held;
    bool whole;
    uint64_t grant;
    uint64_t next;
    uint64_t left;
} mserve_stream;

typedef struct mserve_wish {
    uint64_t bytes;
    uint32_t case_id;
    uint8_t kind;
    uint8_t scope;
} mserve_wish;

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
    size_t received;
    const unsigned char *body;
    size_t body_len;
    mserve_stream stream;
    media_request request;
    mserve_wish wish;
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
    bool original;
    mbook_email email;
} mserve_flight;

typedef struct mserve_job {
    media_finish finish;
    media_stored stored;
    uint32_t cleared;
    uint8_t outcome;
    uint8_t tells;
    uint8_t wait;
    bool begun;
} mserve_job;

typedef struct mserve_file {
    unsigned char hash[UPLOAD_HASH_BYTES];
    bool failed;
} mserve_file;

typedef struct mserve {
    mserve_config config;
    uint64_t starts;
    uint32_t counter;
    uint32_t dropped;
    bool shut;
    mserve_flight flights[MSERVE_INBOX];
    mbook_permits permits;
    mbook_rates rates;
    mbook_uploads uploads;
    mserve_job jobs[MBOOK_UPLOADS];
    media_reap reap;
    uint64_t owed_at_ms;
    uint64_t reap_at_ms;
    uint32_t missed;
    uint32_t owed_count;
    bool owed_armed;
    bool reap_retry;
    bool reap_soon;
    bool list_failed;
    bool tidy_due;
    mserve_file owed[MSERVE_OWED];
    unsigned char told[MSERVE_TOLD_BYTES];
    media_work work;
    mserve_slot slots[MSERVE_CONNECTIONS];
} mserve;

__attribute__((warn_unused_result)) bool mserve_init(mserve *driver, const mserve_config *config);
__attribute__((warn_unused_result)) bool mserve_listen(mserve *driver, uint16_t *port);
__attribute__((warn_unused_result)) drv mserve_driver(mserve *driver);
__attribute__((warn_unused_result)) drv_open mserve_still_open(const mserve *driver);
void mserve_take_over(mserve *driver, drv_open left);
__attribute__((warn_unused_result)) uint32_t mserve_owed(const mserve *driver);

#endif
