#include <stddef.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "systems/desk/work/run_rules/run_rules.h"

typedef struct run_field_name_row {
    const char *name;
    uint8_t code;
} run_field_name_row;

static const run_field_name_row run_field_names[] = {
    {"title", WORK_FIELD_TITLE},
    {"short_text", WORK_FIELD_SHORT_TEXT},
    {"body_text", WORK_FIELD_BODY_TEXT},
    {"event_date", WORK_FIELD_EVENT_DATE},
    {"event_time", WORK_FIELD_EVENT_TIME},
    {"lineup", WORK_FIELD_LINEUP},
    {"dress_code", WORK_FIELD_DRESS_CODE},
    {"ticket_note", WORK_FIELD_TICKET_NOTE},
    {"event_url", WORK_FIELD_EVENT_URL},
    {"image_1", WORK_FIELD_IMAGE_COUNT},
    {"image_2", WORK_FIELD_IMAGE_COUNT},
    {"image_3", WORK_FIELD_IMAGE_COUNT},
    {"image_4", WORK_FIELD_IMAGE_COUNT},
};

bool run_step_kind_ok(uint8_t kind) {
    return kind >= WORK_STEP_MOVE && kind <= WORK_STEP_MAX;
}

static bool run_step_spare_zero(const work_step *step) {
    for (uint32_t index = 0u; index < sizeof step->reserved; index++) {
        if (step->reserved[index] != 0u) return false;
    }
    return true;
}

static bool run_step_valid(const work_step *step) {
    if (!run_step_kind_ok(step->kind)) return false;
    return step->question_code <= WORK_QID_MAX && run_step_spare_zero(step);
}

bool run_playbook_header_ok(const work_playbook_loaded *header, uint32_t tail_bytes) {
    uint32_t expected;
    if (header == NULL || header->step_count == 0 || header->step_count > WORK_STEPS_MAX) return false;
    if (header->gate_step >= header->step_count) return false;
    expected = (uint32_t)header->step_count * WORK_STEP_BYTES;
    return tail_bytes == expected;
}

bool run_steps_array_ok(const work_step *steps, uint16_t count) {
    uint16_t index;
    if (steps == NULL || count == 0 || count > WORK_STEPS_MAX) return false;
    for (index = 0; index < count; index++) {
        if (!run_step_valid(&steps[index])) return false;
    }
    return true;
}

bool run_tail_steps_ok(const unsigned char *tail, uint32_t tail_bytes, uint16_t count) {
    uint16_t index;
    work_step step;
    if (count == 0u || count > WORK_STEPS_MAX) return false;
    if (tail == NULL || tail_bytes != (uint32_t)count * WORK_STEP_BYTES) return false;
    for (index = 0; index < count; index++) {
        memcpy(&step, tail + (uint32_t)index * WORK_STEP_BYTES, sizeof step);
        if (!run_step_valid(&step)) return false;
    }
    return true;
}

bool run_step_is_gate(const work_step *steps, uint16_t step_count, uint16_t gate_step, uint16_t step_index) {
    if (step_index >= step_count || step_index >= WORK_STEPS_MAX) return false;
    return step_index == gate_step && (steps[step_index].flags & WORK_STEP_FLAG_SUBMIT) != 0u;
}

uint32_t run_effective_step_cap(uint32_t step_cap) {
    if (step_cap == 0u || step_cap > WORK_STEPS_MAX) return WORK_STEPS_MAX;
    return step_cap;
}

uint32_t run_add_ticks_sat(uint32_t base, uint32_t delta) {
    if (UINT32_MAX - base < delta) return UINT32_MAX;
    return base + delta;
}

uint8_t run_step_question(const work_step *step) {
    if (step->question_code >= WORK_QID_SESSION_ALIVE && step->question_code <= WORK_QID_MAX) {
        return step->question_code;
    }
    if ((step->flags & WORK_STEP_FLAG_LANDMARK) != 0u) return WORK_QID_SESSION_ALIVE;
    if ((step->flags & WORK_STEP_FLAG_PREVIEW) != 0u) return WORK_QID_PREVIEW_MATCHES;
    if ((step->flags & WORK_STEP_FLAG_SUBMIT) != 0u) return WORK_QID_SUBMIT_READY;
    return WORK_QID_SCREEN_MATCHES;
}

