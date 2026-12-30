#include <string.h>

#include "lib/io/posix_own/src/own_internal.h"

enum { HEX = 16, DECIMAL = 10, RIGHTS = 4, SHADOW_BITS = 40 };

typedef struct line {
    const char *text;
    size_t length;
    size_t at;
} line;

typedef struct program {
    const char *path;
    size_t length;
    uintptr_t end;
} program;

static uint32_t digit_of(unsigned char letter) {
    if (letter >= '0' && letter <= '9') return (uint32_t)(letter - '0');
    return letter >= 'a' && letter <= 'f' ? (uint32_t)(letter - 'a') + DECIMAL : HEX;
}

static bool take_number(line *now, char after, uintptr_t *number) {
    size_t begun = now->at;
    *number = 0;
    while (now->at < now->length && digit_of((unsigned char)now->text[now->at]) < HEX) {
        *number = *number * HEX + digit_of((unsigned char)now->text[now->at]);
        now->at++;
    }
    if (now->at == begun || now->at == now->length || now->text[now->at] != after) return false;
    now->at++;
    return true;
}

static bool has_name(const line *now) {
    static const char UNNAMED[] = "[anon";
    const size_t rest = now->length - now->at;
    const char *path = memchr(now->text + now->at, '/', rest);
    const char *kind = memchr(now->text + now->at, '[', rest);
    if (path != NULL || kind == NULL) return path != NULL;
    return (size_t)(now->text + now->length - kind) < sizeof UNNAMED - 1u || memcmp(kind, UNNAMED, sizeof UNNAMED - 1u) != 0;
}

static bool is_of_program(program *own, const line *now, pown_span span) {
    const char *path = memchr(now->text + now->at, '/', now->length - now->at);
    const size_t length = path == NULL ? 0 : (size_t)(now->text + now->length - path);
    bool own_line = path == NULL && span.start == own->end;
    if (path != NULL && own->path == NULL) {
        own->path = path;
        own->length = length;
    }
    own_line |= path != NULL && length == own->length && memcmp(path, own->path, length) == 0;
    if (own_line) own->end = span.end;
    return own_line;
}

static bool is_stack(const line *now) {
    static const char STACK[] = "[stack]";
    return now->length >= sizeof STACK - 1u && memcmp(now->text + now->length - (sizeof STACK - 1u), STACK, sizeof STACK - 1u) == 0;
}

static bool take_line(pown_maps *maps, line now, program *own) {
    pown_span span;
    bool named;
    if (!take_number(&now, '-', &span.start) || !take_number(&now, ' ', &span.end)) return false;
    if (now.length - now.at < RIGHTS || span.start >= span.end) return false;
    named = is_of_program(own, &now, span) || has_name(&now);
    if (now.text[now.at + 1u] != 'w') return true;
    if (maps->count == POWN_MAPS) return false;
    maps->shadowed |= (span.end - span.start) >> SHADOW_BITS != 0;
    if (is_stack(&now)) maps->stack = maps->count;
    maps->spans[maps->count] = span;
    maps->named[maps->count] = named;
    maps->count++;
    return true;
}

bool pown_maps_read(pown_maps *maps, const char *text, size_t length) {
    program own = {.path = NULL};
    size_t at = 0;
    maps->count = 0;
    maps->stack = POWN_MAPS;
    maps->shadowed = false;
    while (at < length) {
        const char *end = memchr(text + at, '\n', length - at);
        if (end == NULL) return false;
        if (!take_line(maps, (line){.text = text + at, .length = (size_t)(end - text) - at}, &own)) return false;
        at = (size_t)(end - text) + 1u;
    }
    return maps->count > 0;
}
