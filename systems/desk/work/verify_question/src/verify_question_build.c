#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/parse.h"
#include "lib/base/core/str.h"
#include "lib/base/core/units.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/jw/jw.h"
#include "systems/desk/work/catalog/work_catalog.h"
#include "systems/desk/work/verify_question/src/verify_question_internal.h"
#include "systems/desk/work/verify_question/verify_question.h"

enum {
    JSON_QUOTES_BYTES = sizeof "\"\"" - 1,
    JSON_KEY_MARKS_BYTES = sizeof "\"\":" - 1,
    JSON_BRACKETS_BYTES = sizeof "[]" - 1,
    JSON_REGION_MARKS_BYTES = sizeof "[,,,]" - 1,
    JSON_SHORT_ESCAPE_BYTES = sizeof "\\\"" - 1,
    JSON_LONG_ESCAPE_BYTES = sizeof "\\u0000" - 1
};

typedef struct verify_question_parts {
    uint8_t question_id;
    const playbook_rect_t *region;
    const verify_question_target *target;
} verify_question_parts;

typedef struct verify_question_measure {
    size_t total_bytes;
    size_t prefix_bytes;
    size_t suffix_bytes;
} verify_question_measure;

static bool verify_question_utf8_ok(core_str_t text) {
    size_t offset = 0u;
    if (text.ptr == NULL) return text.len == 0u;
    while (offset < text.len) {
        size_t width = json_utf8_seq_len((const unsigned char *)text.ptr + offset, text.len - offset);
        if (width == 0u) return false;
        offset += width;
    }
    return true;
}

static bool verify_question_region_ok(const playbook_rect_t *region) {
    if (region == NULL) return false;
    if (region->width == 0u || region->height == 0u) return false;
    if ((uint32_t)region->pos_x + (uint32_t)region->width > PLAYBOOK_FRAME_W) return false;
    return (uint32_t)region->pos_y + (uint32_t)region->height <= PLAYBOOK_FRAME_H;
}

static verify_question_rc verify_question_label_target(const verify_question_target *target) {
    if (target == NULL) return VERIFY_QUESTION_BAD_TARGET;
    if (target->field_code != 0u || target->step_ids != NULL || target->step_count != 0u) {
        return VERIFY_QUESTION_BAD_TARGET;
    }
    if (target->label.ptr == NULL || target->label.len == 0u) return VERIFY_QUESTION_BAD_TARGET;
    if (target->label.len > PLAYBOOK_LABEL_MAX) return VERIFY_QUESTION_LABEL_TOO_LONG;
    if (!verify_question_utf8_ok(target->label)) return VERIFY_QUESTION_BAD_LABEL;
    return VERIFY_QUESTION_OK;
}

static verify_question_rc verify_question_preview_target(const verify_question_target *target) {
    if (target == NULL) return VERIFY_QUESTION_BAD_TARGET;
    if (target->label.ptr != NULL || target->label.len != 0u) return VERIFY_QUESTION_BAD_TARGET;
    if (target->step_ids != NULL || target->step_count != 0u) return VERIFY_QUESTION_BAD_TARGET;
    if (verify_question_field_name(target->field_code) == NULL) return VERIFY_QUESTION_UNKNOWN_FIELD;
    return VERIFY_QUESTION_OK;
}

static bool verify_question_extra_step_members(const verify_question_target *target) {
    if (target->label.ptr != NULL) return true;
    if (target->label.len != 0u) return true;
    return target->field_code != 0u;
}

static bool verify_question_step_ids_valid(const verify_question_target *target) {
    for (uint16_t index = 0u; index < target->step_count; index++) {
        if (target->step_ids[index] < 1u || target->step_ids[index] > PLAYBOOK_STEPS_MAX) return false;
    }
    return true;
}

static verify_question_rc verify_question_steps_target(const verify_question_target *target) {
    if (target == NULL) return VERIFY_QUESTION_BAD_TARGET;
    if (verify_question_extra_step_members(target)) return VERIFY_QUESTION_BAD_TARGET;
    if (target->step_ids == NULL) return VERIFY_QUESTION_BAD_TARGET;
    if (target->step_count == 0u) return VERIFY_QUESTION_BAD_TARGET;
    if (target->step_count > PLAYBOOK_STEPS_MAX) return VERIFY_QUESTION_TOO_MANY_STEPS;
    if (!verify_question_step_ids_valid(target)) return VERIFY_QUESTION_BAD_TARGET;
    return VERIFY_QUESTION_OK;
}

