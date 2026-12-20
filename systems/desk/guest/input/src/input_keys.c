#include "systems/desk/guest/input/src/input_glue.h"

typedef struct input_ascii_entry {
    uint8_t ch_code;
    uint8_t key_code;
    uint8_t shift;
    uint8_t reserved;
} input_ascii_entry;

static const input_ascii_entry input_ascii_punct[] = {
    {' ', GUEST_KEY_SPACE, 0, 0},       {'\n', GUEST_KEY_ENTER, 0, 0},     {'\t', GUEST_KEY_TAB, 0, 0},
    {'-', GUEST_KEY_MINUS, 0, 0},       {'_', GUEST_KEY_MINUS, 1, 0},      {'=', GUEST_KEY_EQUAL, 0, 0},
    {'+', GUEST_KEY_EQUAL, 1, 0},       {'[', GUEST_KEY_LBRACKET, 0, 0},   {'{', GUEST_KEY_LBRACKET, 1, 0},
    {']', GUEST_KEY_RBRACKET, 0, 0},    {'}', GUEST_KEY_RBRACKET, 1, 0},   {'\\', GUEST_KEY_BACKSLASH, 0, 0},
    {'|', GUEST_KEY_BACKSLASH, 1, 0},   {';', GUEST_KEY_SEMICOLON, 0, 0},  {':', GUEST_KEY_SEMICOLON, 1, 0},
    {'\'', GUEST_KEY_APOSTROPHE, 0, 0}, {'"', GUEST_KEY_APOSTROPHE, 1, 0}, {'`', GUEST_KEY_GRAVE, 0, 0},
    {'~', GUEST_KEY_GRAVE, 1, 0},       {',', GUEST_KEY_COMMA, 0, 0},      {'<', GUEST_KEY_COMMA, 1, 0},
    {'.', GUEST_KEY_PERIOD, 0, 0},      {'>', GUEST_KEY_PERIOD, 1, 0},     {'/', GUEST_KEY_SLASH, 0, 0},
    {'?', GUEST_KEY_SLASH, 1, 0},       {'!', GUEST_KEY_1, 1, 0},          {'@', GUEST_KEY_2, 1, 0},
    {'#', GUEST_KEY_3, 1, 0},           {'$', GUEST_KEY_4, 1, 0},          {'%', GUEST_KEY_5, 1, 0},
    {'^', GUEST_KEY_6, 1, 0},           {'&', GUEST_KEY_7, 1, 0},          {'*', GUEST_KEY_8, 1, 0},
    {'(', GUEST_KEY_9, 1, 0},           {')', GUEST_KEY_0, 1, 0},
};

static const uint16_t input_ctrl_blocked[] = {
    GUEST_KEY_L, GUEST_KEY_T, GUEST_KEY_N, GUEST_KEY_W, GUEST_KEY_J,
    GUEST_KEY_H, GUEST_KEY_U, GUEST_KEY_P, GUEST_KEY_S, GUEST_KEY_Q,
    GUEST_KEY_R,
};

static bool input_key_in_list(uint16_t key_code, const uint16_t *list, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (list[index] == key_code) return true;
    }
    return false;
}

static bool input_is_ctrl_chord(uint16_t key_code, bool has_shift, bool has_alt) {
    size_t blocked_count = sizeof input_ctrl_blocked / sizeof input_ctrl_blocked[0];
    if (input_key_in_list(key_code, input_ctrl_blocked, blocked_count)) return true;
    if (has_shift && (key_code == GUEST_KEY_I || key_code == GUEST_KEY_C)) return true;
    if (has_alt && key_code == GUEST_KEY_DELETE) return true;
    return has_alt && key_code >= GUEST_KEY_F1 && key_code <= GUEST_KEY_F12;
}

static bool input_is_alt_chord(uint16_t key_code) {
    return key_code == GUEST_KEY_D || key_code == GUEST_KEY_F4 || key_code == GUEST_KEY_TAB;
}

