#ifndef LIB_MOD_ENDPOINTS_SRC_ENDPOINTS_INTERNAL_H
#define LIB_MOD_ENDPOINTS_SRC_ENDPOINTS_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/endpoints/endpoints.h"

enum { ENDPOINTS_TOOL_NAME = 0, ENDPOINTS_TOOL_TITLE, ENDPOINTS_TOOL_DESCRIPTION, ENDPOINTS_TOOL_SCHEMA, ENDPOINTS_TOOL_SPANS };

enum { ENDPOINTS_FAMILY_NAME = 0, ENDPOINTS_FAMILY_TITLE, ENDPOINTS_FAMILY_SUMMARY, ENDPOINTS_FAMILY_SPANS };

enum { ENDPOINTS_ACTION_FAMILY = 0, ENDPOINTS_ACTION_NAME, ENDPOINTS_ACTION_SUMMARY, ENDPOINTS_ACTION_TOOL, ENDPOINTS_ACTION_SPANS };

enum {
    ENDPOINTS_SERVER_NAME = 0,
    ENDPOINTS_SERVER_VERSION,
    ENDPOINTS_SERVER_INSTRUCTIONS,
    ENDPOINTS_SERVER_EMAIL,
    ENDPOINTS_SERVER_SERVICE,
    ENDPOINTS_SERVER_SPANS
};

enum { ENDPOINTS_SPANS = ENDPOINTS_SERVER_SPANS, ENDPOINTS_NO_SLOT = 0xFFFF, ENDPOINTS_VERB_BITS = 0x7F };

enum { ENDPOINTS_PATH_LOWEST = 0x21, ENDPOINTS_PATH_HIGHEST = 0x7E };

typedef struct endpoints_cut {
    uint32_t end;
    uint32_t bytes;
} endpoints_cut;

typedef struct endpoints_run {
    endpoints_text spans[ENDPOINTS_SPANS];
    uint8_t count;
    uint8_t reserved[7];
} endpoints_run;

__attribute__((warn_unused_result)) uint8_t endpoints_span_count(uint8_t row_kind);
__attribute__((warn_unused_result)) uint8_t endpoints_key_index(uint8_t row_kind);
__attribute__((warn_unused_result)) uint16_t endpoints_slot_cap(uint8_t row_kind);
void endpoints_run_get(const endpoints_menu *menu, uint8_t row_kind, uint16_t slot, endpoints_run *run);
void endpoints_run_put(endpoints_menu *menu, uint8_t row_kind, uint16_t slot, const endpoints_run *run);
__attribute__((warn_unused_result)) uint32_t endpoints_run_bytes(const endpoints_run *run);
__attribute__((warn_unused_result)) uint32_t endpoints_run_start(const endpoints_run *run);
__attribute__((warn_unused_result)) bool endpoints_run_inside(const endpoints_run *run, uint32_t used);
__attribute__((warn_unused_result)) core_str_t endpoints_text_of(const endpoints_texts *texts, endpoints_text span);
__attribute__((warn_unused_result)) bool endpoints_slot_accepted(const endpoints_state *state, uint8_t row_kind, uint16_t slot);
__attribute__((warn_unused_result)) const uint8_t *endpoints_slot_hash(const endpoints_state *state, uint8_t row_kind, uint16_t slot);
__attribute__((warn_unused_result)) uint16_t endpoints_slot_find(const endpoints_state *state, const declare_row *row, uint8_t *fresh);
__attribute__((warn_unused_result)) bool endpoints_name_taken(const endpoints_state *state, const endpoints_decision *decision);
__attribute__((warn_unused_result)) bool endpoints_room(const endpoints_state *state, endpoints_decision *decision);
__attribute__((warn_unused_result)) uint32_t endpoints_list_share(uint8_t row_kind, const endpoints_run *run);
__attribute__((warn_unused_result)) bool endpoints_endpoint_valid(const declare_view *declared);
void endpoints_texts_remove(endpoints_state *state, uint8_t row_kind, uint16_t slot);
void endpoints_texts_append(endpoints_state *state, const endpoints_decision *decision);
void endpoints_fields_set(endpoints_state *state, const endpoints_decision *decision);

#endif
