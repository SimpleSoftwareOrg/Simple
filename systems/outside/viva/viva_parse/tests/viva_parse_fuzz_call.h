#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_PARSE_TESTS_VIVA_PARSE_FUZZ_CALL_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_PARSE_TESTS_VIVA_PARSE_FUZZ_CALL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/outside/viva/viva_parse/tests/viva_parse_fuzz.h"

enum {
    VIVA_FUZZ_VALUE_TEXT = 640,
    VIVA_FUZZ_MEMBERS_MAX = 16,
    VIVA_FUZZ_DOC_ROOM = 524288,
    VIVA_FUZZ_ROWS_MAX = 900,
    VIVA_FUZZ_PAYEE_ROWS = 160,
    VIVA_FUZZ_EXPECTED_MAX = 1400,
    VIVA_FUZZ_OVERLONG_BYTES = 4100,
    VIVA_FUZZ_TEXT_BYTES = 96,
    VIVA_FUZZ_WILD = 0x80
};

enum { VIVA_FUZZ_ROOT_ARRAY, VIVA_FUZZ_ROOT_OBJECT, VIVA_FUZZ_ROOT_OTHER };
enum { VIVA_FUZZ_LIST_NONE, VIVA_FUZZ_LIST_OBJECT, VIVA_FUZZ_LIST_ARRAY, VIVA_FUZZ_LIST_OTHER };
enum { VIVA_FUZZ_FLAG_MISSING, VIVA_FUZZ_FLAG_TRUE, VIVA_FUZZ_FLAG_FALSE, VIVA_FUZZ_FLAG_BAD };

typedef struct viva_fuzz_bytes {
    const uint8_t *data;
    size_t size;
    size_t offset;
    uint32_t salt;
    uint32_t spill;
    bool tame;
} viva_fuzz_bytes;

typedef struct viva_fuzz_value {
    char text[VIVA_FUZZ_VALUE_TEXT];
    size_t len;
    bool overlong;
} viva_fuzz_value;

typedef struct viva_fuzz_member {
    const char *key;
    viva_fuzz_value value;
} viva_fuzz_member;

typedef struct viva_fuzz_row {
    viva_fuzz_member members[VIVA_FUZZ_MEMBERS_MAX];
    uint32_t count;
} viva_fuzz_row;

typedef struct viva_fuzz_cents {
    int64_t cents;
    bool ok;
    bool null;
} viva_fuzz_cents;

typedef struct viva_fuzz_number {
    uint64_t value;
    bool ok;
    bool null;
} viva_fuzz_number;

typedef struct viva_fuzz_ident {
    uint8_t bytes[VIVA_HASH_BYTES / 2];
    bool ok;
    bool null;
} viva_fuzz_ident;

typedef struct viva_fuzz_time {
    int64_t utc;
    bool ok;
} viva_fuzz_time;

typedef struct viva_fuzz_text {
    char bytes[VIVA_FUZZ_TEXT_BYTES];
    size_t len;
    bool string;
    bool null;
} viva_fuzz_text;

typedef struct viva_fuzz_iban {
    char clean[BANK_IBAN_MAX];
    uint8_t len;
    bool ok;
} viva_fuzz_iban;

typedef struct viva_fuzz_record {
    uint16_t kind;
    uint32_t len;
    _Alignas(8) unsigned char payload[FUZZ_RECORD_BYTES];
} viva_fuzz_record;

typedef struct viva_fuzz_expect {
    viva_fuzz_record records[VIVA_FUZZ_EXPECTED_MAX];
    uint32_t count;
} viva_fuzz_expect;

typedef struct viva_fuzz_payee {
    bank_wallet_beneficiary put;
    bank_wallet_name names[2];
    bool ok;
} viva_fuzz_payee;

typedef struct viva_fuzz_envelope {
    uint8_t root;
    uint8_t success;
    uint8_t list;
    bool error_bad;
    bool broken;
    uint32_t error_code;
} viva_fuzz_envelope;

typedef struct viva_fuzz_call {
    uint16_t operation;
    uint8_t driver;
    bool blob;
    bool blob_missing;
    uint32_t refuse_at;
    viva_parse_config config;
    viva_arg arg;
    outcall_answered answered;
    viva_fuzz_envelope envelope;
    uint32_t elements;
    uint32_t first_offset;
    uint32_t starts[VIVA_FUZZ_ROWS_MAX + 1];
    bool puts[VIVA_FUZZ_ROWS_MAX];
    viva_fuzz_record records[VIVA_FUZZ_ROWS_MAX];
    viva_fuzz_payee payees[VIVA_FUZZ_PAYEE_ROWS];
    viva_fuzz_expect expect;
} viva_fuzz_call;

