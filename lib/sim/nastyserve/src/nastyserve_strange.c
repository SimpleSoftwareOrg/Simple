#include <string.h>

#include "lib/fmt/jpull/jpull.h"
#include "lib/fmt/jtok/jtok.h"
#include "lib/sim/nastyserve/src/nastyserve_internal.h"

enum { TYPES = 6, EDGES = 7, SCRIPTS = 4, ESCAPED_SIGN_BYTES = 2 };

typedef struct strange_span {
    size_t start;
    size_t end;
} strange_span;

typedef struct strange_search {
    nastyserve_kind kind;
    uint64_t wanted;
    size_t start;
} strange_search;

static const char *const OF_TYPE[TYPES] = {"null", "true", "7", "\"7\"", "[]", "{}"};

static const char *const EDGE[EDGES] = {"2147483647",           "-2147483648",          "4294967295",
                                        "9223372036854775807",  "-9223372036854775808", "18446744073709551615",
                                        "1.7976931348623157e308"};

static const char *const FOREIGN[SCRIPTS] = {
    "\"\u0429\u044a\u0440\u043a\u0435\u043b \u0401\u0436\"",
    "\"\u05e9\u05dc\u05d5\u05dd \u0645\u0631\u062d\u0628\u0627\"",
    "\"\u6f22\u5b57\u304b\u306a\ud55c\uae00\"",
    "\"\U0001f469\u200d\U0001f469\u200d\U0001f467 e\u0301\""};

static core_str_t text_of(const nastyserve_body *body) {
    return (core_str_t){.ptr = body->bytes, .len = body->len};
}

static bool is_place(nastyserve_kind kind, jpull_kind_t before, jpull_kind_t now) {
    switch (kind) {
        case NASTYSERVE_EMPTY_LIST: return before == JP_BEGIN_ARR && now != JP_END_ARR;
        case NASTYSERVE_MISSING_FIELD: return now == JP_KEY;
        case NASTYSERVE_OTHER_TYPE: return before == JP_KEY;
        case NASTYSERVE_EDGE_NUMBER: return now == JP_NUMBER;
        default: return now == JP_STRING;
    }
}

static uint64_t places_of(core_str_t text, strange_search *search) {
    const jpull_limits_t limits = {.max_depth = JPULL_DEPTH_CAP, .max_string = SIZE_MAX, .skip_overlong = true};
    jpull_t pull;
    jpull_tok_t before = {.kind = JP_END};
    jpull_tok_t now;
    uint64_t places = 0;
    if (!jpull_init(&pull, NULL, 0, &limits) || !jpull_feed(&pull, text, true)) return 0;
    while (jpull_next(&pull, &now) != JP_END) {
        if (now.kind == JP_ERROR) return 0;
        if (is_place(search->kind, before.kind, now.kind)) {
            if (places == search->wanted) search->start = search->kind == NASTYSERVE_EMPTY_LIST ? before.offset : now.offset;
            places++;
        }
        before = now;
    }
    return places;
}

static size_t string_end(core_str_t text, size_t place) {
    place++;
    while (text.ptr[place] != '"') place += text.ptr[place] == '\\' ? ESCAPED_SIGN_BYTES : 1u;
    return place + 1u;
}

static size_t nested_end(core_str_t text, size_t place) {
    size_t depth = 0;
    do {
        const char sign = text.ptr[place];
        if (sign == '"') {
            place = string_end(text, place);
            continue;
        }
        if (sign == '[' || sign == '{') depth++;
        if (sign == ']' || sign == '}') depth--;
        place++;
    } while (depth > 0);
    return place;
}

static size_t plain_end(core_str_t text, size_t place) {
    while (place < text.len && strchr(",]} \t\r\n", text.ptr[place]) == NULL) place++;
    return place;
}

static jtok_kind_t type_at(core_str_t text, size_t place) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    return jtok_kind(bytes[place]);
}

static size_t value_end(core_str_t text, size_t place) {
    switch (type_at(text, place)) {
        case JTOK_STRING: return string_end(text, place);
        case JTOK_ARRAY:
        case JTOK_OBJECT: return nested_end(text, place);
        default: return plain_end(text, place);
    }
}

static size_t skip_space(core_str_t text, size_t place) {
    return jtok_skip_ws((const unsigned char *)text.ptr, text.len, place);
}

