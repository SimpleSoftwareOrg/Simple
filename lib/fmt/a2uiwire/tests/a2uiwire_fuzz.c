#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/a2uiwire/a2uiwire.h"

enum { FUZZ_LINE_ROOM = 512, FUZZ_NUMBER_ROOM = 40, FUZZ_SESSION = 16, FUZZ_SURE_DIGITS = 9 };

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

static void require(bool holds) {
    if (!holds) {
        __builtin_trap();
    }
}

static core_str_t line_around(char *room, const char *before, const char *number, const char *after) {
    core_buf_t line;
    require(core_buf_init(&line, room, FUZZ_LINE_ROOM));
    core_buf_put_str(&line, core_str_from_cstr(before));
    core_buf_put_str(&line, core_str_from_cstr(number));
    core_buf_put_str(&line, core_str_from_cstr(after));
    return core_buf_str(&line);
}

static void number_from(char *number, const uint8_t *data, size_t size) {
    static const char letters[] = "0123456789abcdefABCDEFg-+ .x";
    memset(number, 0, FUZZ_NUMBER_ROOM);
    memcpy(number, "0123456789abcdef-4294967295", sizeof "0123456789abcdef-4294967295");
    for (size_t place = 0; place + 1u < size; place += 2u) {
        number[data[place] % (FUZZ_NUMBER_ROOM - 1u)] = letters[data[place + 1u] % sizeof letters];
    }
}

static bool surely_right(const char *number) {
    size_t digits = strspn(number, "0123456789abcdef");
    if (digits != FUZZ_SESSION || number[digits] != '-') {
        return false;
    }
    const char *input = number + digits + 1u;
    size_t length = strspn(input, "0123456789");
    return input[length] == '\0' && length > 0u && length <= FUZZ_SURE_DIGITS && (input[0] != '0' || length == 1u);
}

static void check_answer(core_str_t line, const a2ui_press_t *press) {
    static char answer_room[FUZZ_LINE_ROOM];
    core_buf_t answer;
    require(core_buf_init(&answer, answer_room, sizeof answer_room));
    require(a2ui_encode_answered(&answer, press) == A2UI_OUT_OK);
    core_str_t written = core_buf_str(&answer);
    require(line.len == written.len || line.len + 1u == written.len);
    require(memcmp(line.ptr, written.ptr, line.len) == 0);
}

static void check_press(const uint8_t *data, size_t size) {
    static char room[FUZZ_LINE_ROOM];
    char number[FUZZ_NUMBER_ROOM];
    a2ui_press_t press;
    a2ui_press_t answered;
    number_from(number, data, size);
    core_str_t line = line_around(room,
                                  "{\"version\":\"1.0\",\"action\":{\"name\":\"go\",\"surfaceId\":\"s\",\"sourceComponentId\":\"root\","
                                  "\"timestamp\":\"t\",\"metadata\":{\"extensions\":{\"org_simplesoftware_jui_press\":\"",
                                  number, "\"}}}}\n");
    require(a2ui_decode_line(&scratch, line, &event) && event.kind == A2UI_IN_ACTION);
    bool found = a2ui_press_of(&event, &press);
    require(found || !surely_right(number));
    line = line_around(room, "{\"version\":\"1.0\",\"juiAnswered\":{\"press\":\"", number, "\"}}\n");
    require(a2ui_answered_of(line, &answered) == found);
    require(answered.session == press.session && answered.input == press.input);
    if (found) {
        check_answer(line, &press);
    }
}

static bool is_raw_kind(a2ui_in_kind_t kind) {
    return kind == A2UI_IN_RENDERER_FUNCTION_RESPONSE || kind == A2UI_IN_CALL_AGENT_FUNCTION ||
           kind == A2UI_IN_DATA_MODEL_WRAPPER;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t line = {(const char *)data, size};
    a2ui_press_t press;
    check_press(data, size);
    if (a2ui_answered_of(line, &press)) {
        check_answer(line, &press);
    }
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
