#include "lib/fmt/jw/jw.h"
#include "lib/fmt/qmp/qmp.h"

static bool qcode_byte_ok(unsigned char byte) {
    bool lower = byte >= 'a' && byte <= 'z';
    bool digit = byte >= '0' && byte <= '9';
    return lower || digit || byte == '_';
}

static bool qcode_valid(core_str_t qcode) {
    if (qcode.ptr == NULL || qcode.len == 0u || qcode.len > QMP_QCODE_MAX) {
        return false;
    }
    for (size_t idx = 0u; idx < qcode.len; idx++) {
        if (!qcode_byte_ok((unsigned char)qcode.ptr[idx])) {
            return false;
        }
    }
    return true;
}

static bool filename_valid(core_str_t filename) {
    if (filename.ptr == NULL || filename.len == 0u) {
        return false;
    }
    for (size_t idx = 0u; idx < filename.len; idx++) {
        char chval = filename.ptr[idx];
        if (chval == '\0' || chval == '\n' || chval == '\r') {
            return false;
        }
    }
    return true;
}

static const char *button_name(qmp_button button) {
    switch (button) {
    case QMP_BTN_LEFT:
        return "left";
    case QMP_BTN_MIDDLE:
        return "middle";
    case QMP_BTN_RIGHT:
        return "right";
    case QMP_BTN_WHEEL_UP:
        return "wheel-up";
    case QMP_BTN_WHEEL_DOWN:
        return "wheel-down";
    case QMP_BTN_SIDE:
        return "side";
    case QMP_BTN_EXTRA:
        return "extra";
    default:
        return NULL;
    }
}

static qmp_codec_rc finish_line(json_writer_t *writer, core_buf_t *out) {
    if (!json_w_done(writer)) {
        return core_buf_overflow(out) ? QMP_CODEC_OVERFLOW : QMP_CODEC_UTF8;
    }
    core_buf_put_char(out, '\n');
    return core_buf_overflow(out) ? QMP_CODEC_OVERFLOW : QMP_CODEC_OK;
}

static void begin_command(json_writer_t *writer, const char *command) {
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("execute"));
    json_w_string(writer, core_str_from_cstr(command));
}

static void begin_input_events(json_writer_t *writer) {
    begin_command(writer, "input-send-event");
    json_w_key(writer, core_str_from_cstr("arguments"));
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("events"));
    json_w_begin_array(writer);
}

static void end_input_events(json_writer_t *writer) {
    json_w_end_array(writer);
    json_w_end_object(writer);
    json_w_end_object(writer);
}

static void write_abs_axis(json_writer_t *writer, const char *axis, uint16_t value) {
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("type"));
    json_w_string(writer, core_str_from_cstr("abs"));
    json_w_key(writer, core_str_from_cstr("data"));
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("axis"));
    json_w_string(writer, core_str_from_cstr(axis));
    json_w_key(writer, core_str_from_cstr("value"));
    json_w_u64(writer, value);
    json_w_end_object(writer);
    json_w_end_object(writer);
}

qmp_codec_rc qmp_encode_capabilities(core_buf_t *out) {
    json_writer_t writer;
    if (out == NULL || !json_w_init(&writer, out)) {
        return QMP_CODEC_ARG;
    }
    begin_command(&writer, "qmp_capabilities");
    json_w_end_object(&writer);
    return finish_line(&writer, out);
}

qmp_codec_rc qmp_encode_abs_move(core_buf_t *out, uint16_t pos_x, uint16_t pos_y) {
    json_writer_t writer;
    if (out == NULL || pos_x > QMP_ABS_AXIS_MAX || pos_y > QMP_ABS_AXIS_MAX) {
        return QMP_CODEC_ARG;
    }
    if (!json_w_init(&writer, out)) {
        return QMP_CODEC_ARG;
    }
    begin_input_events(&writer);
    write_abs_axis(&writer, "x", pos_x);
    write_abs_axis(&writer, "y", pos_y);
    end_input_events(&writer);
    return finish_line(&writer, out);
}