static strange_span field_span(core_str_t text, size_t key) {
    size_t colon = skip_space(text, string_end(text, key));
    strange_span span = {.start = key, .end = value_end(text, skip_space(text, colon + 1u))};
    size_t next = skip_space(text, span.end);
    if (text.ptr[next] == ',') {
        span.end = next + 1u;
        return span;
    }
    while (text.ptr[span.start - 1u] != ',' && text.ptr[span.start - 1u] != '{') span.start--;
    if (text.ptr[span.start - 1u] == ',') span.start--;
    return span;
}

static strange_span span_of(core_str_t text, const strange_search *search) {
    if (search->kind == NASTYSERVE_MISSING_FIELD) return field_span(text, search->start);
    strange_span span = {.start = search->start, .end = value_end(text, search->start)};
    if (search->kind != NASTYSERVE_EMPTY_LIST) return span;
    return (strange_span){.start = span.start + 1u, .end = span.end - 1u};
}

static uint32_t variants_of(nastyserve_kind kind) {
    if (kind == NASTYSERVE_OTHER_TYPE) return TYPES - 1;
    if (kind == NASTYSERVE_EDGE_NUMBER) return EDGES;
    return kind == NASTYSERVE_FOREIGN_LETTERS ? SCRIPTS : 1;
}

static const char *other_type(core_str_t text, size_t place, uint64_t variant) {
    const uint64_t own = type_at(text, place) - JTOK_NULL;
    return OF_TYPE[variant < own ? variant : variant + 1u];
}

static const char *text_for(core_str_t text, const strange_search *search, uint64_t variant) {
    switch (search->kind) {
        case NASTYSERVE_OTHER_TYPE: return other_type(text, search->start, variant);
        case NASTYSERVE_EDGE_NUMBER: return EDGE[variant];
        case NASTYSERVE_FOREIGN_LETTERS: return FOREIGN[variant];
        default: return "";
    }
}

static bool open_gap(nastyserve_body *body, strange_span span, size_t bytes) {
    size_t rest = body->len - span.end;
    if (bytes > body->capacity - span.start - rest) return false;
    memmove(body->bytes + span.start + bytes, body->bytes + span.end, rest);
    body->len = span.start + bytes + rest;
    return true;
}

static bool put_long(nastyserve_body *body, strange_span span) {
    const strange_span inside = {.start = span.start + 1u, .end = span.end - 1u};
    if (!open_gap(body, inside, NASTYSERVE_LETTERS)) return false;
    memset(body->bytes + inside.start, 'x', NASTYSERVE_LETTERS);
    return true;
}

static uint64_t chosen(nastyserve_pick *pick, uint64_t among) {
    if (pick->order.value == 0) pick->order.value = 1u + (simrng_below(&pick->random, among) & UINT32_MAX);
    return (pick->order.value - 1u) % among;
}

static bool cut(nastyserve_body *body, nastyserve_pick *pick) {
    size_t len = body->len;
    while (len > 0 && core_str_trim((core_str_t){.ptr = body->bytes + len - 1u, .len = 1}).len == 0) len--;
    if (len == 0) return false;
    body->len = chosen(pick, len);
    return true;
}

static bool put_text(nastyserve_body *body, strange_span span, core_str_t text) {
    if (!open_gap(body, span, text.len)) return false;
    if (text.len > 0) memcpy(body->bytes + span.start, text.ptr, text.len);
    return true;
}

bool nastyserve_strange(nastyserve_body *body, nastyserve_pick *pick) {
    strange_search search = {.kind = pick->order.kind, .wanted = UINT64_MAX};
    const core_str_t text = text_of(body);
    uint64_t places;
    uint64_t choice;
    strange_span span;
    if (search.kind == NASTYSERVE_CUT) return cut(body, pick);
    places = places_of(text, &search);
    if (places == 0) return false;
    choice = chosen(pick, places * variants_of(search.kind));
    search.wanted = choice % places;
    if (places_of(text, &search) != places) return false;
    span = span_of(text, &search);
    if (search.kind == NASTYSERVE_LONG_TEXT) return put_long(body, span);
    return put_text(body, span, core_str_from_cstr(text_for(text, &search, choice / places)));
}
