#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/worknote/worknote.h"

enum { LEAD_PAYLOAD = 0x7F };

typedef struct sign_range {
    uint32_t first;
    uint32_t last;
} sign_range;

static const sign_range no_letters[] = {
    {0x80, 0xBF}, {0xD7, 0xD7}, {0xF7, 0xF7}, {0x300, 0x36F}, {0x2000, 0x2BFF}, {0x2E00, 0x303F},
    {0xE000, 0xF8FF}, {0xFE00, 0xFE6F}, {0xFF00, 0xFF0F}, {0xFF1A, 0xFF20}, {0xFF3B, 0xFF40}, {0xFF5B, 0xFF65},
    {0xFFE0, 0xFFFF}, {0x1F000, 0x1FFFF}, {0xE0000, 0x10FFFF}};

static const uint64_t mixer = 1099511628211u;

typedef struct window {
    uint64_t wanted;
    uint64_t seen;
    uint64_t power;
    size_t begin;
    size_t end;
} window;

static unsigned char byte_at(core_str_t text, size_t place) {
    return (unsigned char)text.ptr[place];
}

static bool is_blank(unsigned char sign) {
    return sign == ' ' || (sign >= '\t' && sign <= '\r');
}

static bool is_word(unsigned char sign) {
    return (sign >= 'a' && sign <= 'z') || (sign >= 'A' && sign <= 'Z') || (sign >= '0' && sign <= '9') || sign == '_';
}

static size_t after(core_str_t text, size_t place) {
    size_t next = place + 1u;
    if (!is_blank(byte_at(text, place))) return next;
    while (next < text.len && is_blank(byte_at(text, next))) next++;
    return next;
}

static uint64_t sign_at(core_str_t text, size_t place) {
    unsigned char sign = byte_at(text, place);
    return is_blank(sign) ? ' ' : sign;
}

static bool is_whole(core_str_t source, size_t begin, size_t end) {
    bool cut_before = begin > 0 && is_word(byte_at(source, begin - 1u)) && is_word(byte_at(source, begin));
    bool cut_behind = end < source.len && is_word(byte_at(source, end - 1u)) && is_word(byte_at(source, end));
    return !cut_before && !cut_behind;
}

static bool stands_at(core_str_t source, core_str_t quote, size_t place) {
    size_t here = place;
    for (size_t step = 0; step < quote.len; step = after(quote, step)) {
        if (here >= source.len || sign_at(source, here) != sign_at(quote, step)) return false;
        here = after(source, here);
    }
    return is_whole(source, place, here);
}

static bool open_window(window *view, core_str_t source, core_str_t quote) {
    *view = (window){.power = 1};
    for (size_t step = 0; step < quote.len; step = after(quote, step)) {
        if (view->end >= source.len) return false;
        view->wanted = view->wanted * mixer + sign_at(quote, step);
        view->seen = view->seen * mixer + sign_at(source, view->end);
        view->power *= mixer;
        view->end = after(source, view->end);
    }
    return true;
}

static size_t first_place(core_str_t source, core_str_t quote) {
    window view;
    if (!open_window(&view, source, quote)) return CORE_NPOS;
    while (view.seen != view.wanted || !is_whole(source, view.begin, view.end) || !stands_at(source, quote, view.begin)) {
        if (view.end >= source.len) return CORE_NPOS;
        view.seen = view.seen * mixer + sign_at(source, view.end) - view.power * sign_at(source, view.begin);
        view.end = after(source, view.end);
        view.begin = after(source, view.begin);
    }
    return view.begin;
}

static uint32_t code_of(const unsigned char *bytes, size_t size) {
    uint32_t code = bytes[0] & (LEAD_PAYLOAD >> size);
    for (size_t place = 1; place < size; place++) code = (code << UTF8_CONTINUATION_BITS) | (bytes[place] & UTF8_CONTINUATION_MASK);
    return code;
}

static bool is_letter(const unsigned char *bytes, size_t size) {
    uint32_t code;
    if (size == 0) return false;
    if (size == 1) return is_word(bytes[0]) && bytes[0] != '_';
    code = code_of(bytes, size);
    for (size_t row = 0; row < sizeof no_letters / sizeof no_letters[0]; row++) {
        if (code >= no_letters[row].first && code <= no_letters[row].last) return false;
    }
    return true;
}

static bool says_enough(core_str_t quote) {
    const unsigned char *bytes = (const unsigned char *)quote.ptr;
    uint32_t letters = 0;
    for (size_t place = 0; place < quote.len && letters < WORKNOTE_QUOTE_LETTERS; place++) {
        letters += is_letter(bytes + place, json_utf8_seq_len(bytes + place, quote.len - place)) ? 1u : 0u;
    }
    return letters == WORKNOTE_QUOTE_LETTERS;
}

worknote_found worknote_quote_at(core_str_t source, core_str_t quote, size_t place) {
    core_str_t words = core_str_trim(quote);
    size_t found;
    if (!says_enough(words)) return (worknote_found){WORKNOTE_NOT_THERE, 0};
    if (stands_at(source, words, place)) return (worknote_found){WORKNOTE_THERE, place};
    found = first_place(source, words);
    if (found == CORE_NPOS) return (worknote_found){WORKNOTE_NOT_THERE, 0};
    return (worknote_found){WORKNOTE_ELSEWHERE, found};
}
