#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/text_signs/src/text_signs_internal.h"
#include "systems/posting/editorial/text_signs/text_signs.h"

typedef struct signs_named {
    uint32_t first;
    uint32_t last;
    const char *words;
} signs_named;

static const signs_named SIGNS_NAMED[] = {
    {0x000Du, 0x000Du, "a line break of an old kind"},
    {0x0000u, 0x001Fu, "a control character"},
    {0x0085u, 0x0085u, "a line break of another kind"},
    {0x007Fu, 0x009Fu, "a control character"},
    {0x00ADu, 0x00ADu, "a soft hyphen"},
    {0x200Eu, 0x200Fu, "it turns the reading direction"},
    {0x2028u, 0x2029u, "a line break of another kind"},
    {0x202Au, 0x202Eu, "it turns the reading direction"},
    {0x2066u, 0x2069u, "it turns the reading direction"},
    {0x2800u, 0x2800u, "an empty braille sign"},
};

static uint32_t code_of(const unsigned char *bytes, size_t width) {
    static const unsigned char lead_bits[] = {0x00u, 0x7Fu, 0x1Fu, 0x0Fu, 0x07u};
    uint32_t code = (uint32_t)bytes[0] & lead_bits[width];
    for (size_t index = 1u; index < width; index++) {
        code = (code << UTF8_CONTINUATION_BITS) | ((uint32_t)bytes[index] & UTF8_CONTINUATION_MASK);
    }
    return code;
}

static const char *name_of(uint32_t code) {
    for (size_t index = 0u; index < sizeof SIGNS_NAMED / sizeof SIGNS_NAMED[0]; index++) {
        if (code >= SIGNS_NAMED[index].first && code <= SIGNS_NAMED[index].last) return SIGNS_NAMED[index].words;
    }
    return "it shows as nothing";
}

enum { CODE_DIGITS_LEAST = 4, CODE_DIGITS_MOST = 6, CODE_DIGIT_BITS = 4, CODE_DIGIT_MASK = 0x0F };

static void put_code(posting_view_buf *buf, uint32_t code) {
    static const char digits[] = "0123456789ABCDEF";
    uint32_t places = CODE_DIGITS_LEAST;
    while (places < CODE_DIGITS_MOST && code >> (CODE_DIGIT_BITS * places) != 0u) places += 1u;
    posting_view_buf_cstr(buf, "U+");
    for (uint32_t place = places; place > 0u; place--) {
        posting_view_buf_raw(buf, &digits[(code >> (CODE_DIGIT_BITS * (place - 1u))) & CODE_DIGIT_MASK], 1u);
    }
}

static size_t line_start(core_str_t text, size_t place, uint32_t *line) {
    size_t start = 0u;
    *line = 1u;
    for (size_t index = 0u; index < place; index++) {
        if (text.ptr[index] != '\n') continue;
        start = index + 1u;
        *line += 1u;
    }
    return start;
}

static bool is_quoted(core_str_t text, size_t place, size_t width) {
    const unsigned char *bytes = (const unsigned char *)text.ptr + place;
    if (json_utf8_seq_len(bytes, width) != width) return false;
    return bytes[0] == '\t' || !text_signs_nobody_sees(bytes, width);
}

static uint32_t count_quoted(core_str_t text, size_t start, size_t end) {
    uint32_t count = 0u;
    while (start < end) {
        const size_t width = text_signs_at(text, start).width;
        if (is_quoted(text, start, width)) count += 1u;
        start += width;
    }
    return count;
}

static void put_quoted(posting_view_buf *buf, core_str_t text, size_t start, size_t end) {
    const uint32_t count = count_quoted(text, start, end);
    uint32_t left_out = count > TEXT_SIGNS_QUOTED ? count - TEXT_SIGNS_QUOTED : 0u;
    while (start < end) {
        const size_t width = text_signs_at(text, start).width;
        if (is_quoted(text, start, width)) {
            if (left_out == 0u) posting_view_buf_plain(buf, text.ptr + start, width);
            else left_out -= 1u;
        }
        start += width;
    }
}

static void put_place(posting_view_buf *buf, core_str_t text, size_t place) {
    uint32_t line = 0u;
    const size_t start = line_start(text, place, &line);
    if (count_quoted(text, start, place) == 0u) {
        posting_view_buf_cstr(buf, "at the start of line ");
        posting_view_buf_u64(buf, line);
        return;
    }
    posting_view_buf_cstr(buf, "in line ");
    posting_view_buf_u64(buf, line);
    posting_view_buf_cstr(buf, " after \"");
    put_quoted(buf, text, start, place);
    posting_view_buf_cstr(buf, "\"");
}

static void put_sign(posting_view_buf *buf, core_str_t text, size_t place) {
    const uint32_t code = code_of((const unsigned char *)text.ptr + place, text_signs_at(text, place).width);
    put_code(buf, code);
    posting_view_buf_cstr(buf, ", ");
    posting_view_buf_cstr(buf, name_of(code));
}

