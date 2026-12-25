#include "lib/view/facelist/face_list_words.h"

#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/face/face_words.h"

enum {
    FACE_LIST_ASK_BYTES = 400,
    FACE_LIST_MARK_MAX = 2,
    FACE_LIST_THOUSAND = 1000,
    FACE_LIST_HUNDRED = 100,
    FACE_LIST_TEN = 10,
    FACE_LIST_SPACE_BYTE = 0x20,
    FACE_LIST_DELETE_BYTE = 0x7F,
    FACE_LIST_CTRL_LAST = 0x9F,
    FACE_LIST_CTRL_FIRST = 0x80,
    FACE_LIST_LINE_SEP = 0x2028,
    FACE_LIST_PARA_SEP = 0x2029,
    FACE_LIST_LEAD_MASK = 0x7F,
    FACE_LIST_CONT_BITS = 6,
    FACE_LIST_CONT_MASK = 0x3F
};

typedef enum face_list_kind {
    FACE_LIST_LEFT_OUT = 0,
    FACE_LIST_SPACE = 1,
    FACE_LIST_SEEN = 2,
    FACE_LIST_HIDDEN_EMOJI = 3,
    FACE_LIST_QUOTE = 4,
    FACE_LIST_BROKEN = 5
} face_list_kind;

typedef struct face_list_sign {
    core_str_t bytes;
    uint32_t code;
    face_list_kind kind;
} face_list_sign;

typedef struct face_list_clean_state {
    core_buf_t *out;
    size_t cut;
    bool space;
    bool overflow;
    uint8_t reserved[6];
} face_list_clean_state;

typedef struct face_list_scan {
    size_t quotes;
    size_t first_quote;
    size_t second_quote;
    size_t marks;
} face_list_scan;

static const char face_list_mark_text[] = "{thing}";
static const char face_list_ellipsis[] = "\xE2\x80\xA6";
static const char face_list_digits[] = "0123456789";

static const uint32_t face_list_quotes[] = {
    0x0022u, 0x00ABu, 0x00BBu, 0x201Cu, 0x201Du, 0x201Eu, 0x201Fu,
    0x275Du, 0x275Eu, 0x301Du, 0x301Eu, 0x301Fu, 0xFF02u
};

static bool face_list_str_valid(core_str_t text) {
    return text.len == 0 || text.ptr != NULL;
}

static bool face_list_buf_ready(const core_buf_t *out) {
    return out != NULL && !core_buf_overflow(out);
}

static bool face_list_finish(core_buf_t *out, size_t before) {
    if (core_buf_overflow(out)) {
        core_buf_truncate(out, before);
        return false;
    }
    return true;
}

static void face_list_put_triple(core_buf_t *out, uint64_t value) {
    core_buf_put_char(out, face_list_digits[value / FACE_LIST_HUNDRED % FACE_LIST_TEN]);
    core_buf_put_char(out, face_list_digits[value / FACE_LIST_TEN % FACE_LIST_TEN]);
    core_buf_put_char(out, face_list_digits[value % FACE_LIST_TEN]);
}

static void face_list_put_count(core_buf_t *out, uint64_t rest) {
    face_words words = {0};
    if (rest <= (uint64_t)INT64_MAX) {
        core_buf_put_str(out, face_words_number(&words, (int64_t)rest));
        return;
    }
    core_buf_put_str(out, face_words_number(&words, (int64_t)(rest / FACE_LIST_THOUSAND)));
    core_buf_put_char(out, ',');
    face_list_put_triple(out, rest % FACE_LIST_THOUSAND);
}

bool face_list_more(uint64_t rest, core_buf_t *out) {
    if (!face_list_buf_ready(out)) {
        return false;
    }
    if (rest == 0) {
        return true;
    }
    size_t before = core_buf_len(out);
    face_list_put_count(out, rest);
    core_buf_put_str(out, core_str_from_cstr(" more"));
    return face_list_finish(out, before);
}

bool face_list_empty(core_str_t words, core_str_t plural, core_buf_t *out) {
    if (!face_list_buf_ready(out) || !face_list_str_valid(words) || !face_list_str_valid(plural)) {
        return false;
    }
    if (words.len == 0 && plural.len == 0) {
        return false;
    }
    size_t before = core_buf_len(out);
    if (words.len > 0) {
        core_buf_put_str(out, words);
    } else {
        core_buf_put_str(out, core_str_from_cstr("No "));
        core_buf_put_str(out, plural);
        core_buf_put_str(out, core_str_from_cstr(" yet."));
    }
    return face_list_finish(out, before);
}

static uint32_t face_list_code_point(const unsigned char *bytes, size_t size) {
    if (size == 1) {
        return bytes[0];
    }
    uint32_t value = (uint32_t)(bytes[0] & (FACE_LIST_LEAD_MASK >> size));
    for (size_t step = 1; step < size; step++) {
        value = (value << FACE_LIST_CONT_BITS) | (uint32_t)(bytes[step] & FACE_LIST_CONT_MASK);
    }
    return value;
}

