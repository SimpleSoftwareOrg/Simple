#include <stdlib.h>
#include <string.h>

#include "lib/fmt/reldecl/tests/reldecl_kit.h"

enum { FUZZ_EDITS = 24, FUZZ_EDIT_BYTES = 4 };

static reldecl fuzz_decl;
static reldecl fuzz_again;
static reldecl_kit_text fuzz_text;
static reldecl_kit_text fuzz_first;
static reldecl_kit_text fuzz_second;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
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
    static const char *const pieces[] = {"\n", " ", "%", "+", "-", ".", "0", "9", "any", "where a=1 ", "new a\n", "of", "x", "",
                                         "time 3x\n", "place b\n", "change a b any\n", "figure c ms worse down alarm 5\n", "=", "\xC3\xA9"};
    core_str_t piece = core_str_from_cstr(pieces[bytes[2] % (sizeof pieces / sizeof pieces[0])]);
    size_t used = core_buf_len(&fuzz_text.buf);
    size_t place = used == 0 ? 0 : (bytes[0] * 256u + bytes[1]) % used;
    if ((bytes[3] & 1u) != 0u) {
        while (place > 0 && fuzz_text.room[place - 1u] != '\n') place--;
    }
    splice(place, bytes[3] / 8u, piece);
}

static void make_text(const uint8_t *data, size_t size) {
    reldecl_kit_start(&fuzz_text);
    if ((data[0] & 1u) == 0u) {
        core_buf_put(&fuzz_text.buf, data + 1, size - 1u);
        return;
    }
    reldecl_kit_put(&fuzz_text, RELDECL_FULL);
    for (size_t place = 1; place + FUZZ_EDIT_BYTES <= size && place < FUZZ_EDITS * FUZZ_EDIT_BYTES; place += FUZZ_EDIT_BYTES) edit(data + place);
}

static void same_words(const reldecl_row *one, const reldecl_row *two) {
    require(one->word == two->word && one->line == two->line);
    require(core_str_eq(one->name, two->name) && core_str_eq(one->field, two->field));
    require(core_str_eq(one->share_of, two->share_of) && core_str_eq(one->text, two->text));
    require(one->where_count == two->where_count);
    for (uint32_t place = 0; place < RELDECL_WHERES; place++) {
        require(core_str_eq(one->wheres[place].field, two->wheres[place].field) && one->wheres[place].value == two->wheres[place].value);
    }
}

static void same_numbers(const reldecl_row *one, const reldecl_row *two) {
    require(one->range == two->range && one->low == two->low && one->high == two->high && one->low <= one->high);
    require(one->alarm == two->alarm && one->times == two->times && one->unit == two->unit && one->worse == two->worse);
}

static void write_into(reldecl_kit_text *into, const reldecl *decl) {
    (void)core_buf_init(&into->buf, into->room, RELDECL_BYTES + 1);
    require(reldecl_write(decl, &into->buf));
}

static void same_rows(void) {
    uint32_t anys = 0;
    require(fuzz_again.count == fuzz_decl.count);
    for (uint32_t place = 0; place < fuzz_decl.count; place++) {
        same_words(&fuzz_decl.rows[place], &fuzz_again.rows[place]);
        same_numbers(&fuzz_decl.rows[place], &fuzz_again.rows[place]);
        if (fuzz_decl.rows[place].range == RELDECL_RANGE_ANY) anys++;
    }
    require(reldecl_anys(&fuzz_decl) == anys);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reldecl_refusal why;
    if (size == 0) return 0;
    make_text(data, size);
    core_str_t text = core_buf_str(&fuzz_text.buf);
    if (!reldecl_read(text, &fuzz_decl, &why)) {
        require(why.reason != RELDECL_OK && fuzz_decl.count == 0);
        return 0;
    }
    write_into(&fuzz_first, &fuzz_decl);
    require(core_buf_len(&fuzz_first.buf) <= text.len);
    require(reldecl_read(core_buf_str(&fuzz_first.buf), &fuzz_again, &why));
    same_rows();
    write_into(&fuzz_second, &fuzz_again);
    require(core_str_eq(core_buf_str(&fuzz_first.buf), core_buf_str(&fuzz_second.buf)));
    return 0;
}