uint32_t run_clock_delta(uint8_t fresh, uint32_t missed) {
    if (fresh != 0u) return 1u;
    return missed == UINT32_MAX ? UINT32_MAX : missed + 1u;
}

uint8_t run_stop_for_qid(uint8_t qid) {
    if (qid == WORK_QID_SESSION_ALIVE) return WORK_STOP_LANDMARK_FAILED;
    if (qid == WORK_QID_PREVIEW_MATCHES) return WORK_STOP_PREVIEW_DIFFERS;
    if (qid == WORK_QID_SUBMIT_READY) return WORK_STOP_SUBMIT_GATE_CLOSED;
    return WORK_STOP_UNEXPECTED_SCREEN;
}

bool run_answer_is_unavailable(uint8_t answer_code) {
    return answer_code == WORK_VERIFY_UNAVAILABLE || answer_code == WORK_VERIFY_BAD_REPLY ||
           answer_code == 0u || answer_code > WORK_VERIFY_MAX;
}

bool run_answer_is_negative(uint8_t answer_code) {
    return answer_code == WORK_VERIFY_NO || answer_code == WORK_VERIFY_ABSENT ||
           answer_code == WORK_VERIFY_AMBIGUOUS;
}

bool run_mods_entries_ok(const work_step *steps, const unsigned char *mods, uint16_t count) {
    for (uint16_t idx = 0u; idx < count; idx++) {
        uint8_t mod = mods[idx];
        bool bad = steps[idx].kind == WORK_STEP_KEY ? !run_key_chord_allowed(steps[idx].key_code, mod) : mod != 0u;
        if (bad) return false;
    }
    return true;
}

bool run_key_chord_allowed(uint16_t key_code, uint8_t modifiers) {
    if (modifiers == RUN_RULES_MOD_SHIFT) return key_code == RUN_RULES_KEY_TAB;
    if (modifiers != 0u) return false;
    return key_code == RUN_RULES_KEY_ENTER || key_code == RUN_RULES_KEY_TAB || key_code == RUN_RULES_KEY_ESCAPE ||
           key_code == RUN_RULES_KEY_BACKSPACE || key_code == RUN_RULES_KEY_ARROW_DOWN ||
           key_code == RUN_RULES_KEY_ARROW_UP || key_code == RUN_RULES_KEY_SPACE;
}

uint16_t run_cstr_len(const char *text, uint16_t limit) {
    uint16_t length = 0;
    while (length < limit && text[length] != '\0') {
        length += 1u;
    }
    return length;
}

uint16_t run_u16_of(uint32_t value) {
    uint16_t out = 0u;
    if (value > UINT16_MAX) return 0u;
    memcpy(&out, &value, sizeof out);
    return out;
}

bool run_ref_allowed(uint8_t step_kind, const char *text_ref) {
    uint8_t code = run_field_code_for_ref(text_ref);
    if (step_kind == WORK_STEP_TYPE) return code >= WORK_FIELD_TITLE && code <= WORK_FIELD_EVENT_URL;
    if (step_kind == WORK_STEP_UPLOAD) return code == WORK_FIELD_IMAGE_COUNT;
    return false;
}

uint8_t run_field_code_for_ref(const char *text_ref) {
    uint16_t length = run_cstr_len(text_ref, WORK_NAME_BYTES);
    uint32_t row_count = sizeof run_field_names / sizeof run_field_names[0];
    for (uint32_t index = 0; index < row_count; index++) {
        size_t name_len = strlen(run_field_names[index].name);
        if (name_len == length && memcmp(text_ref, run_field_names[index].name, name_len) == 0) {
            return run_field_names[index].code;
        }
    }
    return WORK_FIELD_NONE;
}

uint8_t run_media_slot_idx(const char *text_ref) {
    static const char *const names[] = {"image_1", "image_2", "image_3", "image_4"};
    uint16_t length = run_cstr_len(text_ref, WORK_NAME_BYTES);
    for (uint8_t idx = 0u; idx < sizeof names / sizeof names[0]; idx++) {
        if (length == WORK_MEDIA_NAME_BYTES && memcmp(text_ref, names[idx], WORK_MEDIA_NAME_BYTES) == 0) return idx;
    }
    return UINT8_MAX;
}

