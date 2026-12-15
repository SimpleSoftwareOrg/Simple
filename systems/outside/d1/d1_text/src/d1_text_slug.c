#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/d1/d1_text/d1_text.h"

enum { DAY_TEXT_BYTES = 10, MONTH_DAY_AT = 5, MONTH_DAY_BYTES = 5 };

static const char lower_case[] = "abcdefghijklmnopqrstuvwxyz";

static bool is_space(uint8_t byte) { return byte == ' ' || (byte >= '\t' && byte <= '\r'); }

static char slug_char(uint8_t byte) {
    if (byte >= 'A' && byte <= 'Z') return lower_case[byte - 'A'];
    if ((byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9')) return (char)byte;
    if (byte == '-' || is_space(byte)) return '-';
    return '\0';
}

size_t d1_text_slug_body(core_str_t name, char body[D1_TEXT_SLUG_BODY], bool *fits) {
    size_t len = 0;
    *fits = true;
    for (size_t index = 0; index < name.len; index++) {
        char next = slug_char((uint8_t)name.ptr[index]);
        if (next == '\0' || (next == '-' && len > 0 && body[len - 1] == '-')) continue;
        if (len == D1_TEXT_SLUG_BODY) {
            *fits = false;
            return 0;
        }
        body[len] = next;
        len++;
    }
    return len;
}

size_t d1_text_slug_join(core_str_t body, bool fits, int32_t local_day, char out[D1_TEXT_NAME_MAX]) {
    char day[DAY_TEXT_BYTES];
    size_t len = body.len;
    memset(out, 0, D1_TEXT_NAME_MAX);
    if (!fits || len > D1_TEXT_SLUG_BODY) return 0;
    if (eutime_day_to_text(local_day, day, sizeof day) != DAY_TEXT_BYTES) return 0;
    memcpy(out, body.ptr, len);
    out[len] = '-';
    memcpy(out + len + 1, day + MONTH_DAY_AT, MONTH_DAY_BYTES);
    return len + D1_TEXT_SLUG_SUFFIX;
}
