#include "tools/lake/command/read/src/command_text.h"

#include <string.h>

#include "lib/fmt/sha256/sha256.h"

enum { COMMAND_DIGEST_BYTES = 8, COMMAND_NUMBER_BYTES = 10 };

static const char *const moved_openings[] = {
    "Command running in background with ID: ",
    "Command was moved to the background (ID: ",
    "Command was manually backgrounded by user with ID: ",
};

static bool is_digit(char byte) {
    return byte >= '0' && byte <= '9';
}

static bool is_letter_or_digit(char byte) {
    return is_digit(byte) || (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
}

static bool take(core_str_t *rest, const char *opening) {
    const core_str_t start = core_str_from_cstr(opening);
    if (!core_str_starts_with(*rest, start)) return false;
    rest->ptr += start.len;
    rest->len -= start.len;
    return true;
}

static void keep(core_str_t *rest, size_t length, char *value) {
    value[length] = '\0';
    if (length == 0) return;
    memcpy(value, rest->ptr, length);
    rest->ptr += length;
    rest->len -= length;
}

static void take_id(core_str_t *rest, char *value) {
    size_t length = 0;
    while (length < rest->len && (is_letter_or_digit(rest->ptr[length]) || rest->ptr[length] == '_' || rest->ptr[length] == '-')) length++;
    keep(rest, length <= COMMAND_ID_BYTES ? length : 0, value);
}

static void take_number(core_str_t *rest, char *value) {
    size_t length = 0;
    while (length < rest->len && is_digit(rest->ptr[length])) length++;
    keep(rest, length <= COMMAND_NUMBER_BYTES ? length : 0, value);
}

void command_id_take(core_str_t text, char *value) {
    take_id(&text, value);
    if (text.len > 0) value[0] = '\0';
}

void command_letters_start(command_reading *reading) {
    reading->letter_count = 0;
    reading->letters_lost = false;
}

void command_letters_add(command_reading *reading, const jpull_tok_t *token) {
    size_t index;
    if (token->overlong) reading->letters_lost = true;
    for (index = 0; index < token->text.len; index++) {
        if (!is_letter_or_digit(token->text.ptr[index])) continue;
        if (reading->letter_count == sizeof reading->letters) {
            reading->letters_lost = true;
            return;
        }
        reading->letters[reading->letter_count++] = token->text.ptr[index];
    }
}

void command_letters_end(command_reading *reading) {
    static const char digits[] = "0123456789abcdef";
    char *digest = reading->item.values[COMMAND_DIGEST];
    uint8_t bytes[SHA256_BYTES];
    core_buf_t size;
    size_t index;
    digest[0] = '\0';
    if (!core_buf_init(&size, reading->item.values[COMMAND_SIZE], COMMAND_VALUE_BYTES) || reading->letters_lost) return;
    if (!sha256_of(reading->letters, reading->letter_count, bytes)) return;
    for (index = 0; index < COMMAND_DIGEST_BYTES; index++) {
        digest[2 * index] = digits[bytes[index] >> 4];
        digest[2 * index + 1] = digits[bytes[index] & 15u];
    }
    digest[2 * index] = '\0';
    core_buf_put_u64(&size, reading->letter_count);
}

static bool take_moved(core_str_t *rest) {
    char seconds[COMMAND_NUMBER_BYTES + 1];
    size_t index;
    for (index = 0; index < sizeof moved_openings / sizeof moved_openings[0]; index++) {
        if (take(rest, moved_openings[index])) return true;
    }
    if (!take(rest, "Command did not complete within its ")) return false;
    take_number(rest, seconds);
    return seconds[0] != '\0' && take(rest, "s timeout and was moved to the background (ID: ");
}

static void take_task(core_str_t text, char *task) {
    if (!take_moved(&text)) return;
    take_id(&text, task);
    if (text.len == 0 || (text.ptr[0] != '.' && text.ptr[0] != ')')) task[0] = '\0';
}

static core_str_t cut_last_line(core_str_t *text) {
    core_str_t line = *text;
    size_t start = text->len;
    while (start > 0 && text->ptr[start - 1] != '\n') start--;
    if (start == 0) {
        text->len = 0;
        return line;
    }
    line.ptr += start;
    line.len -= start;
    text->len = start - 1;
    return line;
}

static core_str_t closing_of(core_str_t text) {
    const core_str_t line = cut_last_line(&text);
    return core_str_starts_with(line, core_str_from_cstr("Session cwd remains ")) ? cut_last_line(&text) : line;
}

void command_answer_read(command_item *item, const jpull_tok_t *token) {
    core_str_t rest = token->text;
    if (item->opened) return;
    item->opened = true;
    item->opening_lost = token->overlong;
    take_task(rest, item->values[COMMAND_TASK]);
    if (item->values[COMMAND_TASK][0] == '\0') take_task(closing_of(rest), item->values[COMMAND_TASK]);
    if (!take(&rest, "Exit code ")) return;
    take_number(&rest, item->values[COMMAND_EXIT]);
    if (rest.len > 0 && rest.ptr[0] != '\n') item->values[COMMAND_EXIT][0] = '\0';
}

static core_str_t text_between(core_str_t text, const char *before, const char *after) {
    core_str_t inside = {NULL, 0};
    core_str_t rest;
    if (!core_str_split_once(text, core_str_from_cstr(before), NULL, &rest)) return inside;
    if (!core_str_split_once(rest, core_str_from_cstr(after), &inside, NULL)) inside.len = 0;
    return inside;
}

void command_notice_read(command_item *item, core_str_t text) {
    core_str_t summary = text_between(text, "<summary>", "</summary>");
    core_str_t head;
    core_str_t rest;
    if (!take(&text, "<task-notification>")) return;
    (void)core_str_split_once(text, core_str_from_cstr("<summary>"), &head, NULL);
    item->notice = text_between(head, "<status>", "</status>").len > 0;
    command_id_take(text_between(head, "<tool-use-id>", "</tool-use-id>"), item->values[COMMAND_ID]);
    while (core_str_split_once(summary, core_str_from_cstr("\""), NULL, &rest)) summary = rest;
    if (core_str_split_once(summary, core_str_from_cstr("exit code "), NULL, &rest)) take_number(&rest, item->values[COMMAND_EXIT]);
}
