#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/cardform/src/cardform_internal.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { LAST_CONTROL = 0x1F, DELETE_SIGN = 0x7F, WORDS_LINE = 2 };

static const char first_line[] = "answer 1";
static const char card_mark[] = "card ";

bool cardform_refuse(const cardform_scan *scan, cardform_reason reason, size_t place, const char *expected) {
    uint32_t before = core_at_most_u32(place, CARDFORM_BYTES);
    *scan->why = (cardform_refusal){reason, scan->number, before + 1u, expected};
    return false;
}

static size_t bad_byte(core_str_t text) {
    size_t place = 0;
    while (place < text.len) {
        const unsigned char *here = (const unsigned char *)text.ptr + place;
        size_t step = json_utf8_seq_len(here, text.len - place);
        if (step == 0 || *here <= LAST_CONTROL || *here == DELETE_SIGN) return place;
        if (json_utf8_hidden(here, step) && !json_utf8_in_emoji((const unsigned char *)text.ptr, text.len, place)) return place;
        place += step;
    }
    return place;
}

static bool outer_sign_bad(char sign) {
    return sign == ' ' || sign == '\n';
}

static bool refuse_words(const cardform_scan *scan, cardform_reason reason, const char *expected) {
    *scan->why = (cardform_refusal){reason, WORDS_LINE, 1, expected};
    return false;
}

static bool close_words(cardform_scan *scan) {
    size_t start = sizeof first_line;
    size_t end = (size_t)(scan->line.ptr - scan->text.ptr);
    core_str_t words = {scan->text.ptr + start, end > start ? end - start - 1u : 0u};
    scan->words = words;
    if (scan->form != NULL) scan->form->words = words;
    if (words.len == 0 || outer_sign_bad(words.ptr[0]) || outer_sign_bad(words.ptr[words.len - 1u])) {
        return refuse_words(scan, CARDFORM_NO_WORDS, "words before the first card, no space or empty line around them");
    }
    return words.len <= CARDFORM_WORDS_BYTES || refuse_words(scan, CARDFORM_LONG_WORDS, "at most 4096 bytes of words");
}

static uint32_t count_of(const cardform_scan *scan, const cardform_need *need) {
    uint32_t count = 0;
    for (uint32_t field = 0; field < CARDFORM_FIELDS; field++) count += (need->fields >> field & 1u) != 0u ? scan->counts[field] : 0u;
    return count;
}

static bool close_card(const cardform_scan *scan) {
    const cardform_need *needs = cardform_shapes[scan->kind].needs;
    for (uint32_t place = 0; place < CARDFORM_NEEDS; place++) {
        if (count_of(scan, &needs[place]) < needs[place].least) return cardform_refuse(scan, CARDFORM_MISSING, 0, needs[place].expected);
    }
    if (scan->kind != CARDFORM_QUESTION || scan->counts[CARDFORM_ANSWER] != 1u) return true;
    return cardform_refuse(scan, CARDFORM_MISSING, 0, needs[0].expected);
}

static bool close_part(cardform_scan *scan) {
    return scan->cards == 0 ? close_words(scan) : close_card(scan);
}

static cardform_kind find_kind(core_str_t word) {
    for (uint32_t place = CARDFORM_REQUEST; place < CARDFORM_KINDS; place++) {
        if (cardform_same(word, cardform_shapes[place].word)) return cardform_shapes[place].kind;
    }
    return CARDFORM_NO_KIND;
}

static bool open_card(cardform_scan *scan) {
    size_t mark = sizeof card_mark - 1u;
    size_t place = scan->line.len < mark ? scan->line.len : mark;
    if (!close_part(scan)) return false;
    if (scan->cards == CARDFORM_CARDS) return cardform_refuse(scan, CARDFORM_TOO_MANY, 0, "at most 6 cards");
    scan->kind = find_kind((core_str_t){scan->line.ptr + place, scan->line.len - place});
    if (scan->kind == CARDFORM_NO_KIND) {
        return cardform_refuse(scan, CARDFORM_UNKNOWN_KIND, place, "request, figure, list, difference, mockup or question");
    }
    memset(scan->counts, 0, sizeof scan->counts);
    scan->lines = 0;
    if (scan->form != NULL) {
        scan->form->cards[scan->cards].kind = scan->kind;
        scan->form->count = scan->cards + 1u;
    }
    scan->cards++;
    return true;
}

