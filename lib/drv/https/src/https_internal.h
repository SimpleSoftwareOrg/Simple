#ifndef LIB_DRV_HTTPS_SRC_HTTPS_INTERNAL_H
#define LIB_DRV_HTTPS_SRC_HTTPS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/drv/https/https.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

enum {
    HTTPS_START_BY_MS = 5000,
    HTTPS_GAP_TURNS = 2,
    HTTPS_PATH_REGION = 2 * CRED_PATH_MAX,
    HTTPS_AUTH_REGION = 2 * CRED_AUTHORIZATION_MAX,
    HTTPS_BODY_REGION = 2 * CRED_BODY_MAX,
    HTTPS_HEADER_REGION = 2 * OUTCALL_HEADER_VALUE_MAX,
    HTTPS_FILL_OUTPUTS = 3 + HTTPS_HEADERS,
    HTTPS_NO_ROW = 0xFF,
    HTTPS_ROW_FIELD = 0,
    HTTPS_BLOB_FLAG_FIELD = 1,
    HTTPS_BLOB_FLAG = 1,
    HTTPS_HEADER_FLAG = 2,
    HTTPS_LINE_BYTES = 400,
    HTTPS_DECIMAL_BYTES = 24
};

_Static_assert(HTTPS_PATH_REGION + HTTPS_AUTH_REGION + HTTPS_BODY_REGION +
               HTTPS_HEADERS * HTTPS_HEADER_REGION == HTTPS_WORK_BYTES, "work holds the fills");
_Static_assert(sizeof "https: " + OUTCALL_HOST_MAX + sizeof ": the authorization could not be filled (malformed); last secret asked: " +
                       SECRETS_NAME_MAX - 1u <= HTTPS_LINE_BYTES,
               "the longest operator line and its NUL fit");
_Static_assert(sizeof "https: " + OUTCALL_HOST_MAX + sizeof ": a body blob could not be used (missing or corrupt); request refused" <=
                       HTTPS_LINE_BYTES,
               "the longest blob operator line and its NUL fit");
_Static_assert(OUTCALL_REQUEST_BYTES + OUTCALL_TAIL_MAX == HTTPS_REQUEST_MAX, "a slot holds the largest request");
_Static_assert(OUTCALL_REQUEST_BLOBS_BYTES + OUTCALL_REQUEST_BLOBS_TAIL_MAX == HTTPS_REQUEST_MAX,
               "a slot holds the largest blob request");
_Static_assert(OUTCALL_REQUEST_HEADERS_BYTES + OUTCALL_REQUEST_HEADERS_TAIL_MAX == HTTPS_REQUEST_MAX,
               "a slot holds the largest header request");
_Static_assert(OUTCALL_ANSWERED_BYTES + OUTCALL_ANSWERED_TAIL_MAX == HTTPS_REQUEST_MAX, "held holds the largest answer");
_Static_assert(OUTCALL_ANSWERED_BLOBS_BYTES == OUTCALL_ANSWERED_BYTES, "blob answer shares the fixed layout");
_Static_assert(offsetof(outcall_request_blobs, go_seq) == offsetof(outcall_request, go_seq), "go_seq matches");
_Static_assert(offsetof(outcall_request_blobs, to_blob) == offsetof(outcall_request, to_blob), "leading fields match");
_Static_assert(HTTPS_INLINE_MAX == OUTCALL_ANSWERED_TAIL_MAX, "an inline body fills the answer's tail");
_Static_assert(HTTPS_BODY_MAX == BLOBS_BYTES_MAX && HTTPS_BODY_MAX == OUTCALL_ANSWER_MAX, "a body fits one blob");
_Static_assert(HTTPS_BLOB_BODY_MAX == HTTPS_BODY_MAX, "blob request body reuses the answer buffer");
_Static_assert(HTTPS_BUDGET_MAX_MS == OUTCALL_BUDGET_MAX_MS, "the budget caps agree");
_Static_assert(HTTPS_AGAIN == OUTCALL_DRIVER_OUTCOME_MAX, "the driver's outcomes are those of the record");
_Static_assert(HTTPS_BAD_BLOB == OUTCALL_BLOBS_OUTCOME_MAX, "blob refusal outcome matches the catalog");
_Static_assert(HTTPS_BAD_HEADER == OUTCALL_HEADERS_OUTCOME_MAX, "header refusal outcome matches the catalog");
_Static_assert(HTTPS_KEY_AWAY == OUTCALL_ANSWERED_OUTCOME_MAX, "the outcomes of a key store close the range of the record");
_Static_assert(HTTPS_SYSTEMS < HTTPS_NO_ROW, "a row index fits a byte");

