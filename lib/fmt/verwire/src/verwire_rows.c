#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/verwire/src/verwire_internal.h"

enum {
    HELLO_FIXED = 72,
    PLACE_FIXED = 24,
    ASK_FIXED = 8,
    ANSWER_FIXED = 24,
    DIFFERS_FIXED = 24,
    FIGURES_FIXED = 72,
    BYE_FIXED = 8,
    MOST_BODY = VERWIRE_MOST_BYTES - VERWIRE_HEAD_BYTES
};

_Static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "the numbers of a message are little-endian");
_Static_assert(sizeof(verwire_head) == VERWIRE_HEAD_BYTES, "size of a head");
_Static_assert(sizeof(verwire_hello) == HELLO_FIXED, "size of a hello");
_Static_assert(sizeof(verwire_place) == PLACE_FIXED, "size of a place");
_Static_assert(sizeof(verwire_ask) == ASK_FIXED, "size of a question");
_Static_assert(sizeof(verwire_answer) == ANSWER_FIXED, "size of an answer");
_Static_assert(sizeof(verwire_differs) == DIFFERS_FIXED, "size of a difference");
_Static_assert(sizeof(verwire_figures) == FIGURES_FIXED, "size of the figures");
_Static_assert(sizeof(verwire_bye) == BYE_FIXED, "size of a bye");

static const verwire_row rows[VERWIRE_TYPES] = {
    [VERWIRE_HELLO] = {offsetof(verwire_body, hello), HELLO_FIXED, 1, VERWIRE_SYSTEM_BYTES, false},
    [VERWIRE_FEED] = {offsetof(verwire_body, place), PLACE_FIXED, 0, 0, true},
    [VERWIRE_STEP] = {0, 0, 1, MOST_BODY, true},
    [VERWIRE_CLOSED] = {offsetof(verwire_body, place), PLACE_FIXED, 0, 0, false},
    [VERWIRE_ASK] = {offsetof(verwire_body, ask), ASK_FIXED, 1, MOST_BODY - ASK_FIXED, true},
    [VERWIRE_ANSWER] = {offsetof(verwire_body, answer), ANSWER_FIXED, 0, MOST_BODY - ANSWER_FIXED, true},
    [VERWIRE_DIFFERS] = {offsetof(verwire_body, differs), DIFFERS_FIXED, 0, 0, true},
    [VERWIRE_FIGURES] = {offsetof(verwire_body, figures), FIGURES_FIXED, 0, 0, false},
    [VERWIRE_BYE] = {offsetof(verwire_body, bye), BYE_FIXED, 0, 0, false},
};

const verwire_row *verwire_row_of(uint32_t type) {
    return type > VERWIRE_NO_TYPE && type < VERWIRE_TYPES ? &rows[type] : NULL;
}

uint32_t verwire_bytes(verwire_type type, uint32_t tail_bytes) {
    const verwire_row *row = verwire_row_of(type);
    if (row == NULL || tail_bytes < row->least || tail_bytes > row->most) return 0;
    return VERWIRE_HEAD_BYTES + row->fixed + tail_bytes;
}

static bool is_letter(uint8_t sign) {
    return sign >= 'a' && sign <= 'z';
}

static bool is_sign(uint8_t sign) {
    return is_letter(sign) || (sign >= '0' && sign <= '9') || sign == '_' || sign == '.';
}

static bool name_ok(const uint8_t *name, uint32_t length) {
    if (!is_letter(name[0])) return false;
    for (uint32_t place = 1; place < length; place++) {
        if (!is_sign(name[place])) return false;
    }
    return true;
}

static bool answer_ok(const verwire_answer *answer, uint32_t tail_bytes) {
    if (answer->verdict < VERWIRE_SAME || answer->verdict > VERWIRE_NOT_READY) return false;
    if (answer->verdict > VERWIRE_WRONG && tail_bytes > 0) return false;
    if (answer->due > 1) return false;
    return answer->due == 0 || answer->verdict == VERWIRE_SAME;
}

static bool bye_ok(const verwire_bye *bye) {
    return bye->zero == 0 && bye->farewell >= VERWIRE_DONE && bye->farewell <= VERWIRE_OTHER_CONTRACT;
}

bool verwire_values_ok(const verwire_message *message) {
    if (message->tail == NULL && message->tail_bytes > 0) return false;
    switch (message->type) {
        case VERWIRE_HELLO:
            return message->body.hello.zero == 0 && name_ok(message->tail, message->tail_bytes);
        case VERWIRE_FEED:
        case VERWIRE_CLOSED:
            return message->body.place.zero == 0;
        case VERWIRE_ANSWER:
            return answer_ok(&message->body.answer, message->tail_bytes);
        case VERWIRE_DIFFERS:
            return message->body.differs.zero == 0;
        case VERWIRE_BYE:
            return bye_ok(&message->body.bye);
        default:
            return true;
    }
}
