#include "lib/fmt/jutf8/jutf8.h"
#include "systems/desk/shared/key_plan/key_plan.h"
#include "systems/desk/shared/key_plan/src/key_plan_tables.h"

enum {
    KEY_PLAN_HEX_DIGITS = 6,
    KEY_PLAN_HEX_BITS = 4,
    KEY_PLAN_HEX_MASK = 15,
    KEY_PLAN_C1_FIRST = 0x80,
    KEY_PLAN_C1_LAST = 0x9F,
    KEY_PLAN_DELETE = 0x7F,
    KEY_PLAN_LAST = 0x10FFFF
};

typedef struct key_plan_writer {
    key_plan_step *steps;
    uint32_t count;
} key_plan_writer;

static const uint16_t key_plan_hex_keys[] = {
    GUEST_KEY_0, GUEST_KEY_1, GUEST_KEY_2, GUEST_KEY_3, GUEST_KEY_4, GUEST_KEY_5, GUEST_KEY_6, GUEST_KEY_7,
    GUEST_KEY_8, GUEST_KEY_9, GUEST_KEY_A, GUEST_KEY_B, GUEST_KEY_C, GUEST_KEY_D, GUEST_KEY_E, GUEST_KEY_F,
};

uint32_t key_plan_decode(const uint8_t *bytes, size_t length, uint32_t *code_point) {
    static const uint8_t lead_masks[] = {0, 0x7F, 0x1F, 0x0F, 0x07};
    size_t used = length == 0 ? 0 : json_utf8_seq_len(bytes, length);
    if (used == 0) return 0;
    uint32_t value = (uint32_t)(bytes[0] & lead_masks[used]);
    uint32_t taken = 1;
    for (; taken < used; taken++) value = (value << UTF8_CONTINUATION_BITS) | (uint32_t)(bytes[taken] & UTF8_CONTINUATION_MASK);
    *code_point = value;
    return taken;
}

static bool key_plan_refused(uint32_t code_point) {
    if (code_point < ' ') return code_point != '\n' && code_point != '\t';
    if (code_point == KEY_PLAN_DELETE || code_point > KEY_PLAN_LAST) return true;
    if (code_point >= KEY_PLAN_C1_FIRST && code_point <= KEY_PLAN_C1_LAST) return true;
    return code_point >= UTF16_HIGH_SURROGATE_FIRST && code_point <= UTF16_LOW_SURROGATE_LAST;
}

static void key_plan_put(key_plan_writer *writer, uint16_t key_code, uint8_t pressed) {
    writer->steps[writer->count] = (key_plan_step){.key_code = key_code, .pressed = pressed};
    writer->count++;
}

static void key_plan_tap(key_plan_writer *writer, uint16_t key_code) {
    key_plan_put(writer, key_code, 1);
    key_plan_put(writer, key_code, 0);
}

static void key_plan_chord(key_plan_writer *writer, bool alt_right, key_plan_key key) {
    if (alt_right) key_plan_put(writer, GUEST_KEY_ALT_RIGHT, 1);
    if (key.shift) key_plan_put(writer, GUEST_KEY_SHIFT, 1);
    key_plan_tap(writer, key.key_code);
    if (key.shift) key_plan_put(writer, GUEST_KEY_SHIFT, 0);
    if (alt_right) key_plan_put(writer, GUEST_KEY_ALT_RIGHT, 0);
}

static void key_plan_hex(key_plan_writer *writer, uint32_t code_point) {
    bool started = false;
    for (uint32_t digit = KEY_PLAN_HEX_DIGITS; digit > 0; digit--) {
        uint32_t nibble = (code_point >> ((digit - 1u) * KEY_PLAN_HEX_BITS)) & KEY_PLAN_HEX_MASK;
        started = started || nibble != 0 || digit == 1u;
        if (started) key_plan_tap(writer, key_plan_hex_keys[nibble]);
    }
}

static void key_plan_number(key_plan_writer *writer, uint32_t code_point) {
    key_plan_put(writer, GUEST_KEY_CTRL, 1);
    key_plan_put(writer, GUEST_KEY_SHIFT, 1);
    key_plan_tap(writer, GUEST_KEY_U);
    key_plan_put(writer, GUEST_KEY_SHIFT, 0);
    key_plan_put(writer, GUEST_KEY_CTRL, 0);
    key_plan_hex(writer, code_point);
    key_plan_tap(writer, KEY_PLAN_NUMBER_CLOSE_KEY);
}

bool key_plan_needs_number(uint32_t code_point) {
    key_plan_key key;
    return !key_plan_refused(code_point) && !key_plan_ascii_key(code_point, &key) && !key_plan_alt_key(code_point, &key);
}

bool key_plan_goes_in(uint32_t code_point) {
    return code_point != '\t' && code_point != '\n' && !key_plan_needs_number(code_point);
}

uint32_t key_plan_code_point(uint32_t code_point, key_plan_step steps[KEY_PLAN_STEPS_MAX]) {
    key_plan_writer writer = {.steps = steps};
    key_plan_key key;
    if (key_plan_refused(code_point)) return 0;
    if (key_plan_ascii_key(code_point, &key)) key_plan_chord(&writer, false, key);
    else if (key_plan_alt_key(code_point, &key)) key_plan_chord(&writer, true, key);
    else key_plan_number(&writer, code_point);
    return writer.count;
}

bool key_plan_text_count(const uint8_t *bytes, size_t length, uint64_t *count) {
    key_plan_step steps[KEY_PLAN_STEPS_MAX];
    *count = 0;
    for (size_t offset = 0; offset < length;) {
        uint32_t code_point = 0;
        uint32_t used = key_plan_decode(bytes + offset, length - offset, &code_point);
        uint32_t added = used == 0 ? 0 : key_plan_code_point(code_point, steps);
        if (added == 0) return false;
        *count += added;
        offset += used;
    }
    return true;
}