typedef enum { HTTPS_OUT_PATH = 0, HTTPS_OUT_AUTH, HTTPS_OUT_BODY, HTTPS_OUTPUTS } https_output_kind;
typedef enum { HTTPS_REQUEST_PLAIN = 0, HTTPS_REQUEST_BLOBS, HTTPS_REQUEST_HEADERS } https_request_mode;
typedef enum {
    HTTPS_HEADER_OK = 0,
    HTTPS_HEADER_BAD_COUNT,
    HTTPS_HEADER_BAD_NAME,
    HTTPS_HEADER_DENIED,
    HTTPS_HEADER_DUPLICATE,
    HTTPS_HEADER_BAD_VALUE,
    HTTPS_HEADER_BAD_TEMPLATE,
    HTTPS_HEADER_SECRET_VALUE,
    HTTPS_HEADER_NO_SECRET
} https_header_rc;

typedef enum {
    HTTPS_BLOB_OK = 0,
    HTTPS_BLOB_MALFORMED,
    HTTPS_BLOB_MISSING,
    HTTPS_BLOB_LENGTH,
    HTTPS_BLOB_INVALID_UTF8,
    HTTPS_BLOB_TOO_LONG
} https_blob_rc;

typedef struct https_request {
    outcall_request fixed;
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t type;
    core_str_t auth;
    core_str_t capture;
    core_str_t body;
    const unsigned char *raw;
    uint16_t header_name_at[HTTPS_HEADERS];
    uint16_t header_value_at[HTTPS_HEADERS];
    uint16_t header_value_bytes[HTTPS_HEADERS];
    uint8_t header_name_bytes[HTTPS_HEADERS];
    uint8_t header_secret[HTTPS_HEADERS];
    uint8_t mode;
    uint8_t header_count;
} https_request;

typedef struct https_output {
    core_buf_t buf;
    cred_filled filled;
    uint32_t forms;
} https_output;

typedef struct https_filled {
    core_str_t outputs[HTTPS_FILL_OUTPUTS];
    size_t body_len;
    https_blob_rc blob_rc;
    https_header_rc header_rc;
    keystore_rc store_rc;
    uint8_t failed;
    uint8_t name_len;
    char name[SECRETS_NAME_MAX];
} https_filled;

typedef struct https_fill_job {
    https *driver;
    const cred_source *source;
    https_filled *filled;
    uint32_t most;
} https_fill_job;

typedef struct https_blob_sink {
    unsigned char *bytes;
    size_t used;
    size_t limit;
} https_blob_sink;

typedef struct https_call {
    https *driver;
    https_slot *slot;
    https_request request;
    uint8_t row;
    uint8_t exchanged;
    uint16_t status;
    uint32_t retry_after_s;
} https_call;

__attribute__((warn_unused_result)) bool https_request_read(const unsigned char *bytes, uint32_t len, https_request *request);
__attribute__((warn_unused_result)) bool https_blob_request_read(const unsigned char *bytes, uint32_t len, https_request *request);
__attribute__((warn_unused_result)) bool https_request_headers_read(const unsigned char *bytes, uint32_t len, https_request *request);
__attribute__((warn_unused_result)) core_str_t https_request_header_name(const https_request *request, uint8_t index);
__attribute__((warn_unused_result)) core_str_t https_request_header_value(const https_request *request, uint8_t index);
__attribute__((warn_unused_result)) uint8_t https_row_of(const https *driver, uint16_t system, uint16_t kind);
__attribute__((warn_unused_result)) uint8_t https_match_row(const https *driver, uint16_t system, uint16_t kind, uint8_t *mode);
__attribute__((warn_unused_result)) uint32_t https_budget_ms(uint32_t budget_ms);
__attribute__((warn_unused_result)) size_t https_capacity(const outcall_request *fixed);

