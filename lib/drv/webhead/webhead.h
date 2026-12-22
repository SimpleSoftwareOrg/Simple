#ifndef LIB_DRV_WEBHEAD_WEBHEAD_H
#define LIB_DRV_WEBHEAD_WEBHEAD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/edge/tokencheck/tokencheck.h"
#include "lib/mod/signin/catalog/signin_catalog.h"

enum { WEBHEAD_BYTES_MAX = 8192 };

enum {
    WEBHEAD_BAD_REQUEST = 400,
    WEBHEAD_UNAUTHORIZED = 401,
    WEBHEAD_FORBIDDEN = 403,
    WEBHEAD_TOO_LARGE = 413
};

typedef enum webhead_end_rc { WEBHEAD_END_MORE = 0, WEBHEAD_END_FOUND = 1, WEBHEAD_END_OVERSIZE = 2 } webhead_end_rc;

typedef enum webhead_field_index {
    WEBHEAD_FIELD_LENGTH = 0,
    WEBHEAD_FIELD_TYPE,
    WEBHEAD_FIELD_ORIGIN,
    WEBHEAD_FIELD_FETCH_SITE,
    WEBHEAD_FIELD_TOKEN,
    WEBHEAD_FIELD_TRANSFER,
    WEBHEAD_FIELD_EXPECT,
    WEBHEAD_FIELD_RANGE,
    WEBHEAD_FIELD_IF_RANGE,
    WEBHEAD_FIELD_COUNT
} webhead_field_index;

typedef struct webhead_bytes {
    const unsigned char *bytes;
    size_t len;
} webhead_bytes;

typedef struct webhead_field {
    webhead_bytes value;
    uint32_t count;
} webhead_field;

typedef struct webhead_fields {
    webhead_field field[WEBHEAD_FIELD_COUNT];
    webhead_bytes method;
    webhead_bytes target;
} webhead_fields;

typedef struct webhead_reading {
    bool page_itself;
    bool site_optional;
} webhead_reading;

typedef struct webhead_signer {
    const signin_store *keys;
    const edgetoken_config_t *config;
    int64_t now_utc;
    unsigned char *scratch;
    size_t scratch_cap;
    edgetoken_result_t *result;
} webhead_signer;

webhead_end_rc webhead_end(unsigned char *bytes, size_t len, size_t *end);

uint16_t webhead_scan(const unsigned char *bytes, size_t end, webhead_fields *fields);

bool webhead_equal(webhead_bytes bytes, core_str_t text);
bool webhead_equal_folded(webhead_bytes bytes, core_str_t text);

bool webhead_fields_single(const webhead_fields *fields, bool reading);
bool webhead_reading_ok(const webhead_fields *fields, core_str_t origin, const webhead_reading *asked);
bool webhead_writing_ok(const webhead_fields *fields, core_str_t origin);

uint16_t webhead_token_check(const webhead_signer *signer, const webhead_fields *fields, char *email, uint16_t *email_len);

uint16_t webhead_length(webhead_bytes value, size_t length_max, size_t *length);

void webhead_wipe(unsigned char *bytes, size_t len, edgetoken_result_t *result);

#endif
