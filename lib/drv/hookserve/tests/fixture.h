#ifndef LIB_DRV_HOOKSERVE_TESTS_FIXTURE_H
#define LIB_DRV_HOOKSERVE_TESTS_FIXTURE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/drv/blobs/blobs.h"
#include "lib/drv/hookserve/hookserve.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/mod/hooks/catalog/hooks_catalog.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"

enum {
    FIXTURE_CLIENTS = 160,
    FIXTURE_HEAD_BYTES = 2048,
    FIXTURE_OUT_BYTES = 4096,
    FIXTURE_SYSTEM = 0,
    FIXTURE_WALL_SECONDS = 1800000000
};

enum {
    FIXTURE_KIND_HOOK = EV_SCOPE_KINDS + 0,
    FIXTURE_KIND_STORED = EV_SCOPE_KINDS + 1
};

enum {
    FIXTURE_HISTORY_ROWS = 16,
    FIXTURE_HISTORY_EVENTS = FIXTURE_HISTORY_ROWS * 2
};

enum {
    FIXTURE_HISTORY_HOOK = 1,
    FIXTURE_HISTORY_STORED = 2
};

typedef struct fixture_history_event_t {
    uint8_t kind;
    uint32_t index;
} fixture_history_event_t;

typedef struct fixture_book_t {
    uint64_t starts;
    uint64_t hooks;
    uint64_t stored;
    hooks_received last_hook;
    io_blob_stored last_stored;
    uint32_t history_hook_count;
    hooks_received history_hooks[FIXTURE_HISTORY_ROWS];
    uint32_t history_stored_count;
    io_blob_stored history_storings[FIXTURE_HISTORY_ROWS];
    uint32_t history_log_count;
    fixture_history_event_t history_log[FIXTURE_HISTORY_EVENTS];
} fixture_book_t;

typedef struct fixture_client_t {
    uint8_t given[FIXTURE_HEAD_BYTES];
    size_t given_len;
    size_t taken;
    const uint8_t *more;
    size_t more_len;
    uint8_t output[FIXTURE_OUT_BYTES];
    size_t out_len;
    size_t window;
    bool accepted;
    bool closed;
    bool gone;
} fixture_client_t;

extern fixture_book_t fixture_book;
extern const ev_application fixture_application;
extern hookserve fixture_driver;
extern blobs fixture_blobs;
extern evhost fixture_host;
extern secrets fixture_secrets;
extern simclock_t fixture_clock;
extern simfs_t fixture_event_fs;
extern simfs_t fixture_blob_fs;
extern const uint8_t fixture_page_secret[];
extern const size_t fixture_page_secret_bytes;
extern const uint8_t fixture_instagram_secret[];
extern const size_t fixture_instagram_secret_bytes;
extern const uint8_t fixture_page_token[];
extern const size_t fixture_page_token_bytes;
extern const uint8_t fixture_instagram_token[];
extern const size_t fixture_instagram_token_bytes;

__attribute__((warn_unused_result)) bool hookserve_test_start(void);
__attribute__((warn_unused_result)) bool hookserve_test_restart(void);
__attribute__((warn_unused_result)) hookserve_config hookserve_test_config(void);
void hookserve_test_turn(void);
__attribute__((warn_unused_result)) bool hookserve_test_run(void);
__attribute__((warn_unused_result)) bool hookserve_test_settle(uint32_t rounds);
void hookserve_test_wait(uint64_t millis);
void hookserve_test_blobs_low_space(bool low_space);
void hookserve_test_net_reset(void);
__attribute__((warn_unused_result)) const plis_sys_t *hookserve_test_net(void);
__attribute__((warn_unused_result)) bool hookserve_test_net_feed(fixture_client_t *client, const uint8_t *bytes, size_t length);
__attribute__((warn_unused_result)) bool hookserve_test_net_overlong(void);
__attribute__((warn_unused_result)) fixture_client_t *hookserve_test_connect(const uint8_t *bytes, size_t length);
__attribute__((warn_unused_result)) fixture_client_t *hookserve_test_post(const char *target, hooks_bytes_t body, hooks_bytes_t secret);
__attribute__((warn_unused_result)) fixture_client_t *hookserve_test_post_partial(const char *target, size_t declared, const uint8_t *partial,
                                                                                  size_t partial_length);
__attribute__((warn_unused_result)) fixture_client_t *hookserve_test_get(const char *target);
__attribute__((warn_unused_result)) bool hookserve_test_says(const fixture_client_t *client, const char *text);
__attribute__((warn_unused_result)) uint32_t hookserve_test_status(const fixture_client_t *client);
__attribute__((warn_unused_result)) size_t hookserve_test_body(const fixture_client_t *client, const uint8_t **body);
__attribute__((warn_unused_result)) uint32_t hookserve_test_blob_files(void);
__attribute__((warn_unused_result)) bool hookserve_test_blob_is(const unsigned char *hash, const uint8_t *bytes, uint32_t length);
__attribute__((warn_unused_result)) bool hookserve_test_blob_hides(const unsigned char *hash, const uint8_t *needle, size_t needle_length);
__attribute__((warn_unused_result)) bool hookserve_test_hash(const uint8_t *bytes, size_t length, unsigned char *hash);
__attribute__((warn_unused_result)) bool hookserve_test_hook_hides(const hooks_received *record, const uint8_t *needle, size_t needle_length);
__attribute__((warn_unused_result)) uint64_t hookserve_test_blob_steps(void);
__attribute__((warn_unused_result)) bool hookserve_test_body_hides(const uint8_t *bytes, size_t length, const uint8_t *needle, size_t needle_length);

#endif
