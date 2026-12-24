#include "systems/desk/guest/input/src/input_glue.h"

static bool input_is_start_page(uint16_t key_code, uint8_t modifiers) {
    return key_code == GUEST_KEY_HOME && modifiers == GUEST_MOD_ALT;
}

bool input_is_refused_chord(uint16_t key_code, uint8_t modifiers) {
    bool has_shift = (modifiers & GUEST_MOD_SHIFT) != 0;
    bool has_other = (modifiers & (GUEST_MOD_CTRL | GUEST_MOD_ALT | GUEST_MOD_SUPER)) != 0;
    if (input_is_start_page(key_code, modifiers)) return false;
    if (key_code == GUEST_KEY_SUPER) return true;
    if (key_code >= GUEST_KEY_F1 && key_code <= GUEST_KEY_F12) return true;
    if (has_other) return true;
    return has_shift && key_code != GUEST_KEY_TAB;
}

static bool input_key_is_listed(uint16_t key_code) {
    switch (key_code) {
    case GUEST_KEY_SPACE:
    case GUEST_KEY_ENTER:
    case GUEST_KEY_TAB:
    case GUEST_KEY_BACKSPACE:
    case GUEST_KEY_ESCAPE:
    case GUEST_KEY_ARROW_UP:
    case GUEST_KEY_ARROW_DOWN:
        return true;
    default:
        return false;
    }
}

static bool input_key_is_sent(const guest_input_key_wanted *event) {
    return input_key_is_listed(event->key_code) || input_is_start_page(event->key_code, event->modifiers);
}

input_problem input_key_wanted_problem(const guest_input_key_wanted *event) {
    input_problem problem = {0, 0};
    if (input_is_refused_chord(event->key_code, event->modifiers)) {
        problem.reason = GUEST_REFUSE_CHORD;
        problem.detail = event->key_code;
        return problem;
    }
    if ((event->modifiers & ~GUEST_MOD_MASK) != 0 || !input_key_is_sent(event)) {
        problem.reason = GUEST_REFUSE_BAD_KEY;
        problem.detail = event->key_code;
    }
    return problem;
}

bool input_text_valid(const uint8_t *bytes, uint32_t length) {
    uint64_t steps = 0;
    if (length == 0 || length > GUEST_TEXT_MAX) return false;
    return key_plan_text_count(bytes, length, &steps);
}

bool input_text_fits_field(const uint8_t *bytes, uint32_t length) {
    for (uint32_t offset = 0; offset < length;) {
        uint32_t code_point = 0;
        uint32_t used = key_plan_decode(bytes + offset, length - offset, &code_point);
        if (used == 0 || !key_plan_goes_in(code_point)) return false;
        offset += used;
    }
    return true;
}

static void input_push_step(input_key_step *queue, uint32_t *count, uint16_t key_code, uint8_t pressed) {
    if (*count >= INPUT_QUEUE_MAX) return;
    queue[*count].key_code = key_code;
    queue[*count].pressed = pressed;
    queue[*count].reserved = 0;
    *count += 1u;
}

void input_fill_key_chord(const guest_input_key_wanted *event, input_key_step *queue, uint32_t *count) {
    *count = 0;
    if ((event->modifiers & GUEST_MOD_CTRL) != 0) input_push_step(queue, count, GUEST_KEY_CTRL, 1);
    if ((event->modifiers & GUEST_MOD_ALT) != 0) input_push_step(queue, count, GUEST_KEY_ALT, 1);
    if ((event->modifiers & GUEST_MOD_SHIFT) != 0) input_push_step(queue, count, GUEST_KEY_SHIFT, 1);
    input_push_step(queue, count, event->key_code, 1);
    input_push_step(queue, count, event->key_code, 0);
    if ((event->modifiers & GUEST_MOD_SHIFT) != 0) input_push_step(queue, count, GUEST_KEY_SHIFT, 0);
    if ((event->modifiers & GUEST_MOD_ALT) != 0) input_push_step(queue, count, GUEST_KEY_ALT, 0);
    if ((event->modifiers & GUEST_MOD_CTRL) != 0) input_push_step(queue, count, GUEST_KEY_CTRL, 0);
}
