#ifndef LIB_EDGE_DOORSIGN_DOORTALK_H
#define LIB_EDGE_DOORSIGN_DOORTALK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/edge/passkeycheck/passkeycheck.h"
#include "lib/fmt/claims/claims.h"
#include "lib/fmt/jw/jw.h"
#include "lib/mod/passkeys/catalog/passkeys_catalog.h"

enum {
    DOORTALK_RANDOM_BYTES = 32,
    DOORTALK_NOTE_BYTES = 32,
    DOORTALK_PERSON_BYTES = 4,
    DOORTALK_OPEN_MOST = 64,
    DOORTALK_MINUTES = 5,
    DOORTALK_TIMEOUT_MS = DOORTALK_MINUTES * 60 * 1000,
    DOORTALK_BODY_MOST = 8192,
    DOORTALK_FIELDS_MOST = 5,
    DOORTALK_NUMBER_SIGNS = 19,
    DOORTALK_TOKEN_SIGNS = 43,
    DOORTALK_TEXT_ROOM = 1368,
    DOORTALK_EVENTS_MOST = 12,
    DOORTALK_PAYLOAD_ROOM = 2048,
    DOORTALK_ANSWER_ROOM = 40960
};

enum {
    DOORTALK_GOOD = 200,
    DOORTALK_NOT_ACCEPTED = 400,
    DOORTALK_NOT_SIGNED_IN = 401,
    DOORTALK_MAY_NOT = 403,
    DOORTALK_GONE = 404,
    DOORTALK_CHANGED = 409,
    DOORTALK_TOO_MANY = 429,
    DOORTALK_NOT_NOW = 503
};

typedef struct doortalk_field {
    core_str_t name;
    core_str_t value;
    bool number;
    bool found;
} doortalk_field;

typedef struct doortalk_fields {
    doortalk_field *rows;
    size_t count;
} doortalk_fields;

typedef struct doortalk_work {
    core_str_t names[DOORTALK_FIELDS_MOST];
    char scratch[DOORTALK_BODY_MOST];
    char values[DOORTALK_BODY_MOST];
    char text[DOORTALK_TEXT_ROOM];
    passkeycheck_work check;
} doortalk_work;

typedef struct doortalk_request {
    core_str_t body;
    const uint8_t *browser;
    const uint8_t *random;
    int64_t now_us;
    uint32_t person;
} doortalk_request;

typedef struct doortalk_numbers {
    uint32_t last_session;
} doortalk_numbers;

typedef struct doortalk_open {
    uint8_t browser[DOORTALK_RANDOM_BYTES];
    uint8_t challenge[DOORTALK_RANDOM_BYTES];
    uint8_t note[DOORTALK_NOTE_BYTES];
    int64_t until_us;
    uint64_t act;
    uint32_t number;
    uint8_t purpose;
    uint8_t fresh;
    uint8_t reserved[2];
} doortalk_open;

typedef struct doortalk_table {
    uint32_t count;
    uint32_t reserved;
    doortalk_open rows[DOORTALK_OPEN_MOST];
} doortalk_table;

typedef struct doortalk_ticket {
    const uint8_t *browser;
    const uint8_t *challenge;
    int64_t now_us;
} doortalk_ticket;

typedef struct doortalk_session {
    doortalk_numbers *numbers;
    const passkeys_sessions *sessions;
    const uint8_t *random;
    int64_t now_us;
    uint32_t person;
    uint32_t key;
} doortalk_session;

typedef struct doortalk_event {
    const ev_entry *entry;
    const uint8_t *payload;
    size_t bytes;
} doortalk_event;

typedef struct doortalk_result {
    _Alignas(8) uint8_t payload[DOORTALK_PAYLOAD_ROOM];
    doortalk_event events[DOORTALK_EVENTS_MOST];
    char answer[DOORTALK_ANSWER_ROOM];
    char token[DOORTALK_TOKEN_SIGNS + 1];
    size_t payload_bytes;
    size_t event_count;
    size_t answer_bytes;
    uint64_t act;
    uint16_t status;
} doortalk_result;

__attribute__((warn_unused_result)) bool doortalk_read(core_str_t body, const doortalk_fields *fields, doortalk_work *work);
__attribute__((warn_unused_result)) bool doortalk_number(core_str_t text, uint64_t *number);
__attribute__((warn_unused_result)) bool doortalk_bytes(core_str_t text, uint8_t *bytes, size_t room, size_t *size);
__attribute__((warn_unused_result)) size_t doortalk_text(const uint8_t *bytes, size_t size, char *text);
void doortalk_person(uint32_t person, uint8_t bytes[DOORTALK_PERSON_BYTES]);

__attribute__((warn_unused_result)) bool doortalk_open_add(doortalk_table *table, const doortalk_open *row, int64_t now_us);
__attribute__((warn_unused_result)) bool doortalk_open_take(doortalk_table *table, const doortalk_ticket *ticket, doortalk_open *row);
__attribute__((warn_unused_result)) int64_t doortalk_open_end(int64_t now_us);

void doortalk_start(doortalk_result *result);
void doortalk_answer(doortalk_result *result, uint16_t status);
void doortalk_answer_text(doortalk_result *result, uint16_t status, core_str_t text);
__attribute__((warn_unused_result)) bool doortalk_answer_open(doortalk_result *result, core_buf_t *out, json_writer_t *json);
void doortalk_answer_close(doortalk_result *result, const json_writer_t *json, const core_buf_t *out);
void doortalk_put_bytes(json_writer_t *json, doortalk_work *work, core_str_t bytes);
void doortalk_put_key(json_writer_t *json, const char *name);
void doortalk_put_question(json_writer_t *json, doortalk_work *work, const doortalk_open *row, core_str_t address);

void doortalk_say(doortalk_result *result, const ev_entry *entry, const void *fixed);
void doortalk_say_more(doortalk_result *result, core_str_t bytes);
void doortalk_refused(doortalk_result *result, const passkeys_refused *refused);
__attribute__((warn_unused_result)) uint8_t doortalk_reason(passkeycheck_code code);

__attribute__((warn_unused_result)) bool doortalk_session_may(const doortalk_session *session);
void doortalk_session_open(const doortalk_session *session, doortalk_result *result);

#endif
