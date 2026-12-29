#ifndef LIB_FMT_A2UIWIRE_A2UIWIRE_H
#define LIB_FMT_A2UIWIRE_A2UIWIRE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"
#include "lib/fmt/jw/jw.h"

enum {
    A2UI_MAX_INBOUND_LINE = 16384,
    A2UI_MAX_OUTBOUND_LINE = 65536,
    A2UI_MAX_DEPTH = 32,
    A2UI_SCRATCH_CAP = 16384,
    A2UI_VERSION_CAP = 32,
    A2UI_NAME_CAP = 256,
    A2UI_SURFACE_CAP = 256,
    A2UI_COMPONENT_CAP = 256,
    A2UI_TIMESTAMP_CAP = 64,
    A2UI_CODE_CAP = 64,
    A2UI_PATH_CAP = 257,
    A2UI_MESSAGE_CAP = 256
};

typedef enum a2ui_in_kind_t {
    A2UI_IN_REFUSED = 0,
    A2UI_IN_ACTION,
    A2UI_IN_ERROR,
    A2UI_IN_RENDERER_FUNCTION_RESPONSE,
    A2UI_IN_CALL_AGENT_FUNCTION,
    A2UI_IN_DATA_MODEL_WRAPPER
} a2ui_in_kind_t;

typedef enum a2ui_in_reason_t {
    A2UI_REASON_NONE = 0,
    A2UI_REASON_BAD_ARG,
    A2UI_REASON_TOO_LONG,
    A2UI_REASON_EMPTY,
    A2UI_REASON_BAD_UTF8,
    A2UI_REASON_BAD_JSON,
    A2UI_REASON_DEPTH,
    A2UI_REASON_NOT_OBJECT,
    A2UI_REASON_UNKNOWN_KIND,
    A2UI_REASON_BAD_FIELD,
    A2UI_REASON_MISSING_FIELD,
    A2UI_REASON_BAD_VERSION
} a2ui_in_reason_t;

typedef enum a2ui_out_rc_t {
    A2UI_OUT_OK = 0,
    A2UI_OUT_BAD_ARG,
    A2UI_OUT_OVERFLOW,
    A2UI_OUT_BAD_UTF8,
    A2UI_OUT_BAD_JSON,
    A2UI_OUT_DEPTH
} a2ui_out_rc_t;

typedef struct a2ui_span_t {
    size_t offset;
    size_t len;
} a2ui_span_t;

typedef struct a2ui_press_t {
    uint64_t session;
    uint32_t input;
} a2ui_press_t;

typedef struct a2ui_action_t {
    char version[A2UI_VERSION_CAP];
    char name[A2UI_NAME_CAP];
    char surface_id[A2UI_SURFACE_CAP];
    char source_component_id[A2UI_COMPONENT_CAP];
    char timestamp[A2UI_TIMESTAMP_CAP];
    size_t version_len;
    size_t name_len;
    size_t surface_id_len;
    size_t source_component_id_len;
    size_t timestamp_len;
    bool has_context;
    a2ui_span_t context;
    bool has_user_message;
    a2ui_span_t user_message;
    bool has_metadata;
    a2ui_span_t metadata;
    bool has_press;
    a2ui_press_t press;
} a2ui_action_t;

typedef struct a2ui_error_t {
    char version[A2UI_VERSION_CAP];
    char code[A2UI_CODE_CAP];
    char surface_id[A2UI_SURFACE_CAP];
    char path[A2UI_PATH_CAP];
    char message[A2UI_MESSAGE_CAP];
    size_t version_len;
    size_t code_len;
    size_t surface_id_len;
    size_t path_len;
    size_t message_len;
    bool has_surface_id;
    bool has_path;
    bool path_truncated;
    bool message_truncated;
} a2ui_error_t;

typedef struct a2ui_update_components_t {
    core_str_t version;
    core_str_t surface_id;
    core_str_t components_json;
} a2ui_update_components_t;

typedef struct a2ui_update_data_t {
    core_str_t version;
    core_str_t surface_id;
    core_str_t path;
    bool has_path;
    core_str_t value_json;
} a2ui_update_data_t;

typedef struct a2ui_in_event_t {
    a2ui_in_kind_t kind;
    a2ui_in_reason_t reason;
    uint64_t error_offset;
    a2ui_span_t raw_line;
    a2ui_action_t action;
    a2ui_error_t error;
} a2ui_in_event_t;

typedef struct a2ui_scratch_t {
    jpull_t pull;
    unsigned char room[A2UI_SCRATCH_CAP];
} a2ui_scratch_t;

typedef struct a2ui_out_scratch_t {
    jpull_t pull;
    json_writer_t writer;
    unsigned char room[A2UI_MAX_OUTBOUND_LINE];
} a2ui_out_scratch_t;

__attribute__((warn_unused_result)) bool a2ui_decode_line(a2ui_scratch_t *scratch, core_str_t line, a2ui_in_event_t *out);

__attribute__((warn_unused_result)) bool a2ui_press_of(const a2ui_in_event_t *event, a2ui_press_t *press);
__attribute__((warn_unused_result)) bool a2ui_answered_of(core_str_t line, a2ui_press_t *press);

__attribute__((warn_unused_result)) a2ui_out_rc_t a2ui_encode_answered(core_buf_t *out, const a2ui_press_t *press);

__attribute__((warn_unused_result)) a2ui_out_rc_t a2ui_encode_create_surface(
    core_buf_t *out,
    core_str_t version,
    core_str_t surface_id,
    core_str_t catalog_id);

__attribute__((warn_unused_result)) a2ui_out_rc_t a2ui_encode_update_components(
    core_buf_t *out,
    a2ui_out_scratch_t *scratch,
    const a2ui_update_components_t *msg);

__attribute__((warn_unused_result)) a2ui_out_rc_t a2ui_encode_update_data_model(
    core_buf_t *out,
    a2ui_out_scratch_t *scratch,
    const a2ui_update_data_t *msg);

__attribute__((warn_unused_result)) a2ui_out_rc_t a2ui_encode_delete_surface(
    core_buf_t *out,
    core_str_t version,
    core_str_t surface_id);

#endif
