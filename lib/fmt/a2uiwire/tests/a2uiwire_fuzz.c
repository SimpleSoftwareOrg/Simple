#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/a2uiwire/a2uiwire.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static a2ui_scratch_t scratch;
static a2ui_in_event_t event;

static void check_field(const char *buf, size_t len, size_t cap) {
    if (len >= cap || buf[len] != '\0') {
        __builtin_trap();
    }
}

static void check_span(a2ui_span_t span, size_t max_len) {
    if (span.offset > max_len || span.len > max_len - span.offset) {
        __builtin_trap();
    }
}

static void check_action_event(size_t size) {
    check_field(event.action.version, event.action.version_len, A2UI_VERSION_CAP);
    check_field(event.action.name, event.action.name_len, A2UI_NAME_CAP);
    check_field(event.action.surface_id, event.action.surface_id_len, A2UI_SURFACE_CAP);
    check_field(event.action.source_component_id, event.action.source_component_id_len, A2UI_COMPONENT_CAP);
    check_field(event.action.timestamp, event.action.timestamp_len, A2UI_TIMESTAMP_CAP);
    if (event.action.has_context) {
        check_span(event.action.context, size);
    }
    if (event.action.has_user_message) {
        check_span(event.action.user_message, size);
    }
    if (event.action.has_metadata) {
        check_span(event.action.metadata, size);
    }
}

static void check_error_event(void) {
    check_field(event.error.version, event.error.version_len, A2UI_VERSION_CAP);
    check_field(event.error.code, event.error.code_len, A2UI_CODE_CAP);
    check_field(event.error.surface_id, event.error.surface_id_len, A2UI_SURFACE_CAP);
    check_field(event.error.path, event.error.path_len, A2UI_PATH_CAP);
    check_field(event.error.message, event.error.message_len, A2UI_MESSAGE_CAP);
}

static bool is_raw_kind(a2ui_in_kind_t kind) {
    return kind == A2UI_IN_RENDERER_FUNCTION_RESPONSE || kind == A2UI_IN_CALL_AGENT_FUNCTION ||
           kind == A2UI_IN_DATA_MODEL_WRAPPER;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t line = {(const char *)data, size};
    bool accepted = a2ui_decode_line(&scratch, line, &event);
    if (!accepted) {
        if (event.kind != A2UI_IN_REFUSED || event.reason == A2UI_REASON_NONE) {
            __builtin_trap();
        }
        return 0;
    }
    if (event.reason != A2UI_REASON_NONE) {
        __builtin_trap();
    }
    check_span(event.raw_line, size);
    if (event.kind == A2UI_IN_ACTION) {
        check_action_event(size);
    } else if (event.kind == A2UI_IN_ERROR) {
        check_error_event();
    } else if (!is_raw_kind(event.kind)) {
        __builtin_trap();
    }
    return 0;
}
