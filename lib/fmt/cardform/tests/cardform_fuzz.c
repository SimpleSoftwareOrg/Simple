#include <stdlib.h>
#include <string.h>

#include "lib/fmt/cardform/tests/cardform_kit.h"

enum { FUZZ_EDITS = 24, FUZZ_EDIT_BYTES = 4, FUZZ_CHANGE_BYTES = 4, FUZZ_PLACES = 6 };

static const cardform fuzz_nothing;
static cardform fuzz_answer;
static cardform fuzz_again;
static cardform_kit_text fuzz_text;
static cardform_kit_text fuzz_written;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static core_str_t piece_of(uint8_t choice) {
    static const char *const pieces[] = {"\n", " ", "card list\n", "card", "quote ", "quote 5", "ask 1\n", "answer b\n", "row 5 a\n", "same\n",
                                         "a\nrow 5 x", "5 x", "Hi\ncard question\nask 1", "0", "9", "-", ".", "Z", "", "\t", "\xC3\xA9", "\xE2\x80\x8B"};
    return core_str_from_cstr(pieces[choice % (sizeof pieces / sizeof pieces[0])]);
}

static void splice(size_t place, size_t length, core_str_t piece) {
    size_t used = core_buf_len(&fuzz_text.buf);
    if (length > used - place) length = used - place;
    if (used - length + piece.len >= sizeof fuzz_text.room) return;
    memmove(fuzz_text.room + place + piece.len, fuzz_text.room + place + length, used - place - length);
    memcpy(fuzz_text.room + place, piece.ptr, piece.len);
    fuzz_text.buf.len = used - length + piece.len;
}

static void edit(const uint8_t *bytes) {
    size_t used = core_buf_len(&fuzz_text.buf);
    size_t place = used == 0 ? 0 : (bytes[0] * 256u + bytes[1]) % used;
    if ((bytes[3] & 1u) != 0u) {
        while (place > 0 && fuzz_text.room[place - 1u] != '\n') place--;
    }
    splice(place, bytes[3] / 8u, piece_of(bytes[2]));
}

static core_str_t make_text(const uint8_t *data, size_t size) {
    (void)core_buf_init(&fuzz_text.buf, fuzz_text.room, sizeof fuzz_text.room);
    if ((data[0] & 1u) != 0u) {
        core_buf_put(&fuzz_text.buf, data + 1, size - 1u);
    } else {
        core_buf_put_str(&fuzz_text.buf, cardform_kit_example());
        for (size_t edits = 0; edits < FUZZ_EDITS && 1u + (edits + 1u) * FUZZ_EDIT_BYTES <= size; edits++) edit(data + 1u + edits * FUZZ_EDIT_BYTES);
    }
    return (core_str_t){fuzz_text.room, core_buf_len(&fuzz_text.buf)};
}

static void check_refusal(core_str_t text, const cardform_refusal *why) {
    uint32_t lines = 2;
    for (size_t place = 0; place < text.len; place++) lines += text.ptr[place] == '\n' ? 1u : 0u;
    require(why->reason != CARDFORM_OK && why->expected != NULL && why->expected[0] != '\0' && why->line <= lines);
    require(why->reason == CARDFORM_BAD_SIZE || (why->line > 0 && why->column > 0));
    require(memcmp(&fuzz_answer, &fuzz_nothing, sizeof fuzz_answer) == 0);
}

static bool write_answer(void) {
    (void)core_buf_init(&fuzz_written.buf, fuzz_written.room, sizeof fuzz_written.room);
    return cardform_write(&fuzz_answer, &fuzz_written.buf);
}

static void check_same_card(const cardform_card *card, const cardform_card *again) {
    require(card->kind == again->kind && card->count == again->count);
    for (uint32_t place = 0; place < card->count; place++) {
        const cardform_line *line = &card->lines[place];
        const cardform_line *other = &again->lines[place];
        require(line->field == other->field && line->number == other->number && line->quote == other->quote);
        require(core_str_eq(line->text, other->text) && (line->quote == 0 || line->text.len == 0));
    }
}

static void check_reads_the_same(void) {
    cardform_refusal why;
    require(cardform_read(core_buf_str(&fuzz_written.buf), &fuzz_again, &why));
    require(core_str_eq(fuzz_again.words, fuzz_answer.words) && fuzz_again.count == fuzz_answer.count);
    for (uint32_t place = 0; place < fuzz_answer.count; place++) check_same_card(&fuzz_answer.cards[place], &fuzz_again.cards[place]);
}

static void change(const uint8_t *bytes) {
    cardform_card *card = &fuzz_answer.cards[bytes[1] % CARDFORM_CARDS];
    cardform_line *line = &card->lines[bytes[2] % CARDFORM_LINES % (card->count + 1u)];
    switch (bytes[0] % (FUZZ_PLACES + 2)) {
    case 0: line->number = bytes[3]; break;
    case 1: line->quote = bytes[3]; break;
    case 2: line->text = piece_of(bytes[3]); break;
    case 3: line->field = (cardform_field)(bytes[3] % (CARDFORM_FIELDS + 1)); break;
    case 4: card->kind = (cardform_kind)(bytes[3] % (CARDFORM_KINDS + 1)); break;
    case 5: card->count = bytes[3] % (CARDFORM_LINES + 2); break;
    case FUZZ_PLACES: fuzz_answer.words = piece_of(bytes[3]); break;
    default: fuzz_answer.count = bytes[3] % (CARDFORM_CARDS + 2); break;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    cardform_refusal why;
    if (size == 0) return 0;
    core_str_t text = make_text(data, size);
    if (!cardform_read(text, &fuzz_answer, &why)) {
        check_refusal(text, &why);
        return 0;
    }
    require(write_answer() && core_str_eq(core_buf_str(&fuzz_written.buf), text));
    check_reads_the_same();
    if (size <= FUZZ_CHANGE_BYTES) return 0;
    change(data + size - FUZZ_CHANGE_BYTES);
    if (write_answer()) check_reads_the_same();
    else require(core_buf_len(&fuzz_written.buf) == 0);
    return 0;
}