static verify_question_rc verify_question_target_ok(uint8_t question_id, const verify_question_target *target) {
    if (question_id == WORK_QID_LOCATE_CONTROL) return verify_question_label_target(target);
    if (question_id == WORK_QID_PREVIEW_MATCHES) return verify_question_preview_target(target);
    if (question_id == WORK_QID_CHOOSE_NEXT_STEP) return verify_question_steps_target(target);
    return target == NULL ? VERIFY_QUESTION_OK : VERIFY_QUESTION_BAD_TARGET;
}

static size_t verify_question_string_bytes(core_str_t text) {
    size_t total = JSON_QUOTES_BYTES;
    if (text.ptr == NULL) return total;
    for (size_t index = 0u; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (byte < ' ') total += JSON_LONG_ESCAPE_BYTES;
        else if (byte == '"' || byte == '\\') total += JSON_SHORT_ESCAPE_BYTES;
        else total += 1u;
    }
    return total;
}

static size_t verify_question_key_bytes(const char *key) {
    return strlen(key) + JSON_KEY_MARKS_BYTES;
}

static size_t verify_question_digits(uint32_t value) {
    size_t count = 1u;
    while (value >= CORE_DECIMAL_BASE) {
        value /= CORE_DECIMAL_BASE;
        count++;
    }
    return count;
}

static size_t verify_question_measure_region(const playbook_rect_t *region) {
    size_t digits = verify_question_digits(region->pos_x) + verify_question_digits(region->pos_y) +
                    verify_question_digits(region->width) + verify_question_digits(region->height);
    return verify_question_key_bytes("region") + JSON_REGION_MARKS_BYTES + digits;
}

static size_t verify_question_measure_answers(const verify_question_face *face) {
    size_t total = JSON_BRACKETS_BYTES + (size_t)face->answer_count - 1u;
    for (uint8_t index = 0u; index < face->answer_count; index++) {
        total += verify_question_string_bytes(core_str_from_cstr(face->answers[index]));
    }
    return total;
}

static size_t verify_question_measure_base(const verify_question_face *face, const playbook_rect_t *region) {
    size_t total = 1u;
    total += verify_question_key_bytes("question");
    total += verify_question_string_bytes(core_str_from_cstr(face->question_name));
    total += 1u;
    total += verify_question_measure_region(region);
    total += 1u;
    total += verify_question_key_bytes("answers");
    total += verify_question_measure_answers(face);
    return total;
}

static size_t verify_question_measure_steps(const verify_question_target *target) {
    size_t total = JSON_BRACKETS_BYTES + (size_t)target->step_count - 1u;
    for (uint16_t index = 0u; index < target->step_count; index++) {
        total += verify_question_digits(target->step_ids[index]);
    }
    return total;
}

static size_t verify_question_measure_target(const verify_question_parts *parts) {
    uint8_t question_id = parts->question_id;
    const verify_question_target *target = parts->target;
    if (question_id == WORK_QID_LOCATE_CONTROL) {
        return 1u + verify_question_key_bytes("label") + verify_question_string_bytes(target->label);
    }
    if (question_id == WORK_QID_PREVIEW_MATCHES) {
        const char *field_name = verify_question_field_name(target->field_code);
        return 1u + verify_question_key_bytes("field") +
               verify_question_string_bytes(core_str_from_cstr(field_name)) +
               1u + verify_question_key_bytes("text") + JSON_QUOTES_BYTES;
    }
    if (question_id == WORK_QID_CHOOSE_NEXT_STEP) {
        return 1u + verify_question_key_bytes("steps") + verify_question_measure_steps(target);
    }
    return 0u;
}

static void verify_question_measure_of(const verify_question_parts *parts, verify_question_measure *measure) {
    const verify_question_face *face = verify_question_face_of(parts->question_id);
    const char *rule = verify_question_rule_of(parts->question_id);
    size_t base = verify_question_measure_base(face, parts->region);
    size_t target_bytes = verify_question_measure_target(parts);
    size_t rule_bytes = 1u + verify_question_key_bytes("rule") + verify_question_string_bytes(core_str_from_cstr(rule));
    measure->total_bytes = base + target_bytes + rule_bytes + 1u;
    measure->suffix_bytes = parts->question_id == WORK_QID_PREVIEW_MATCHES ? 1u + rule_bytes + 1u : 0u;
    measure->prefix_bytes = measure->total_bytes - measure->suffix_bytes;
}

static void verify_question_put_string(json_writer_t *writer, const char *text) {
    json_w_string(writer, core_str_from_cstr(text));
}