void text_signs_say_refused(posting_view_buf *buf, core_str_t text, const text_signs_found *found) {
    if (found->refused == 0u) return;
    posting_view_buf_cstr(buf, "Refused: the text has a sign that nobody can see, ");
    put_place(buf, text, found->refused_at);
    posting_view_buf_cstr(buf, " (");
    put_sign(buf, text, found->refused_at);
    posting_view_buf_cstr(buf, ")");
    if (found->refused > 1u) {
        posting_view_buf_cstr(buf, ", and ");
        posting_view_buf_u64(buf, (uint64_t)found->refused - 1u);
        posting_view_buf_cstr(buf, " more after it");
    }
    posting_view_buf_cstr(buf, ". Nothing is stored. To get rid of it, delete the characters around that place, type them again by hand"
                               " and send the text again; put a normal line break or a space where one is missing.");
}

static const char CHANGED_LEAD[] = "changed: ";
static const char CHANGED_TAB[] = " tab became a space";
static const char CHANGED_TABS[] = " tabs became spaces";
static const char CHANGED_AND[] = ", ";
static const char CHANGED_BREAK[] = " line end CR LF became a line break";
static const char CHANGED_BREAKS[] = " line ends CR LF became line breaks";
static const char CHANGED_END[] = ".\n";

enum { CHANGED_COUNT_BYTES = sizeof "4294967295" - 1u };

_Static_assert(sizeof CHANGED_TAB <= sizeof CHANGED_TABS && sizeof CHANGED_BREAK <= sizeof CHANGED_BREAKS, "the words for many are the longer ones");
_Static_assert(sizeof CHANGED_LEAD + sizeof CHANGED_TABS + sizeof CHANGED_AND + sizeof CHANGED_BREAKS + sizeof CHANGED_END +
                       2u * CHANGED_COUNT_BYTES <= TEXT_SIGNS_CHANGED_BYTES,
               "the longest line about changed signs fits the room that the header promises");

static void put_counted(posting_view_buf *buf, uint32_t count, const char *one, const char *many) {
    posting_view_buf_u64(buf, count);
    posting_view_buf_cstr(buf, count == 1u ? one : many);
}

void text_signs_say_changed(posting_view_buf *buf, const text_signs_found *found) {
    if (found->tabs + found->breaks == 0u) return;
    posting_view_buf_cstr(buf, CHANGED_LEAD);
    if (found->tabs > 0u) put_counted(buf, found->tabs, CHANGED_TAB, CHANGED_TABS);
    if (found->tabs > 0u && found->breaks > 0u) posting_view_buf_cstr(buf, CHANGED_AND);
    if (found->breaks > 0u) {
        put_counted(buf, found->breaks, CHANGED_BREAK, CHANGED_BREAKS);
    }
    posting_view_buf_cstr(buf, CHANGED_END);
}

void text_signs_put_stored(posting_view_buf *buf, core_str_t text) {
    static const char lead[] = "The text as stored:\n";
    if (buf->overflow || buf->used + sizeof lead - 1u + text.len > buf->cap) {
        posting_view_buf_cstr(buf, "The text as stored is too long for this answer: call show to read it.");
        return;
    }
    posting_view_buf_cstr(buf, lead);
    posting_view_buf_raw(buf, text.ptr, text.len);
}

static void put_unseen_kind(posting_view_buf *buf, core_str_t text, size_t place) {
    const uint8_t kind = text_signs_at(text, place).kind;
    if (kind == TEXT_SIGNS_TAB) {
        posting_view_buf_cstr(buf, "a tab");
    } else if (kind == TEXT_SIGNS_BREAK) {
        posting_view_buf_cstr(buf, "a line end CR LF");
    } else {
        posting_view_buf_cstr(buf, "a sign nobody can see (");
        put_sign(buf, text, place);
        posting_view_buf_cstr(buf, ")");
    }
}

void text_signs_say_unseen(posting_view_buf *buf, core_str_t text) {
    const text_signs_found found = text_signs_look(text);
    const uint32_t count = found.tabs + found.breaks + found.refused;
    if (count == 0u) return;
    posting_view_buf_cstr(buf, "unseen: ");
    put_unseen_kind(buf, text, found.first_at);
    posting_view_buf_cstr(buf, " ");
    put_place(buf, text, found.first_at);
    if (count == 1u) {
        posting_view_buf_cstr(buf, "; it goes out as it is. To take it out, call edit with the text without it.\n");
        return;
    }
    posting_view_buf_cstr(buf, ", and ");
    posting_view_buf_u64(buf, (uint64_t)count - 1u);
    posting_view_buf_cstr(buf, " more; they go out as they are. To take them out, call edit with the text without them.\n");
}
