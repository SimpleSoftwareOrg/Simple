#include "lib/drv/rootanswer/tests/examples.h"

#include <string.h>

#include "lib/drv/rootanswer/rootanswer_examples.h"

static const char HEAD[] = "== ";
enum { HEAD_BYTES = sizeof HEAD - 1 };

static bool is_head(uint32_t start) {
    return start + HEAD_BYTES <= rootanswer_examples_len && memcmp(rootanswer_examples + start, HEAD, HEAD_BYTES) == 0;
}

static uint32_t line_end(uint32_t start) {
    while (start < rootanswer_examples_len && rootanswer_examples[start] != '\n') start++;
    return start;
}

static core_str_t text_of(uint32_t from, uint32_t end) {
    return (core_str_t){(const char *)rootanswer_examples + from, end - from};
}

static bool take_word(core_str_t *rest, const char *word) {
    const core_str_t wanted = core_str_from_cstr(word);
    if (!core_str_starts_with(*rest, wanted)) return false;
    *rest = (core_str_t){rest->ptr + wanted.len, rest->len - wanted.len};
    return true;
}

static void take_one(uint32_t *place, example *found) {
    const uint32_t from = *place + HEAD_BYTES;
    const uint32_t end = line_end(from);
    uint32_t next = end + 1u;
    while (next < rootanswer_examples_len && !is_head(next)) next = line_end(next) + 1u;
    found->name = text_of(from, end);
    found->text = text_of(end + 1u, next);
    *place = next;
}

bool example_next(uint32_t *place, const char *kind, example *found) {
    while (is_head(*place)) {
        take_one(place, found);
        if (!take_word(&found->name, kind)) continue;
        found->good = take_word(&found->name, " good ");
        return found->good || take_word(&found->name, " bad ");
    }
    return false;
}
