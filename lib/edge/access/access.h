#ifndef LIB_EDGE_ACCESS_ACCESS_H
#define LIB_EDGE_ACCESS_ACCESS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/edge/sessioncheck/sessioncheck.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/signin/catalog/signin_catalog.h"

enum {
    EDGE_ORIGINS = 8,
    EDGE_HEADERS_MAX = 3328,
    EDGE_PATH_MAX = 256,
    EDGE_BODY_MAX = 61440,
    EDGE_LOCAL_MAX = 1,
    EDGE_LOCAL_TOKEN_MIN = 32,
    EDGE_LOCAL_TOKEN_MAX = 128,
    EDGE_LOCAL_EMAIL_MAX = 254
};

typedef struct edge_local_entry {
    char token[EDGE_LOCAL_TOKEN_MAX];
    char email[EDGE_LOCAL_EMAIL_MAX];
    uint16_t token_len;
    uint16_t email_len;
} edge_local_entry;

typedef struct edge_local_table {
    edge_local_entry entries[EDGE_LOCAL_MAX];
    uint8_t count;
    uint8_t reserved[7];
} edge_local_table;

typedef enum { EDGE_NEED_MORE = 0, EDGE_RECEIVED, EDGE_REFUSED } edge_rc;

typedef const signin_store *(*edge_keys_fn)(void *context);
typedef const endpoints_rows *(*edge_endpoints_fn)(void *context);
typedef const passkeys_sessions *(*edge_sessions_fn)(void *context);
typedef const people_members *(*edge_members_fn)(void *context);
typedef size_t (*edge_address_fn)(void *context, const people_person *member, char address[EDGE_LOCAL_EMAIL_MAX]);

typedef struct edge_door {
    edge_sessions_fn sessions;
    edge_members_fn members;
    edge_address_fn address;
    sessioncheck_used_fn used;
    void *context;
    core_str_t origin;
} edge_door;

typedef struct edge_access_config {
    edge_keys_fn keys;
    void *keys_context;
    edge_endpoints_fn endpoints;
    void *endpoints_context;
    core_str_t issuer;
    core_str_t audience;
    core_str_t reader_client_id;
    core_str_t origins[EDGE_ORIGINS];
    uint8_t origin_count;
    uint8_t mode;
    uint8_t reserved[6];
    const edge_local_table *local;
    const edge_door *door;
} edge_access_config;

typedef struct edge_frame {
    unsigned char *bytes;
    uint32_t len;
    uint32_t capacity;
    int64_t now_utc;
    bool now_known;
    bool peer_done;
    uint8_t reserved[6];
} edge_frame;

typedef struct edge_out {
    unsigned char *event;
    uint32_t capacity;
    uint32_t len;
} edge_out;

bool edge_access_ready(const edge_access_config *config);

edge_rc edge_access_frame(const edge_access_config *config, edge_frame *frame, uint64_t conn, edge_out *out);

#endif