void https_answered(const https_call *call, uint8_t outcome, outcall_answered *fixed);
__attribute__((warn_unused_result)) drv_push_rc https_push(https *driver, uint8_t row, const void *payload, uint32_t len);
typedef struct https_push_address {
    https *driver;
    uint8_t row;
    uint8_t mode;
} https_push_address;

void https_push_mode(const https_push_address *address, const void *payload, uint32_t len);
void https_push_call(const https_call *call, const void *payload, uint32_t len);
void https_push_fixed(https_call *call, uint8_t outcome);
void https_answer(https_call *call, size_t body_len);
void https_answer_captured(https_call *call, size_t body_len);
void https_refuse(https_call *call, size_t body_len);

__attribute__((warn_unused_result)) cred_rc https_fill(https *driver, const https_request *request, https_filled *filled);
__attribute__((warn_unused_result)) bool https_store_serves(const https *driver, core_str_t name);
__attribute__((warn_unused_result)) core_str_t https_store_value(https *driver, const keystore_ask *ask, https_filled *filled);
__attribute__((warn_unused_result)) bool https_store_apart(https *driver, const secrets_held *key, https_filled *filled);
void https_name_asked(https_filled *filled, core_str_t name);
void https_used_add(https *driver, core_str_t value);
void https_used_wipe(https *driver);
__attribute__((warn_unused_result)) secrets_held https_store_held_at(const https *driver, uint8_t position);
void https_store_wipe(https *driver);
__attribute__((warn_unused_result)) uint8_t https_store_outcome(keystore_rc store_rc);
__attribute__((warn_unused_result)) cred_rc https_fill_chunk(https_fill_job *job, core_str_t template_bytes);
__attribute__((warn_unused_result)) cred_rc https_fill_one(https_fill_job *job, core_str_t template_bytes, size_t output);
__attribute__((warn_unused_result)) cred_rc https_headers_fill(https_fill_job *job, const https_request *request, https_filled *filled);
__attribute__((warn_unused_result)) https_header_rc https_headers_validate(const https_request *request);
__attribute__((warn_unused_result)) bool https_header_value_ok(core_str_t value);
__attribute__((warn_unused_result)) cred_rc https_fill_path_blobs(https_fill_job *job, const https_request *request, core_str_t template_bytes);
__attribute__((warn_unused_result)) cred_rc https_fill_body_blobs(https_fill_job *job, const https_request *request);
__attribute__((warn_unused_result)) bool https_blobs_valid(const outcall_request_blobs *fixed);
__attribute__((warn_unused_result)) https_blob_rc https_encode_blob(uint8_t encoding, core_str_t source, https_blob_sink *sink);
__attribute__((warn_unused_result)) bool https_index_finds(const https *driver, core_str_t text);
__attribute__((warn_unused_result)) bool https_plain_finds(const https *driver, const cred_captured *captured);

void https_wipe(void *bytes, size_t len);
void https_line_refused(const https *driver, core_str_t host, size_t bytes);
void https_line_fill(const https *driver, core_str_t host, const https_filled *filled, cred_rc code);
void https_line_store(const https *driver, core_str_t host, const https_filled *filled);
void https_line_blob(const https *driver, core_str_t host, https_blob_rc code);
void https_line_headers(const https *driver, core_str_t host, https_header_rc code);
void https_line_capture(const https *driver, core_str_t host, cred_rc code);
void https_line_take(const https *driver, core_str_t host, secrets_rc code);
void https_line_own_key(const https *driver, core_str_t host);
void https_line_dropped(const https *driver, uint16_t system, uint16_t kind, const char *why);
void https_line_malformed(const https *driver, uint16_t system);

__attribute__((warn_unused_result)) bool https_serve(https *driver, https_slot *slot);
__attribute__((warn_unused_result)) bool https_at_hand(const https *driver, const https_slot *slot);
void https_exchange_once(https_call *call, const https_filled *filled);

#endif