static bool face_list_is_quote(uint32_t code) {
    size_t count = sizeof face_list_quotes / sizeof face_list_quotes[0];
    for (size_t index = 0; index < count; index++) {
        if (face_list_quotes[index] == code) {
            return true;
        }
    }
    return false;
}

static bool face_list_is_break(uint32_t code) {
    if (code <= FACE_LIST_SPACE_BYTE || code == FACE_LIST_DELETE_BYTE) {
        return true;
    }
    if (code >= FACE_LIST_CTRL_FIRST && code <= FACE_LIST_CTRL_LAST) {
        return true;
    }
    return code == FACE_LIST_LINE_SEP || code == FACE_LIST_PARA_SEP;
}

static face_list_kind face_list_classify(const unsigned char *bytes, size_t length, size_t place, size_t taken) {
    uint32_t code = face_list_code_point(bytes + place, taken);
    if (face_list_is_break(code)) {
        return FACE_LIST_SPACE;
    }
    if (face_list_is_quote(code)) {
        return FACE_LIST_QUOTE;
    }
    if (code == '{' || code == '}') {
        return FACE_LIST_LEFT_OUT;
    }
    if (json_utf8_hidden(bytes + place, taken)) {
        return json_utf8_in_emoji(bytes, length, place) ? FACE_LIST_HIDDEN_EMOJI : FACE_LIST_LEFT_OUT;
    }
    return FACE_LIST_SEEN;
}

static face_list_sign face_list_read_sign(core_str_t text, size_t place) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t taken = json_utf8_seq_len(bytes + place, text.len - place);
    face_list_sign sign = {.bytes = {.ptr = text.ptr + place, .len = taken == 0 ? 1 : taken}, .kind = FACE_LIST_BROKEN};
    if (taken == 0) {
        return sign;
    }
    sign.code = face_list_code_point(bytes + place, taken);
    sign.kind = face_list_classify(bytes, text.len, place, taken);
    return sign;
}

static core_str_t face_list_sign_bytes(face_list_sign sign) {
    if (sign.kind == FACE_LIST_QUOTE) {
        return core_str_from_cstr("'");
    }
    if (sign.kind == FACE_LIST_BROKEN) {
        return core_str_from_cstr("?");
    }
    return sign.bytes;
}

static void face_list_record_cut(face_list_clean_state *state, face_list_kind kind) {
    size_t used = core_buf_len(state->out);
    size_t more_len = sizeof face_list_ellipsis - 1;
    if (kind != FACE_LIST_HIDDEN_EMOJI && used + more_len <= FACE_LIST_THING_BYTES) {
        state->cut = used;
    }
}

static void face_list_emit_sign(face_list_clean_state *state, face_list_sign sign) {
    core_str_t emit = face_list_sign_bytes(sign);
    size_t used = core_buf_len(state->out);
    size_t gap = (state->space && used > 0) ? 1 : 0;
    if (used + gap + emit.len > FACE_LIST_THING_BYTES) {
        state->overflow = true;
        return;
    }
    if (gap > 0) {
        core_buf_put_char(state->out, ' ');
    }
    state->space = false;
    core_buf_put_str(state->out, emit);
    face_list_record_cut(state, sign.kind);
}

static void face_list_clean_step(face_list_clean_state *state, face_list_sign sign) {
    if (sign.kind == FACE_LIST_SPACE) {
        state->space = true;
        return;
    }
    if (sign.kind == FACE_LIST_LEFT_OUT) {
        return;
    }
    face_list_emit_sign(state, sign);
}

static core_str_t face_list_clean_thing(core_str_t thing, char storage[FACE_LIST_THING_BYTES + 1]) {
    core_buf_t buffer;
    if (!core_buf_init(&buffer, storage, FACE_LIST_THING_BYTES + 1)) {
        return (core_str_t){NULL, 0};
    }
    face_list_clean_state state = {.out = &buffer};
    size_t place = 0;
    while (place < thing.len && !state.overflow) {
        face_list_sign sign = face_list_read_sign(thing, place);
        place += sign.bytes.len;
        face_list_clean_step(&state, sign);
    }
    if (state.overflow) {
        core_buf_truncate(&buffer, state.cut);
        core_buf_put_str(&buffer, core_str_from_cstr(face_list_ellipsis));
    }
    return core_buf_str(&buffer);
}

static bool face_list_line_sound(core_str_t text) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t place = 0;
    while (place < text.len) {
        size_t taken = json_utf8_seq_len(bytes + place, text.len - place);
        if (taken == 0) {
            return false;
        }
        if (taken == 1 && (bytes[place] < FACE_LIST_SPACE_BYTE || bytes[place] == FACE_LIST_DELETE_BYTE)) {
            return false;
        }
        if (taken > 1 && json_utf8_hidden(bytes + place, taken)) {
            return false;
        }
        place += taken;
    }
    return true;
}

