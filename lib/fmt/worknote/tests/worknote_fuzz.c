#include <stdlib.h>
#include <string.h>

#include "lib/fmt/worknote/tests/worknote_kit.h"

enum { FUZZ_EDITS = 16, FUZZ_EDIT_BYTES = 3 };

static worknote_reader fuzz_reader;
static worknote fuzz_note;
static worknote fuzz_again;
static worknote fuzz_empty;
static kit_text fuzz_file;
static kit_text fuzz_written;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void edit(const uint8_t *bytes) {
    static const char *const pieces[] = {"\"", "\\n", "\\t", "{", "}", "[", "]", ",", ":", "\"what\": ", "\"claims\": [",
                                         "\"place\": 7", "@", "", "\xC3\xA9", "\xE2\x80\xAE"};
    core_str_t piece = core_str_from_cstr(pieces[bytes[2] % 16u]);
    size_t used = core_buf_len(&fuzz_file.buf);
    size_t place = used == 0 ? 0 : (bytes[0] * 256u + bytes[1]) % used;
    size_t gone = bytes[2] / 16u;
    if (gone > used - place) gone = used - place;
    memmove(fuzz_file.room + place + piece.len, fuzz_file.room + place + gone, used - place - gone);
    memcpy(fuzz_file.room + place, piece.ptr, piece.len);
    fuzz_file.buf.len = used - gone + piece.len;
}

static core_str_t make_file(const uint8_t *data, size_t size) {
    if (size == 0 || data[0] % 2u == 0) return (core_str_t){(const char *)data, size};
    (void)core_buf_init(&fuzz_file.buf, fuzz_file.room, sizeof fuzz_file.room);
    core_buf_put_str(&fuzz_file.buf, worknote_kit_note());
    for (size_t place = 1; place + FUZZ_EDIT_BYTES <= size && place < FUZZ_EDITS * FUZZ_EDIT_BYTES; place += FUZZ_EDIT_BYTES) edit(data + place);
    return (core_str_t){fuzz_file.room, core_buf_len(&fuzz_file.buf)};
}

static void check_limits(const worknote *note) {
    require(note->what.length >= 1u && note->what.length <= 1000u);
    require(note->why.length >= 1u && note->why.length <= 1000u);
    require(note->rejected_count <= 6u && note->claim_count <= 3u);
    for (uint32_t index = 0; index < note->rejected_count; index++) require(note->rejected[index].length >= 1u && note->rejected[index].length <= 300u);
    for (uint32_t index = 0; index < note->claim_count; index++) {
        const worknote_claim *claim = &note->claims[index];
        require(claim->says.length >= 1u && claim->says.length <= 300u);
        require(claim->quote.length >= 1u && claim->quote.length <= 300u);
        require(claim->source.length >= 9u && claim->source.length <= 300u);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    worknote_refusal refusal = worknote_read(&fuzz_reader, make_file(data, size), &fuzz_note);
    if (refusal.fault != WORKNOTE_GOOD) {
        require(memcmp(&fuzz_note, &fuzz_empty, sizeof fuzz_note) == 0);
        return 0;
    }
    check_limits(&fuzz_note);
    (void)core_buf_init(&fuzz_written.buf, fuzz_written.room, WORKNOTE_TEXT_MOST);
    require(worknote_write(&fuzz_note, &fuzz_written.buf));
    require(worknote_kit_parse(core_buf_str(&fuzz_written.buf), &fuzz_again));
    require(memcmp(&fuzz_note, &fuzz_again, sizeof fuzz_note) == 0);
    return 0;
}
