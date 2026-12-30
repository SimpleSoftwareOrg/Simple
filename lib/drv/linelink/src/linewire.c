#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/base/core/str.h"
#include "lib/drv/linelink/linewire.h"

enum { LINEWIRE_VERSION = 1 };

typedef struct words {
    core_str_t rest;
    bool ended;
} words;

static core_str_t next_word(words *head) {
    const core_str_t space = {" ", 1};
    core_str_t word = {NULL, 0};
    core_str_t rest = {NULL, 0};
    if (head->ended) return word;
    head->ended = !core_str_split_once(head->rest, space, &word, &rest);
    head->rest = rest;
    return word;
}

static bool next_number(words *head, uint64_t most, uint64_t *number) {
    core_str_t word = next_word(head);
    if (!core_parse_u64(word, number) || (word.len > 1 && word.ptr[0] == '0')) return false;
    return *number <= most;
}

static bool read_greeting(words *head, linewire_message *message) {
    uint64_t version = 0;
    uint64_t connection = 0;
    if (!next_number(head, LINEWIRE_VERSION, &version) || version == 0) return false;
    if (!next_number(head, LINE_CONNECTIONS, &connection) || connection == 0) return false;
    message->verb = LINEWIRE_GREETING;
    return core_narrow_u32(connection, &message->connection) && next_number(head, INT64_MAX, &message->number) && head->ended;
}

static linewire_rc read_say(words *head, linewire_message *message) {
    uint64_t length = 0;
    message->verb = LINEWIRE_SAY;
    if (!next_number(head, INT64_MAX, &message->number) || message->number == 0) return LINEWIRE_BAD;
    if (!next_number(head, UINT64_MAX, &length) || !head->ended) return LINEWIRE_BAD;
    if (length > LINE_TEXT_MOST) return LINEWIRE_TOO_LONG;
    message->length = length & UINT32_MAX;
    return LINEWIRE_OK;
}

static linewire_rc read_head(core_str_t line, linewire_message *message) {
    words head = {.rest = line, .ended = false};
    core_str_t verb = next_word(&head);
    memset(message, 0, sizeof *message);
    if (core_str_eq(verb, core_str_from_cstr("say"))) return read_say(&head, message);
    if (core_str_eq(verb, core_str_from_cstr("line"))) return read_greeting(&head, message) ? LINEWIRE_OK : LINEWIRE_BAD;
    if (!core_str_eq(verb, core_str_from_cstr("taken"))) return LINEWIRE_BAD;
    message->verb = LINEWIRE_TAKEN;
    return next_number(&head, INT64_MAX, &message->number) && head.ended ? LINEWIRE_OK : LINEWIRE_BAD;
}

linewire_rc linewire_read(const unsigned char *bytes, uint32_t len, linewire_message *message, uint32_t *used) {
    char line[LINEWIRE_HEAD_MOST];
    uint32_t end = 0;
    linewire_rc said;
    while (end < len && end < LINEWIRE_HEAD_MOST && bytes[end] != '\n') end++;
    if (end == LINEWIRE_HEAD_MOST) return LINEWIRE_BAD;
    if (end == len) return LINEWIRE_MORE;
    memcpy(line, bytes, end);
    said = read_head((core_str_t){line, end}, message);
    if (said != LINEWIRE_OK) return said;
    if (len - end - 1u < message->length) return LINEWIRE_MORE;
    message->text = bytes + end + 1u;
    *used = end + 1u + message->length;
    return LINEWIRE_OK;
}

static uint32_t write_head(char line[LINEWIRE_HEAD_MOST], const linewire_message *message) {
    static const char *const verbs[] = {[LINEWIRE_GREETING] = "line 1 ", [LINEWIRE_SAY] = "say ", [LINEWIRE_TAKEN] = "taken "};
    core_buf_t head;
    core_buf_start(&head, line, LINEWIRE_HEAD_MOST);
    core_buf_put_str(&head, core_str_from_cstr(verbs[message->verb]));
    if (message->verb == LINEWIRE_GREETING) {
        core_buf_put_u64(&head, message->connection);
        core_buf_put_char(&head, ' ');
    }
    core_buf_put_u64(&head, message->number);
    if (message->verb == LINEWIRE_SAY) {
        core_buf_put_char(&head, ' ');
        core_buf_put_u64(&head, message->length);
    }
    core_buf_put_char(&head, '\n');
    return core_at_most_u32(core_buf_len(&head), LINEWIRE_HEAD_MOST);
}

uint32_t linewire_write(unsigned char out[LINEWIRE_MOST], const linewire_message *message) {
    char line[LINEWIRE_HEAD_MOST];
    uint32_t len = write_head(line, message);
    memcpy(out, line, len);
    if (message->verb != LINEWIRE_SAY || message->length == 0) return len;
    memcpy(out + len, message->text, message->length);
    return len + message->length;
}