static bool admit(cardform_scan *scan, const cardform_line *line) {
    const cardform_need *need = cardform_need_of(scan->kind, line->field);
    bool beside_ask = scan->counts[CARDFORM_ASK] > 0 || (line->field == CARDFORM_ASK && scan->lines > 0);
    if (count_of(scan, need) == need->most || (scan->kind == CARDFORM_QUESTION && beside_ask)) {
        return cardform_refuse(scan, CARDFORM_TOO_MANY, 0, need->expected);
    }
    if (scan->form != NULL) {
        cardform_card *card = &scan->form->cards[scan->cards - 1u];
        card->lines[card->count] = *line;
        card->count++;
    }
    scan->counts[line->field]++;
    scan->lines++;
    return true;
}

static bool read_field(cardform_scan *scan) {
    core_str_t word;
    bool more = core_str_split_once(scan->line, core_str_from_cstr(" "), &word, NULL);
    for (uint32_t place = 0; place < CARDFORM_FIELDS; place++) {
        cardform_line line = {.field = cardform_rows[place].field};
        if (cardform_need_of(scan->kind, line.field) == NULL || !cardform_same(word, cardform_rows[place].word)) continue;
        scan->place = word.len + (more ? 1u : 0u);
        return cardform_read_value(scan, &line) && admit(scan, &line);
    }
    return cardform_refuse(scan, CARDFORM_UNKNOWN_WORD, 0, cardform_shapes[scan->kind].fields);
}

static bool opens_card(core_str_t line) {
    return core_str_starts_with(line, core_str_from_cstr(card_mark)) || cardform_same(line, "card");
}

static bool read_line(cardform_scan *scan, bool ended) {
    size_t bad = bad_byte(scan->line);
    scan->number++;
    if (bad < scan->line.len) return cardform_refuse(scan, CARDFORM_BAD_BYTE, bad, "no hidden or control character");
    if (!ended) return cardform_refuse(scan, CARDFORM_CUT, scan->line.len, "a line feed at the end");
    if (scan->number == 1u) return cardform_same(scan->line, first_line) || cardform_refuse(scan, CARDFORM_BAD_VERSION, 0, first_line);
    if (opens_card(scan->line)) return open_card(scan);
    return scan->cards == 0 || read_field(scan);
}

bool cardform_scan_text(core_str_t text, cardform_scan *scan) {
    core_str_t rest = text;
    if (text.len == 0 || text.len > CARDFORM_BYTES) {
        *scan->why = (cardform_refusal){CARDFORM_BAD_SIZE, 0, 0, "1 to 16384 bytes"};
        return false;
    }
    scan->text = text;
    while (rest.len > 0) {
        bool ended = core_str_split_once(rest, core_str_from_cstr("\n"), &scan->line, &rest);
        if (!read_line(scan, ended)) return false;
    }
    scan->line = (core_str_t){text.ptr + text.len, 0};
    scan->number++;
    return close_part(scan);
}

bool cardform_read(core_str_t text, cardform *answer, cardform_refusal *why) {
    cardform_scan scan = {.form = answer, .why = why};
    if (answer != NULL) memset(answer, 0, sizeof *answer);
    if (why == NULL) return false;
    *why = (cardform_refusal){CARDFORM_OK, 0, 0, ""};
    if (answer == NULL || (text.ptr == NULL && text.len > 0)) {
        *why = (cardform_refusal){CARDFORM_BAD_ARGUMENT, 0, 0, "a text and room for the answer"};
        return false;
    }
    if (cardform_scan_text(text, &scan)) return true;
    memset(answer, 0, sizeof *answer);
    return false;
}