uint8_t viva_fuzz_byte(viva_fuzz_bytes *bytes);
uint8_t viva_fuzz_mode(viva_fuzz_bytes *bytes);
uint32_t viva_fuzz_u32(viva_fuzz_bytes *bytes);
uint64_t viva_fuzz_u64(viva_fuzz_bytes *bytes);

void viva_fuzz_value_put(viva_fuzz_value *value, const char *text);
void viva_fuzz_value_bytes(viva_fuzz_value *value, const char *text, size_t len);
void viva_fuzz_value_string(viva_fuzz_bytes *bytes, viva_fuzz_value *value, const char *decoded, size_t len);
void viva_fuzz_value_unsigned(viva_fuzz_value *value, uint64_t number);
void viva_fuzz_value_filler(viva_fuzz_value *value, uint8_t pick);
void viva_fuzz_value_object(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_row *row);
void viva_fuzz_row_add(viva_fuzz_row *row, const char *key, const viva_fuzz_value *value);
void viva_fuzz_row_extra(viva_fuzz_bytes *bytes, viva_fuzz_row *row);
void viva_fuzz_row_shuffle(viva_fuzz_bytes *bytes, viva_fuzz_row *row);
void viva_fuzz_row_last(viva_fuzz_row *row, const char *key);

void viva_fuzz_doc_reset(void);
void viva_fuzz_doc_put(const char *text);
void viva_fuzz_doc_bytes(const char *text, size_t len);
void viva_fuzz_doc_blank(viva_fuzz_bytes *bytes);
void viva_fuzz_doc_key(viva_fuzz_bytes *bytes, const char *key);
void viva_fuzz_doc_value(const viva_fuzz_value *value);
void viva_fuzz_doc_row(viva_fuzz_bytes *bytes, const viva_fuzz_row *row);
void viva_fuzz_doc_copy(uint32_t from, uint32_t length);
void viva_fuzz_doc_cut(uint32_t length);
uint32_t viva_fuzz_doc_used(void);
core_str_t viva_fuzz_doc_body(void);

void viva_fuzz_cents_value(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_cents *expect);
void viva_fuzz_number_value(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_number *expect);
void viva_fuzz_uuid_value(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_ident *expect);
uint8_t viva_fuzz_status_value(viva_fuzz_bytes *bytes, viva_fuzz_value *value);
void viva_fuzz_time_value(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_time *expect);
void viva_fuzz_text_value(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_text *expect);
void viva_fuzz_iban_value(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_iban *expect);
void viva_fuzz_account_value(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_ident *expect);
size_t viva_fuzz_clean_text(const viva_fuzz_text *text, char *out, size_t cap, bool *cut);

void viva_fuzz_expect_add(viva_fuzz_expect *expect, uint16_t kind, const void *payload, uint32_t len);
void viva_fuzz_record_set(viva_fuzz_record *record, uint16_t kind, const void *payload, uint32_t len);

void viva_fuzz_sale_element(viva_fuzz_bytes *bytes, viva_fuzz_call *call, uint32_t index);
void viva_fuzz_balance_element(viva_fuzz_bytes *bytes, viva_fuzz_call *call, uint32_t index);
void viva_fuzz_txn_element(viva_fuzz_bytes *bytes, viva_fuzz_call *call, uint32_t index);
void viva_fuzz_payee_element(viva_fuzz_bytes *bytes, viva_fuzz_call *call, uint32_t index);
void viva_fuzz_list(viva_fuzz_bytes *bytes, viva_fuzz_call *call);
void viva_fuzz_body(viva_fuzz_bytes *bytes, viva_fuzz_call *call);
void viva_fuzz_expect_call(viva_fuzz_call *call);
void viva_fuzz_expect_walk(viva_fuzz_call *call, viva_done *done);
void viva_fuzz_expect_payees(viva_fuzz_call *call, viva_done *done);
void viva_fuzz_expect_result(viva_fuzz_call *call, uint8_t outcome, const viva_done *done, bool first);
void viva_fuzz_expect_next(viva_fuzz_call *call, uint32_t offset, uint32_t rows, const viva_done *done);

void viva_fuzz_call_case(const uint8_t *data, size_t size);
void viva_fuzz_meta_check(void);
void viva_fuzz_raw_case(const uint8_t *data, size_t size);

#endif
