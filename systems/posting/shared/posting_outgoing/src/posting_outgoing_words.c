#include <string.h>

#include "systems/posting/shared/posting_outgoing/posting_outgoing.h"

typedef struct field_words {
    const char *what;
    const char *where;
} field_words;

static const field_words WORDS[POSTING_OUTGOING_FIELDS_END] = {
    [POSTING_OUTGOING_TEXT] = {"the post text", "edit the text"},
    [POSTING_OUTGOING_EVENT_NAME] = {"the event's name", "change it in the calendar"},
    [POSTING_OUTGOING_PAGE_ADDRESS] = {"the event's page address", "change it in the calendar"},
    [POSTING_OUTGOING_SHORT_TEXT] = {"the event's short text", "change it in the calendar"},
    [POSTING_OUTGOING_LINEUP] = {"the event's lineup", "change it in the calendar"},
    [POSTING_OUTGOING_DRESS_CODE] = {"the event's dress code", "change it in the calendar"},
    [POSTING_OUTGOING_TICKET_NAME] = {"a ticket name", "change it in the calendar"},
    [POSTING_OUTGOING_TICKET_PRICE] = {"the event", "change the tickets in the calendar"}};

static void words_add(char out[POSTING_OUTGOING_WORDS_MAX], size_t *used, const char *part) {
    const size_t room = POSTING_OUTGOING_WORDS_MAX - 1u - *used;
    const size_t length = strlen(part) < room ? strlen(part) : room;
    memcpy(out + *used, part, length);
    *used += length;
    out[*used] = '\0';
}

void posting_outgoing_quote(posting_outgoing_refusal *refusal, core_str_t found) {
    size_t length = found.len < POSTING_OUTGOING_QUOTE_MAX ? found.len : POSTING_OUTGOING_QUOTE_MAX;
    while (length > 0 && length < found.len && ((unsigned char)found.ptr[length] & 0xC0u) == 0x80u) length -= 1u;
    for (size_t index = 0; index < length; index++) {
        const unsigned char byte = (unsigned char)found.ptr[index];
        refusal->quoted[index] = byte < 0x20u ? ' ' : found.ptr[index];
    }
    refusal->quoted[length] = '\0';
}

static void words_found(const posting_outgoing_refusal *refusal, char out[POSTING_OUTGOING_WORDS_MAX], size_t *used) {
    words_add(out, used, refusal->is_price != 0 ? " has a price (\"" : " has a restricted term (\"");
    words_add(out, used, refusal->quoted);
    words_add(out, used, refusal->is_price != 0 ? "\"), and this channel forbids prices: " : "\"): ");
}

size_t posting_outgoing_write(const posting_outgoing_refusal *refusal, char out[POSTING_OUTGOING_WORDS_MAX]) {
    size_t used = 0;
    out[0] = '\0';
    if (refusal == NULL || refusal->field == POSTING_OUTGOING_NONE || refusal->field >= POSTING_OUTGOING_FIELDS_END) return 0;
    words_add(out, &used, WORDS[refusal->field].what);
    if (refusal->field == POSTING_OUTGOING_TICKET_PRICE) {
        words_add(out, &used, " has a ticket price, and this channel forbids prices: ");
    } else {
        words_found(refusal, out, &used);
    }
    words_add(out, &used, WORDS[refusal->field].where);
    return used;
}