bool input_is_refused_chord(uint16_t key_code, uint8_t modifiers) {
    bool has_shift = (modifiers & GUEST_MOD_SHIFT) != 0;
    bool has_ctrl = (modifiers & GUEST_MOD_CTRL) != 0;
    bool has_alt = (modifiers & GUEST_MOD_ALT) != 0;
    if (key_code == GUEST_KEY_SUPER || (modifiers & GUEST_MOD_SUPER) != 0) return true;
    if (key_code == GUEST_KEY_F12 || key_code == GUEST_KEY_F6 || key_code == GUEST_KEY_F5) return true;
    if (has_ctrl && input_is_ctrl_chord(key_code, has_shift, has_alt)) return true;
    return has_alt && input_is_alt_chord(key_code);
}

input_problem input_key_wanted_problem(const guest_input_key_wanted *event) {
    input_problem problem = {0, 0};
    if (input_is_refused_chord(event->key_code, event->modifiers)) {
        problem.reason = GUEST_REFUSE_CHORD;
        problem.detail = event->key_code;
        return problem;
    }
    if ((event->modifiers & ~GUEST_MOD_MASK) != 0 || event->key_code < GUEST_KEY_A ||
        event->key_code > GUEST_KEY_F12) {
        problem.reason = GUEST_REFUSE_BAD_KEY;
        problem.detail = event->key_code;
    }
    return problem;
}

static bool input_utf8_cont(uint8_t byte_val) {
    return (byte_val & 0xC0u) == 0x80u;
}

static bool input_utf8_two(const uint8_t *bytes, uint32_t length, uint32_t *consumed, uint32_t *code_point) {
    if (length < 2 || !input_utf8_cont(bytes[1])) return false;
    *code_point = ((uint32_t)(bytes[0] & 0x1Fu) << 6) | (uint32_t)(bytes[1] & 0x3Fu);
    *consumed = 2;
    return true;
}

static bool input_utf8_three(const uint8_t *bytes, uint32_t length, uint32_t *consumed, uint32_t *code_point) {
    uint32_t value;
    if (length < 3 || !input_utf8_cont(bytes[1]) || !input_utf8_cont(bytes[2])) return false;
    value = ((uint32_t)(bytes[0] & 0x0Fu) << 12) | ((uint32_t)(bytes[1] & 0x3Fu) << 6);
    value |= (uint32_t)(bytes[2] & 0x3Fu);
    *code_point = value;
    *consumed = 3;
    return value >= 0x0800u && (value < 0xD800u || value > 0xDFFFu);
}

static bool input_utf8_four(const uint8_t *bytes, uint32_t length, uint32_t *consumed, uint32_t *code_point) {
    uint32_t value;
    if (length < 4 || !input_utf8_cont(bytes[1]) || !input_utf8_cont(bytes[2]) || !input_utf8_cont(bytes[3])) {
        return false;
    }
    value = ((uint32_t)(bytes[0] & 0x07u) << 18) | ((uint32_t)(bytes[1] & 0x3Fu) << 12);
    value |= ((uint32_t)(bytes[2] & 0x3Fu) << 6) | (uint32_t)(bytes[3] & 0x3Fu);
    *code_point = value;
    *consumed = 4;
    return value >= 0x10000u && value <= 0x10FFFFu;
}

bool input_decode_utf8(const uint8_t *bytes, uint32_t length, uint32_t *consumed, uint32_t *code_point) {
    uint8_t lead;
    if (length == 0) return false;
    lead = bytes[0];
    if (lead < 0x80u) {
        *code_point = lead;
        *consumed = 1;
        return true;
    }
    if (lead >= 0xC2u && lead <= 0xDFu) return input_utf8_two(bytes, length, consumed, code_point);
    if (lead >= 0xE0u && lead <= 0xEFu) return input_utf8_three(bytes, length, consumed, code_point);
    if (lead >= 0xF0u && lead <= 0xF4u) return input_utf8_four(bytes, length, consumed, code_point);
    return false;
}

bool input_text_valid(const uint8_t *bytes, uint32_t length) {
    uint32_t pos = 0;
    if (length == 0 || length > GUEST_TEXT_MAX) return false;
    while (pos < length) {
        uint32_t consumed = 0;
        uint32_t code_point = 0;
        if (!input_decode_utf8(bytes + pos, length - pos, &consumed, &code_point)) return false;
        if (code_point < 0x20u && code_point != '\n' && code_point != '\t') return false;
        if (code_point == 0x7Fu) return false;
        pos += consumed;
    }
    return true;
}