void run_write_media_path(unsigned char *tail, const char *dir, uint32_t dir_len, uint8_t slot_idx) {
    static const unsigned char digits[] = {'1', '2', '3', '4'};
    uint32_t sep = (dir_len == 1u && dir[0] == '/') ? 0u : 1u;
    memcpy(tail, dir, dir_len);
    if (sep != 0u) tail[dir_len] = '/';
    memcpy(tail + dir_len + sep, "image_1", WORK_MEDIA_NAME_BYTES);
    tail[dir_len + sep + WORK_MEDIA_NAME_DIGIT_AT] = digits[slot_idx];
}

static bool run_media_byte_ok(const unsigned char *bytes, uint16_t idx, uint16_t len) {
    if (core_ascii_control(bytes[idx])) return false;
    return !(idx + 1u < len && bytes[idx] == '.' && bytes[idx + 1u] == '.');
}

bool run_media_dir_valid(const unsigned char *bytes, uint16_t len) {
    if (bytes == NULL || len == 0u || len > WORK_MEDIA_DIR_MAX || bytes[0] != '/') return false;
    if (len > 1u && bytes[len - 1u] == '/') return false;
    for (uint16_t idx = 0u; idx < len; idx++) {
        if (!run_media_byte_ok(bytes, idx, len)) return false;
    }
    return true;
}

void run_record_step_code(uint16_t *indices, uint8_t *codes, uint16_t *count, uint16_t step_index) {
    uint8_t code = codes[WORK_TYPED_FIELDS_MAX];
    for (uint16_t slot = 0; slot < *count; slot++) {
        if (codes[slot] == code) {
            indices[slot] = step_index;
            return;
        }
    }
    if (*count < WORK_TYPED_FIELDS_MAX) {
        indices[*count] = step_index;
        codes[*count] = code;
        *count += 1u;
    }
}

bool run_job_is_bound(uint8_t bound_valid, const uint8_t *bound_job_id, const uint8_t *job_id) {
    return bound_valid != 0u && memcmp(bound_job_id, job_id, WORK_JOB_ID_BYTES) == 0;
}

const work_content_field *run_find_bound_field(const work_content_field *fields, uint16_t field_count,
                                               uint8_t field_code) {
    uint16_t count = field_count <= WORK_CONTENT_TEXT_FIELDS_MAX
                         ? field_count : WORK_CONTENT_TEXT_FIELDS_MAX;
    for (uint16_t idx = 0u; idx < count; idx++) {
        if (fields[idx].field_code == field_code) return &fields[idx];
    }
    return NULL;
}

uint32_t run_pack_playbook(const work_playbook_loaded *header, const work_step *steps,
                           unsigned char *buffer, uint32_t buffer_bytes) {
    uint32_t tail_bytes;
    uint32_t total;
    if (header == NULL || buffer == NULL || header->step_count == 0u || header->step_count > WORK_STEPS_MAX) {
        return 0;
    }
    if (header->gate_step >= header->step_count || !run_steps_array_ok(steps, header->step_count)) return 0;
    tail_bytes = (uint32_t)header->step_count * WORK_STEP_BYTES;
    total = WORK_PLAYBOOK_LOADED_BYTES + tail_bytes;
    if (total > buffer_bytes) return 0;
    memcpy(buffer, header, WORK_PLAYBOOK_LOADED_BYTES);
    memcpy(buffer + WORK_PLAYBOOK_LOADED_BYTES, steps, tail_bytes);
    return total;
}

uint32_t run_pack_playbook_mods(const work_playbook_mods_set *header, const uint8_t *mods,
                                unsigned char *buffer, uint32_t buffer_bytes) {
    uint32_t total;
    if (header == NULL || mods == NULL || buffer == NULL || header->step_count == 0u ||
        header->step_count > WORK_STEPS_MAX) return 0u;
    total = WORK_PLAYBOOK_MODS_SET_BYTES + header->step_count;
    if (total > buffer_bytes) return 0u;
    memcpy(buffer, header, WORK_PLAYBOOK_MODS_SET_BYTES);
    memcpy(buffer + WORK_PLAYBOOK_MODS_SET_BYTES, mods, header->step_count);
    return total;
}
