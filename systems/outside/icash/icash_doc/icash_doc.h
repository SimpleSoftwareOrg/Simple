#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_DOC_ICASH_DOC_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_DOC_ICASH_DOC_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"
#include "systems/outside/icash/catalog/icash_catalog.h"

enum { ICASH_DOC_STRING_BYTES = 4096, ICASH_DOC_DEPTH = 16, ICASH_DOC_GROUP_ID_MAX = 0x7FFFFFFF };

enum { ICASH_DOC_STATUS_MISSING = 0, ICASH_DOC_STATUS_ZERO = 1, ICASH_DOC_STATUS_ONE = 2, ICASH_DOC_STATUS_BAD = 3 };

enum {
    ICASH_DOC_MESSAGE_OTHER = 0,
    ICASH_DOC_MESSAGE_SESSION_LOST = 1,
    ICASH_DOC_MESSAGE_ACCESS_DENIED = 2,
    ICASH_DOC_MESSAGE_BAD_SIGNATURE = 3,
    ICASH_DOC_MESSAGE_SORT_REFUSED = 4,
    ICASH_DOC_MESSAGE_NO_SUCH_OPERATION = 5
};

enum { ICASH_DOC_SHAPE_NONE = 0, ICASH_DOC_SHAPE_OBJECT = 1, ICASH_DOC_SHAPE_ARRAY = 2, ICASH_DOC_SHAPE_OTHER = 3 };

enum { ICASH_DOC_MODE_MISSING = 0, ICASH_DOC_MODE_CREATED = 1, ICASH_DOC_MODE_UPDATED = 2, ICASH_DOC_MODE_OTHER = 3 };

typedef struct icash_doc_reader {
    jpull_t pull;
    jpull_tok_t token;
    core_str_t pending;
    char strings[ICASH_DOC_STRING_BYTES];
} icash_doc_reader;

typedef struct icash_doc_survey {
    uint32_t total;
    uint32_t sale_item_id;
    uint32_t group_id;
    uint8_t status;
    uint8_t message;
    uint8_t data;
    uint8_t list;
    uint8_t total_ok;
    uint8_t mode;
    uint8_t reason_len;
    uint8_t reserved;
    char reason[ICASH_REASON_BYTES];
} icash_doc_survey;

__attribute__((warn_unused_result)) bool icash_doc_open(icash_doc_reader *reader, core_str_t body);
__attribute__((warn_unused_result)) bool icash_doc_resume(icash_doc_reader *reader, core_str_t body, uint32_t offset);
__attribute__((warn_unused_result)) uint32_t icash_doc_prefix_bytes(void);
__attribute__((warn_unused_result)) jpull_kind_t icash_doc_next(icash_doc_reader *reader);
__attribute__((warn_unused_result)) bool icash_doc_skip(icash_doc_reader *reader, jpull_kind_t first);
__attribute__((warn_unused_result)) uint8_t icash_doc_key_index(const jpull_tok_t *token, const char *const *keys, uint8_t count);
__attribute__((warn_unused_result)) bool icash_doc_u32(const icash_doc_reader *reader, jpull_kind_t kind, bool zero_ok, uint32_t *value);
__attribute__((warn_unused_result)) bool icash_doc_cents(const icash_doc_reader *reader, jpull_kind_t kind, int64_t *cents);
__attribute__((warn_unused_result)) bool icash_doc_units(const icash_doc_reader *reader, jpull_kind_t kind, int64_t *units);
__attribute__((warn_unused_result)) bool icash_doc_string(const icash_doc_reader *reader, jpull_kind_t kind, core_str_t *text);
__attribute__((warn_unused_result)) bool icash_doc_blank(const icash_doc_reader *reader, jpull_kind_t kind);
__attribute__((warn_unused_result)) bool icash_doc_zero(const icash_doc_reader *reader, jpull_kind_t kind);

__attribute__((warn_unused_result)) bool icash_doc_text_is(core_str_t text, const char *literal);
__attribute__((warn_unused_result)) uint8_t icash_doc_message_class(core_str_t text);
__attribute__((warn_unused_result)) uint8_t icash_doc_reason(core_str_t text, char reason[ICASH_REASON_BYTES]);
__attribute__((warn_unused_result)) bool icash_doc_read_survey(icash_doc_reader *reader, core_str_t body, icash_doc_survey *survey);

#endif
