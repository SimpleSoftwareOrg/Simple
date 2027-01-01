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
    WEBHEAD_METHOD = 405,
    WEBHEAD_TOO_LARGE = 413,
    WEBHEAD_MEDIA_TYPE = 415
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
    WEBHEAD_FIELD_HOST,
    WEBHEAD_FIELD_COOKIE,
    WEBHEAD_FIELD_FELT,
    WEBHEAD_FIELD_FELT_LINKS,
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

typedef struct webhead_site {
    core_str_t origin;
    edgetoken_config_t token;
    const core_str_t *viewer;
} webhead_site;

typedef struct webhead_asked {
    bool reading;
    bool page_itself;
    bool site_optional;
} webhead_asked;

typedef struct webhead_room {
    char *bytes;
    size_t cap;
    size_t len;
} webhead_room;

struct people_person;
struct sessioncheck_setup;

typedef bool (*webhead_address_fn)(void *context, const struct people_person *member, webhead_room *room);

typedef struct webhead_sessions {
    const struct sessioncheck_setup *setup;
    webhead_address_fn address;
    void *address_context;
} webhead_sessions;

typedef struct webhead_signer {
    const webhead_site *site;
    const signin_store *keys;
    int64_t now_utc;
    unsigned char *scratch;
    size_t scratch_cap;
    edgetoken_result_t *result;
    const webhead_sessions *sessions;
} webhead_signer;

typedef struct webhead_person {
    char *email;
    size_t email_cap;
    uint16_t email_len;
    bool viewer;
} webhead_person;

__attribute__((warn_unused_result)) webhead_end_rc webhead_end(unsigned char *bytes, size_t len, size_t *end);

__attribute__((warn_unused_result)) uint16_t webhead_scan(const unsigned char *bytes, size_t end, webhead_fields *fields);

__attribute__((warn_unused_result)) bool webhead_equal(webhead_bytes bytes, core_str_t text);
__attribute__((warn_unused_result)) bool webhead_equal_folded(webhead_bytes bytes, core_str_t text);

__attribute__((warn_unused_result)) uint16_t webhead_single_check(const webhead_fields *fields, bool reading);

__attribute__((warn_unused_result)) uint16_t webhead_person_check(const webhead_fields *fields, const webhead_signer *signer,
                                                                 const webhead_asked *asked, webhead_person *person);

__attribute__((warn_unused_result)) bool webhead_site_sound(const webhead_site *site, const webhead_sessions *sessions);

__attribute__((warn_unused_result)) uint16_t webhead_length_check(const webhead_fields *fields, size_t length_max, bool empty_allowed,
                                                                 size_t *length);

__attribute__((warn_unused_result)) uint16_t webhead_write_check(const webhead_fields *fields, core_str_t origin, size_t length_max,
                                                                size_t *length);

void webhead_wipe(unsigned char *bytes, size_t len, edgetoken_result_t *result);

#endif
