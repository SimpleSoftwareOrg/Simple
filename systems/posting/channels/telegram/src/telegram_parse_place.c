#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/telegram/src/telegram_parse_part.h"

typedef struct tg_asked {
    core_str_t chat;
    core_str_t number;
} tg_asked;

static tg_asked asked_of(const telegram_parse_input *input) {
    tg_asked asked = {.chat = input->chat, .number = {NULL, 0}};
    const telegram_ref *ref = input->call_ref;
    size_t start = 0;
    if (input->operation != CHANNELS_OP_EDIT || ref == NULL || ref->bytes == 0 || ref->bytes > CHANNELS_CALL_REF_MAX) return asked;
    for (size_t pos = 0; pos < ref->bytes; pos++) {
        if (ref->value[pos] == ':') start = pos + 1u;
    }
    if (start > 1u) asked.chat = (core_str_t){ref->value, start - 1u};
    asked.number = (core_str_t){ref->value + start, ref->bytes - start};
    return asked;
}

static bool same_letter(char left, char right) {
    static const char upper[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    static const char lower[] = "abcdefghijklmnopqrstuvwxyz";
    const char *found;
    if (left == right) return true;
    found = memchr(upper, left, sizeof upper - 1u);
    if (found != NULL) return lower[found - upper] == right;
    found = memchr(lower, left, sizeof lower - 1u);
    return found != NULL && upper[found - lower] == right;
}

static bool is_named(core_str_t name, const telegram_json_doc *doc) {
    if (doc->user_bytes == 0) return true;
    if (name.len != doc->user_bytes) return false;
    for (size_t pos = 0; pos < name.len; pos++) {
        if (!same_letter(name.ptr[pos], doc->username[pos])) return false;
    }
    return true;
}

static bool is_the_chat(core_str_t chat, const telegram_json_doc *doc) {
    int64_t asked = 0;
    if (chat.len == 0) return true;
    if (chat.ptr[0] == '@') return is_named((core_str_t){chat.ptr + 1, chat.len - 1u}, doc);
    if (doc->has_chat_id == 0) return true;
    return telegram_parse_i64(chat, &asked) && asked == doc->chat_id;
}

static bool is_the_number(core_str_t number, uint64_t message_id) {
    int64_t asked = 0;
    if (number.len == 0) return true;
    return telegram_parse_i64(number, &asked) && asked > 0 && (uint64_t)asked == message_id;
}

bool telegram_parse_names_the_message(const telegram_parse_input *input, const telegram_json_doc *doc) {
    tg_asked asked = asked_of(input);
    return is_the_number(asked.number, doc->message_id) && is_the_chat(asked.chat, doc);
}
