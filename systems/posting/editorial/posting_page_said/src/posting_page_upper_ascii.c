#include <string.h>

#include "systems/posting/editorial/posting_page_said/posting_page_said.h"

char posting_page_upper_ascii(char letter) {
    static const char upper[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    unsigned char byte = 0u;
    memcpy(&byte, &letter, 1u);
    if (byte >= 'a' && byte <= 'z') return upper[byte - 'a'];
    return letter;
}