static bool face_list_ends_sentence(core_str_t text) {
    if (text.len >= 2 && text.ptr[text.len - 2] == '.' && text.ptr[text.len - 1] == '"') {
        return true;
    }
    return text.len >= 1 && text.ptr[text.len - 1] == '.';
}

static bool face_list_mark_here(core_str_t text, size_t place) {
    core_str_t tail = {.ptr = text.ptr + place, .len = text.len - place};
    return core_str_starts_with(tail, core_str_from_cstr(face_list_mark_text));
}

static void face_list_note_quote(face_list_scan *scan, size_t place) {
    if (scan->quotes == 0) {
        scan->first_quote = place;
    } else if (scan->quotes == 1) {
        scan->second_quote = place;
    }
    scan->quotes++;
}

static bool face_list_scan_brace(core_str_t text, size_t mark_limit, face_list_scan *scan, size_t *place) {
    if (mark_limit == 0 || !face_list_mark_here(text, *place)) {
        return false;
    }
    scan->marks++;
    *place += sizeof face_list_mark_text - 1;
    return true;
}

static bool face_list_scan_step(core_str_t text, size_t mark_limit, face_list_scan *scan, size_t *place) {
    char letter = text.ptr[*place];
    if (letter == '{') {
        return face_list_scan_brace(text, mark_limit, scan, place);
    }
    if (letter == '}') {
        return false;
    }
    if (letter == '"') {
        face_list_note_quote(scan, *place);
    }
    (*place)++;
    return true;
}

static bool face_list_scan_text(core_str_t text, size_t mark_limit, face_list_scan *scan) {
    size_t place = 0;
    while (place < text.len) {
        if (!face_list_scan_step(text, mark_limit, scan, &place)) {
            return false;
        }
    }
    return scan->marks <= mark_limit;
}

static bool face_list_quoted_nonempty(core_str_t text, const face_list_scan *scan) {
    if (scan->quotes != 2 || scan->second_quote <= scan->first_quote + 1) {
        return false;
    }
    core_str_t inside = {.ptr = text.ptr + scan->first_quote + 1, .len = scan->second_quote - scan->first_quote - 1};
    return core_str_trim(inside).len > 0;
}

static bool face_list_no_ellipsis(core_str_t text) {
    if (core_str_find(text, core_str_from_cstr("...")) != CORE_NPOS) {
        return false;
    }
    return core_str_find(text, core_str_from_cstr(face_list_ellipsis)) == CORE_NPOS;
}

static bool face_list_sentence_sound(core_str_t text, size_t mark_limit, size_t *marks_out) {
    if (text.ptr == NULL || text.len == 0 || text.len > FACE_LIST_ASK_BYTES) {
        return false;
    }
    if (!face_list_line_sound(text) || !face_list_ends_sentence(text) || !face_list_no_ellipsis(text)) {
        return false;
    }
    face_list_scan scan = {0};
    if (!face_list_scan_text(text, mark_limit, &scan) || !face_list_quoted_nonempty(text, &scan)) {
        return false;
    }
    if (marks_out != NULL) {
        *marks_out = scan.marks;
    }
    return true;
}

bool face_list_foot_sound(const face_list_foot *foot) {
    if (foot == NULL) {
        return false;
    }
    size_t marks = 0;
    if (!face_list_sentence_sound(foot->ask, FACE_LIST_MARK_MAX, &marks)) {
        return false;
    }
    if (marks == 0 && foot->without.len == 0) {
        return true;
    }
    return face_list_sentence_sound(foot->without, 0, NULL);
}

static void face_list_write_marked(core_str_t ask, core_str_t cleaned, core_buf_t *out) {
    size_t place = 0;
    size_t mark_len = sizeof face_list_mark_text - 1;
    while (place < ask.len) {
        if (ask.ptr[place] == '{' && face_list_mark_here(ask, place)) {
            core_buf_put_str(out, cleaned);
            place += mark_len;
        } else {
            core_buf_put_char(out, ask.ptr[place]);
            place++;
        }
    }
}

bool face_list_foot_write(const face_list_foot *foot, core_buf_t *out) {
    if (!face_list_buf_ready(out) || !face_list_foot_sound(foot) || !face_list_str_valid(foot->thing)) {
        return false;
    }
    size_t before = core_buf_len(out);
    if (core_str_find(foot->ask, core_str_from_cstr(face_list_mark_text)) == CORE_NPOS) {
        core_buf_put_str(out, foot->ask);
        return face_list_finish(out, before);
    }
    char storage[FACE_LIST_THING_BYTES + 1];
    core_str_t cleaned = face_list_clean_thing(foot->thing, storage);
    if (cleaned.len == 0) {
        core_buf_put_str(out, foot->without);
    } else {
        face_list_write_marked(foot->ask, cleaned, out);
    }
    return face_list_finish(out, before);
}
