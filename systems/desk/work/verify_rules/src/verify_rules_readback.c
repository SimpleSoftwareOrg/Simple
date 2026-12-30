#include <string.h>

#include "systems/desk/work/verify_rules/verify_rules.h"

uint16_t verify_rules_effective_max_tries(uint16_t value) {
    if (value == 0u) return WORK_READBACK_TRIES_DEFAULT;
    if (value > WORK_READBACK_TRIES_MAX) return WORK_READBACK_TRIES_MAX;
    return value;
}

uint16_t verify_rules_effective_spacing(uint16_t value) {
    if (value == 0u) return WORK_READBACK_SPACING_DEFAULT;
    if (value > WORK_READBACK_SPACING_MAX) return WORK_READBACK_SPACING_MAX;
    return value;
}

static bool verify_rules_rb_spare_zero(const work_step *step) {
    for (uint32_t index = 0u; index < sizeof step->reserved; index++) {
        if (step->reserved[index] != 0u) return false;
    }
    return true;
}

static bool verify_rules_rb_step_valid(const work_step *step) {
    if (step->kind < WORK_STEP_MOVE || step->kind > WORK_STEP_MAX) return false;
    if ((step->flags & WORK_STEP_FLAG_SUBMIT) != 0u) return false;
    if (step->question_code > WORK_QID_MAX) return false;
    return verify_rules_rb_spare_zero(step);
}

bool verify_rules_readback_header_ok(const work_readback_loaded *header, uint32_t tail_bytes) {
    uint32_t expected;
    if (header == NULL || header->step_count == 0u || header->step_count > WORK_READBACK_STEPS_MAX) return false;
    if (header->address_step >= header->step_count) return false;
    if (header->max_tries > WORK_READBACK_TRIES_MAX || header->spacing_ticks > WORK_READBACK_SPACING_MAX) {
        return false;
    }
    expected = (uint32_t)header->step_count * WORK_STEP_BYTES;
    return tail_bytes == expected;
}

bool verify_rules_readback_steps_ok(const work_step *steps, uint16_t count) {
    uint16_t index;
    if (steps == NULL || count == 0u || count > WORK_READBACK_STEPS_MAX) return false;
    for (index = 0; index < count; index++) {
        if (!verify_rules_rb_step_valid(&steps[index])) return false;
    }
    return true;
}

bool verify_rules_readback_tail_ok(const unsigned char *tail, uint32_t tail_bytes, uint16_t count) {
    uint16_t index;
    work_step step;
    if (tail == NULL || count == 0u || count > WORK_READBACK_STEPS_MAX) return false;
    if (tail_bytes != (uint32_t)count * WORK_STEP_BYTES) return false;
    for (index = 0; index < count; index++) {
        memcpy(&step, tail + (uint32_t)index * WORK_STEP_BYTES, sizeof step);
        if (!verify_rules_rb_step_valid(&step)) return false;
    }
    return true;
}

uint32_t verify_rules_pack_readback(const work_readback_loaded *header, const work_step *steps,
                                    unsigned char *buffer, uint32_t buffer_bytes) {
    uint32_t tail_bytes;
    uint32_t total;
    if (header == NULL || buffer == NULL || !verify_rules_readback_steps_ok(steps, header->step_count)) return 0u;
    if (header->address_step >= header->step_count) return 0u;
    if (header->max_tries > WORK_READBACK_TRIES_MAX || header->spacing_ticks > WORK_READBACK_SPACING_MAX) return 0u;
    tail_bytes = (uint32_t)header->step_count * WORK_STEP_BYTES;
    total = WORK_READBACK_LOADED_BYTES + tail_bytes;
    if (total > buffer_bytes) return 0u;
    memcpy(buffer, header, WORK_READBACK_LOADED_BYTES);
    memcpy(buffer + WORK_READBACK_LOADED_BYTES, steps, tail_bytes);
    return total;
}

uint16_t verify_rules_cstr_len(const char *text, uint16_t limit) {
    uint16_t length = 0;
    while (length < limit && text[length] != '\0') {
        length += 1u;
    }
    return length;
}

static bool verify_rules_ref_in(const char *text_ref, uint16_t text_len, const char *const *names, uint32_t count) {
    for (uint32_t index = 0u; index < count; index++) {
        size_t name_len = strlen(names[index]);
        if (name_len == text_len && memcmp(text_ref, names[index], name_len) == 0) return true;
    }
    return false;
}

bool verify_rules_ref_allowed(uint8_t step_kind, const char *text_ref, uint16_t text_len) {
    static const char *const field_names[] = {"title", "short_text", "body_text", "event_date", "event_time",
                                              "lineup", "dress_code", "ticket_note", "event_url"};
    static const char *const slot_names[] = {"image_1", "image_2", "image_3", "image_4"};
    if (text_ref == NULL) return false;
    if (step_kind == WORK_STEP_TYPE) return verify_rules_ref_in(text_ref, text_len, field_names, sizeof field_names / sizeof field_names[0]);
    if (step_kind == WORK_STEP_UPLOAD) return verify_rules_ref_in(text_ref, text_len, slot_names, sizeof slot_names / sizeof slot_names[0]);
    return false;
}
