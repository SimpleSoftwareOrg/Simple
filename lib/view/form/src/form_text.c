#include "lib/view/form/src/form_text.h"

#include "lib/fmt/jutf8/jutf8.h"

enum { DELETE_SIGN = 0x7F, FIRST_PRINTED = 0x20, DIGIT_COUNT = 10, HIGH_CONTROL_LEAD = 0xC2, HIGH_CONTROL_LAST = 0x9F };

static const char digit_signs[] = "0123456789";

static const char *const spaces_wide[] = {
    "\xc2\xa0",     "\xe2\x80\x80", "\xe2\x80\x81", "\xe2\x80\x82", "\xe2\x80\x83", "\xe2\x80\x84",
    "\xe2\x80\x85", "\xe2\x80\x86", "\xe2\x80\x87", "\xe2\x80\x88", "\xe2\x80\x89", "\xe2\x80\x8a",
    "\xe2\x80\xaf", "\xe2\x81\x9f", "\xe2\xa0\x80", "\xe3\x80\x80",
};
static const char *const breaks_wide[] = {"\xc2\x85", "\xe2\x80\xa8", "\xe2\x80\xa9"};

uint32_t form_digit_of(char symbol) {
    unsigned char byte = (unsigned char)symbol;
    for (uint32_t value = 0; value < DIGIT_COUNT; value++) {
        if (byte == (unsigned char)digit_signs[value]) return value;
    }
    return FORM_NOT_DIGIT;
}

char form_digit_sign(uint64_t value) {
    return digit_signs[value % DIGIT_COUNT];
}

static const unsigned char *form_bytes(core_str_t typed) {
    return (const unsigned char *)typed.ptr;
}

bool form_utf8_whole(core_str_t typed) {
    size_t place = 0;
    while (place < typed.len) {
        size_t length = json_utf8_seq_len(form_bytes(typed) + place, typed.len - place);
        if (length == 0) return false;
        place += length;
    }
    return true;
}

static bool form_among(core_str_t sign, const char *const *list, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (core_str_eq(sign, core_str_from_cstr(list[index]))) return true;
    }
    return false;
}

static form_sign form_plain_sign(unsigned char byte) {
    if (byte == ' ' || byte == '\t') return FORM_SIGN_SPACE;
    if (byte == '\n' || byte == '\r') return FORM_SIGN_BREAK;
    return byte < FIRST_PRINTED || byte == DELETE_SIGN ? FORM_SIGN_CONTROL : FORM_SIGN_KEPT;
}

static bool form_high_control(core_str_t sign) {
    if (sign.len != UTF8_MULTIBYTE_MIN_LENGTH || (unsigned char)sign.ptr[0] != HIGH_CONTROL_LEAD) return false;
    return (unsigned char)sign.ptr[1] <= HIGH_CONTROL_LAST;
}

static form_sign form_wide_sign(core_str_t typed, size_t place, size_t length) {
    core_str_t sign = {typed.ptr + place, length};
    if (form_among(sign, spaces_wide, sizeof spaces_wide / sizeof spaces_wide[0])) return FORM_SIGN_SPACE;
    if (form_among(sign, breaks_wide, sizeof breaks_wide / sizeof breaks_wide[0])) return FORM_SIGN_BREAK;
    if (form_high_control(sign)) return FORM_SIGN_CONTROL;
    if (!json_utf8_hidden(form_bytes(typed) + place, length)) return FORM_SIGN_KEPT;
    return json_utf8_in_emoji(form_bytes(typed), typed.len, place) ? FORM_SIGN_KEPT : FORM_SIGN_DROPPED;
}

form_unit form_unit_at(core_str_t typed, size_t place) {
    form_unit unit = {1, FORM_SIGN_DROPPED};
    size_t length = json_utf8_seq_len(form_bytes(typed) + place, typed.len - place);
    if (length == 0) return unit;
    unit.bytes = length;
    if (length == 1) unit.sign = form_plain_sign(form_bytes(typed)[place]);
    else unit.sign = form_wide_sign(typed, place, length);
    return unit;
}

core_str_t form_trimmed(core_str_t typed) {
    size_t first = typed.len;
    size_t past = 0;
    size_t place = 0;
    while (place < typed.len) {
        form_unit unit = form_unit_at(typed, place);
        if (unit.sign == FORM_SIGN_KEPT) {
            if (first == typed.len) first = place;
            past = place + unit.bytes;
        }
        place += unit.bytes;
    }
    if (first == typed.len) return (core_str_t){typed.ptr, 0};
    return (core_str_t){typed.ptr + first, past - first};
}

void form_say_start(form_sentence *said, core_buf_t *line) {
    if (!core_buf_init(line, said->text, sizeof said->text)) said->text[0] = '\0';
}

void form_say_u64(core_buf_t *line, uint64_t number) {
    core_buf_put_u64(line, number);
}

void form_say_text(core_buf_t *line, const char *text) {
    core_buf_put_str(line, core_str_from_cstr(text));
}

void form_note(form_sentence *said, const char *text) {
    core_buf_t line;
    form_say_start(said, &line);
    form_say_text(&line, text);
}

form_rc form_fault(form_sentence *said, const char *text) {
    form_note(said, text);
    return FORM_FAULT;
}

form_rc form_open(core_str_t typed, bool required, core_str_t *bare, form_sentence *said) {
    said->text[0] = '\0';
    if (typed.len > 0 && typed.ptr == NULL) return form_fault(said, "The text holds signs that cannot be saved.");
    if (!form_utf8_whole(typed)) return form_fault(said, "The text holds signs that cannot be saved.");
    *bare = form_trimmed(typed);
    if (bare->len > 0) return FORM_READ;
    return required ? form_fault(said, "Please fill this in.") : FORM_EMPTY;
}
