#include "lib/base/core/parse.h"
#include "lib/view/argtext/src/argtext_internal.h"

static bool lower_letter(char symbol) {
    return core_ascii_small((unsigned char)symbol);
}

static bool drive_symbol(char symbol) {
    return core_ascii_letter((unsigned char)symbol) || argtext_digit(symbol) || symbol == '-' || symbol == '_';
}

static bool language_shape(core_str_t text) {
    return text.len == ARGTEXT_LANGUAGE_BYTES && lower_letter(text.ptr[0]) && lower_letter(text.ptr[1]);
}

static bool drive_shape(core_str_t text) {
    if (text.len == 0 || text.len > ARGTEXT_DRIVE_ID_MAX) return false;
    for (size_t index = 0; index < text.len; index++) {
        if (!drive_symbol(text.ptr[index])) return false;
    }
    return true;
}

args_rc argtext_language(args_reader *reader, const args_field *field, core_str_t *value) {
    return argtext_shaped(reader, field, value, language_shape);
}

args_rc argtext_drive_id(args_reader *reader, const args_field *field, core_str_t *value) {
    return argtext_shaped(reader, field, value, drive_shape);
}
