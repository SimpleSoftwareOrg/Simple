#ifndef SYSTEMS_DESK_SHARED_CLUB_REQUEST_CLUB_REQUEST_H
#define SYSTEMS_DESK_SHARED_CLUB_REQUEST_CLUB_REQUEST_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jw/jw.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

enum {
    CLUB_REQUEST_PATH_ROOM = 192, CLUB_REQUEST_AUTH_ROOM = 192, CLUB_REQUEST_WRAP_BYTES = 128,
    CLUB_REQUEST_EXTRA_BYTES = CLUB_REQUEST_PATH_ROOM + CLUB_REQUEST_AUTH_ROOM + CLUB_REQUEST_WRAP_BYTES,
    CLUB_REQUEST_PATH_MOST = 64, CLUB_REQUEST_SECRET_MOST = 64
};

typedef struct club_request_call {
    core_str_t host;
    core_str_t path;
    core_str_t secret_name;
    const outcall_go *event;
    uint64_t go_seq;
    void (*write_args)(json_writer_t *writer, const void *context);
    const void *context;
    uint32_t json_most;
    uint32_t tail_most;
    uint8_t to_blob;
} club_request_call;

typedef struct club_request_built {
    outcall_request_headers fixed;
    unsigned char *tail;
    uint32_t tail_cap;
    uint32_t tail_bytes;
} club_request_built;

bool club_request_path_ok(core_str_t path);
bool club_request_secret_name_ok(core_str_t name);
uint32_t club_request_build(const club_request_call *call, unsigned char *room, club_request_built *built);
void club_request_put_text(json_writer_t *writer, const char *key, core_str_t value);
void club_request_put_number(json_writer_t *writer, const char *key, uint64_t value);
void club_request_put_hash(json_writer_t *writer, const char *key, const uint8_t *bytes, uint32_t count);

#endif