static bool input_ascii_alpha(uint32_t code_point, uint16_t *key_code, bool *shift) {
    for (uint16_t offset = 0; offset < 26u; offset++) {
        if (code_point == (uint32_t)'a' + offset) {
            *key_code = GUEST_KEY_A + offset;
            *shift = false;
            return true;
        }
        if (code_point == (uint32_t)'A' + offset) {
            *key_code = GUEST_KEY_A + offset;
            *shift = true;
            return true;
        }
    }
    return false;
}

static bool input_ascii_alnum(uint32_t code_point, uint16_t *key_code, bool *shift) {
    if (input_ascii_alpha(code_point, key_code, shift)) return true;
    for (uint16_t digit = 0; digit < 10u; digit++) {
        if (code_point == (uint32_t)'0' + digit) {
            *key_code = GUEST_KEY_0 + digit;
            *shift = false;
            return true;
        }
    }
    return false;
}

bool input_ascii_key(uint32_t code_point, uint16_t *key_code, bool *shift) {
    size_t count = sizeof input_ascii_punct / sizeof input_ascii_punct[0];
    if (input_ascii_alnum(code_point, key_code, shift)) return true;
    for (size_t index = 0; index < count; index++) {
        if (input_ascii_punct[index].ch_code == code_point) {
            *key_code = input_ascii_punct[index].key_code;
            *shift = input_ascii_punct[index].shift != 0;
            return true;
        }
    }
    return false;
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

static const uint16_t input_hex_keys[16] = {
    GUEST_KEY_0, GUEST_KEY_1, GUEST_KEY_2, GUEST_KEY_3, GUEST_KEY_4, GUEST_KEY_5, GUEST_KEY_6, GUEST_KEY_7,
    GUEST_KEY_8, GUEST_KEY_9, GUEST_KEY_A, GUEST_KEY_B, GUEST_KEY_C, GUEST_KEY_D, GUEST_KEY_E, GUEST_KEY_F,
};

static uint16_t input_hex_key(uint32_t nibble) {
    return input_hex_keys[nibble & 0x0Fu];
}

static void input_push_hex_digits(uint32_t code_point, input_key_step *queue, uint32_t *count) {
    uint32_t digits[6];
    uint32_t digit_count = 0;
    uint32_t remaining = code_point;
    while (remaining > 0 && digit_count < 6) {
        digits[digit_count] = remaining & 0x0Fu;
        digit_count += 1u;
        remaining >>= 4;
    }
    while (digit_count > 0) {
        digit_count -= 1u;
        uint16_t hex_key = input_hex_key(digits[digit_count]);
        input_push_step(queue, count, hex_key, 1);
        input_push_step(queue, count, hex_key, 0);
    }
}

static void input_fill_unicode_entry(uint32_t code_point, input_key_step *queue, uint32_t *count) {
    input_push_step(queue, count, GUEST_KEY_CTRL, 1);
    input_push_step(queue, count, GUEST_KEY_SHIFT, 1);
    input_push_step(queue, count, GUEST_KEY_U, 1);
    input_push_step(queue, count, GUEST_KEY_U, 0);
    input_push_step(queue, count, GUEST_KEY_SHIFT, 0);
    input_push_step(queue, count, GUEST_KEY_CTRL, 0);
    input_push_hex_digits(code_point, queue, count);
    input_push_step(queue, count, GUEST_KEY_ENTER, 1);
    input_push_step(queue, count, GUEST_KEY_ENTER, 0);
}

void input_fill_codepoint(uint32_t code_point, input_key_step *queue, uint32_t *count) {
    uint16_t key_code = 0;
    bool shift = false;
    *count = 0;
    if (input_ascii_key(code_point, &key_code, &shift)) {
        if (shift) input_push_step(queue, count, GUEST_KEY_SHIFT, 1);
        input_push_step(queue, count, key_code, 1);
        input_push_step(queue, count, key_code, 0);
        if (shift) input_push_step(queue, count, GUEST_KEY_SHIFT, 0);
        return;
    }
    input_fill_unicode_entry(code_point, queue, count);
}
