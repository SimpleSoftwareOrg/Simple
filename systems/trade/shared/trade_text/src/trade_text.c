#include "systems/trade/shared/trade_text/trade_text.h"

#include <stdbool.h>
#include <string.h>

enum { CONTINUATION_MASK = 0xC0, CONTINUATION_BITS = 0x80 };

static bool inside_letter(char byte) {
    unsigned char value = 0;
    memcpy(&value, &byte, sizeof value);
    return (value & CONTINUATION_MASK) == CONTINUATION_BITS;
}

void trade_text_keep(char *into, const char *from, size_t bytes) {
    size_t length = 0;
    if (bytes == 0) return;
    while (length < bytes - 1u && from[length] != 0) length++;
    while (length > 0 && inside_letter(from[length])) length--;
    memset(into, 0, bytes);
    memcpy(into, from, length);
}
