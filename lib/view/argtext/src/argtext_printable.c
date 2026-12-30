#include "lib/view/argtext/src/argtext_internal.h"

args_rc argtext_printable(args_reader *reader, const args_field *field, core_str_t *value) {
    core_str_t text = {NULL, 0};
    args_rc presence = argtext_text_member(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    if (!argtext_length_within(text.len, field) || !argtext_printable_bytes(text)) return argtext_refuse(reader, field);
    *value = text;
    return ARGS_GIVEN;
}

args_rc argtext_bytes(args_reader *reader, const args_field *field, core_str_t *value) {
    core_str_t text = {NULL, 0};
    args_rc presence = argtext_text_member(reader, field, value, &text);
    if (presence != ARGS_GIVEN) return presence;
    if (!argtext_length_within(text.len, field)) return argtext_refuse(reader, field);
    *value = text;
    return ARGS_GIVEN;
}

core_str_t argtext_printable_or(args_reader *reader, const args_field *field, core_str_t other) {
    core_str_t read = other;
    return argtext_printable(reader, field, &read) == ARGS_GIVEN ? read : other;
}

core_str_t argtext_bytes_or(args_reader *reader, const args_field *field, core_str_t other) {
    core_str_t read = other;
    return argtext_bytes(reader, field, &read) == ARGS_GIVEN ? read : other;
}