static void verify_question_write_base(json_writer_t *writer, const verify_question_parts *parts) {
    const verify_question_face *face = verify_question_face_of(parts->question_id);
    const playbook_rect_t *region = parts->region;
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("question"));
    verify_question_put_string(writer, face->question_name);
    json_w_key(writer, core_str_from_cstr("region"));
    json_w_begin_array(writer);
    json_w_u64(writer, region->pos_x);
    json_w_u64(writer, region->pos_y);
    json_w_u64(writer, region->width);
    json_w_u64(writer, region->height);
    json_w_end_array(writer);
    json_w_key(writer, core_str_from_cstr("answers"));
    json_w_begin_array(writer);
    for (uint8_t index = 0u; index < face->answer_count; index++) {
        verify_question_put_string(writer, face->answers[index]);
    }
    json_w_end_array(writer);
}

static void verify_question_write_steps(json_writer_t *writer, const verify_question_target *target) {
    json_w_key(writer, core_str_from_cstr("steps"));
    json_w_begin_array(writer);
    for (uint16_t index = 0u; index < target->step_count; index++) {
        json_w_u64(writer, target->step_ids[index]);
    }
    json_w_end_array(writer);
}

static void verify_question_write_target(json_writer_t *writer, const verify_question_parts *parts) {
    const verify_question_target *target = parts->target;
    if (parts->question_id == WORK_QID_LOCATE_CONTROL) {
        json_w_key(writer, core_str_from_cstr("label"));
        json_w_string(writer, target->label);
        return;
    }
    if (parts->question_id == WORK_QID_PREVIEW_MATCHES) {
        const char *field_name = verify_question_field_name(target->field_code);
        json_w_key(writer, core_str_from_cstr("field"));
        verify_question_put_string(writer, field_name);
        json_w_key(writer, core_str_from_cstr("text"));
        json_w_string(writer, (core_str_t){NULL, 0u});
        return;
    }
    if (parts->question_id == WORK_QID_CHOOSE_NEXT_STEP) verify_question_write_steps(writer, target);
}

static void verify_question_write_rule(json_writer_t *writer, uint8_t question_id) {
    json_w_key(writer, core_str_from_cstr("rule"));
    verify_question_put_string(writer, verify_question_rule_of(question_id));
    json_w_end_object(writer);
}

static bool verify_question_finish(const core_buf_t *buffer, char *storage, size_t total_bytes) {
    if (!core_buf_overflow(buffer) || core_buf_len(buffer) != total_bytes - 1u) return false;
    storage[total_bytes - 1u] = '}';
    return true;
}

static bool verify_question_render(const verify_question_parts *parts, verify_question_output *out,
                                   const verify_question_measure *measure) {
    core_buf_t buffer;
    json_writer_t writer;
    if (!core_buf_init(&buffer, out->buffer, out->capacity)) return false;
    if (!json_w_init(&writer, &buffer)) return false;
    verify_question_write_base(&writer, parts);
    verify_question_write_target(&writer, parts);
    verify_question_write_rule(&writer, parts->question_id);
    if (json_w_done(&writer)) return true;
    return verify_question_finish(&buffer, out->buffer, measure->total_bytes);
}

static verify_question_rc verify_question_check(uint8_t question_id, const playbook_rect_t *region,
                                                 const verify_question_target *target) {
    if (verify_question_face_of(question_id) == NULL) return VERIFY_QUESTION_UNKNOWN_QUESTION;
    if (!verify_question_region_ok(region)) return VERIFY_QUESTION_BAD_REGION;
    return verify_question_target_ok(question_id, target);
}

static verify_question_rc verify_question_emit(const verify_question_parts *parts, verify_question_output *out,
                                                const verify_question_measure *measure) {
    if (out->capacity < measure->total_bytes) return VERIFY_QUESTION_OUTPUT_TOO_SMALL;
    if (!verify_question_render(parts, out, measure)) return VERIFY_QUESTION_OUTPUT_TOO_SMALL;
    out->prefix_bytes = measure->prefix_bytes;
    out->suffix_bytes = measure->suffix_bytes;
    return VERIFY_QUESTION_OK;
}

verify_question_rc verify_question_build(uint8_t question_id, const playbook_rect_t *region,
                                          const verify_question_target *target,
                                          verify_question_output *out) {
    verify_question_parts parts = {question_id, region, target};
    verify_question_measure measure;
    verify_question_rc refused;
    if (out == NULL) return VERIFY_QUESTION_BAD_ARG;
    out->prefix_bytes = 0u;
    out->suffix_bytes = 0u;
    if (out->capacity > 0u && out->buffer == NULL) return VERIFY_QUESTION_BAD_ARG;
    refused = verify_question_check(question_id, region, target);
    if (refused != VERIFY_QUESTION_OK) return refused;
    verify_question_measure_of(&parts, &measure);
    return verify_question_emit(&parts, out, &measure);
}
