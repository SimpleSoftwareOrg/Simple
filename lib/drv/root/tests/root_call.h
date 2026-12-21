#ifndef LIB_DRV_ROOT_TESTS_ROOT_CALL_H
#define LIB_DRV_ROOT_TESTS_ROOT_CALL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    ROOT_CALL_SCOPE = 1,
    ROOT_CALL_RECEIVED = ROOT_CALL_SCOPE * EV_SCOPE_KINDS + 0,
    ROOT_CALL_REFUSED = ROOT_CALL_SCOPE * EV_SCOPE_KINDS + 1,
    ROOT_CALL_CLOSED = ROOT_CALL_SCOPE * EV_SCOPE_KINDS + 2,
    ROOT_CALL_LINE = ROOT_CALL_SCOPE * EV_SCOPE_KINDS + 3,
    ROOT_CALL_ISSUER = ROOT_CALL_SCOPE * EV_SCOPE_KINDS + 4,
    ROOT_CALL_REQUEST = ROOT_CALL_SCOPE * EV_SCOPE_KINDS + 5,
    ROOT_CALL_ANSWERED = ROOT_CALL_SCOPE * EV_SCOPE_KINDS + 6,
    ROOT_CALL_STORED = ROOT_CALL_SCOPE * EV_SCOPE_KINDS + 7,
    ROOT_CALL_BLOB_REQUEST = ROOT_CALL_SCOPE * EV_SCOPE_KINDS + 8,
    ROOT_CALL_BLOB_ANSWERED = ROOT_CALL_SCOPE * EV_SCOPE_KINDS + 9,
    ROOT_CALL_HEADER_REQUEST = ROOT_CALL_SCOPE * EV_SCOPE_KINDS + 10,
    ROOT_CALL_HEADER_ANSWERED = ROOT_CALL_SCOPE * EV_SCOPE_KINDS + 11,
    ROOT_CALL_REQUEST_ROOM = 16384
};

typedef enum root_call_mode {
    ROOT_CALL_PLAIN = 0,
    ROOT_CALL_HEADERS,
    ROOT_CALL_BLOBS,
    ROOT_CALL_PATH_SEGMENT
} root_call_mode;

typedef struct root_call_book {
    uint64_t plain_answers;
    uint64_t blob_answers;
    uint64_t header_answers;
    outcall_answered last;
} root_call_book;



extern const ev_application root_call_application;
extern root_call_mode root_call_mode_setting;

void root_call_reset(root_call_mode mode);
void root_call_set_endpoint(void);
const root_call_book *root_call_book_get(void);
void root_call_emit_plain(ev_out *out);
void root_call_emit_headers(ev_out *out);
void root_call_emit_blobs(ev_out *out);
void root_call_emit_path(ev_out *out);
bool root_call_seed_blob(void);
bool root_call_seed_path_blob(void);


#endif