static void write_button_event(json_writer_t *writer, const char *label, bool down) {
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("type"));
    json_w_string(writer, core_str_from_cstr("btn"));
    json_w_key(writer, core_str_from_cstr("data"));
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("button"));
    json_w_string(writer, core_str_from_cstr(label));
    json_w_key(writer, core_str_from_cstr("down"));
    json_w_bool(writer, down);
    json_w_end_object(writer);
    json_w_end_object(writer);
}

static void write_key_event(json_writer_t *writer, core_str_t qcode, bool down) {
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("type"));
    json_w_string(writer, core_str_from_cstr("key"));
    json_w_key(writer, core_str_from_cstr("data"));
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("key"));
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("type"));
    json_w_string(writer, core_str_from_cstr("qcode"));
    json_w_key(writer, core_str_from_cstr("data"));
    json_w_string(writer, qcode);
    json_w_end_object(writer);
    json_w_key(writer, core_str_from_cstr("down"));
    json_w_bool(writer, down);
    json_w_end_object(writer);
    json_w_end_object(writer);
}

qmp_codec_rc qmp_encode_button(core_buf_t *out, qmp_button button, bool down) {
    json_writer_t writer;
    const char *label = button_name(button);
    if (out == NULL || label == NULL || !json_w_init(&writer, out)) {
        return QMP_CODEC_ARG;
    }
    begin_input_events(&writer);
    write_button_event(&writer, label, down);
    end_input_events(&writer);
    return finish_line(&writer, out);
}

qmp_codec_rc qmp_encode_key(core_buf_t *out, core_str_t qcode, bool down) {
    json_writer_t writer;
    if (out == NULL || !qcode_valid(qcode) || !json_w_init(&writer, out)) {
        return QMP_CODEC_ARG;
    }
    begin_input_events(&writer);
    write_key_event(&writer, qcode, down);
    end_input_events(&writer);
    return finish_line(&writer, out);
}

static bool qmp_ups_valid(const core_str_t *keys, size_t key_count, const qmp_button *buttons, size_t button_count) {
    for (size_t index = 0u; index < key_count; index++) {
        if (!qcode_valid(keys[index])) return false;
    }
    for (size_t index = 0u; index < button_count; index++) {
        if (button_name(buttons[index]) == NULL) return false;
    }
    return true;
}

qmp_codec_rc qmp_encode_ups(core_buf_t *out, const core_str_t *keys, size_t key_count,
                            const qmp_button *buttons, size_t button_count) {
    json_writer_t writer;
    if (out == NULL || !qmp_ups_valid(keys, key_count, buttons, button_count) || !json_w_init(&writer, out)) {
        return QMP_CODEC_ARG;
    }
    begin_input_events(&writer);
    for (size_t index = 0u; index < key_count; index++) write_key_event(&writer, keys[index], false);
    for (size_t index = 0u; index < button_count; index++) write_button_event(&writer, button_name(buttons[index]), false);
    end_input_events(&writer);
    return finish_line(&writer, out);
}

qmp_codec_rc qmp_encode_screendump(core_buf_t *out, core_str_t filename) {
    json_writer_t writer;
    if (out == NULL || !filename_valid(filename) || !json_w_init(&writer, out)) {
        return QMP_CODEC_ARG;
    }
    begin_command(&writer, "screendump");
    json_w_key(&writer, core_str_from_cstr("arguments"));
    json_w_begin_object(&writer);
    json_w_key(&writer, core_str_from_cstr("filename"));
    json_w_string(&writer, filename);
    json_w_key(&writer, core_str_from_cstr("format"));
    json_w_string(&writer, core_str_from_cstr("png"));
    json_w_end_object(&writer);
    json_w_end_object(&writer);
    return finish_line(&writer, out);
}
