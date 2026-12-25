#include <stdlib.h>
#include <string.h>

#include "lib/fmt/designform/tests/designform_kit.h"

enum { FUZZ_EDITS = 24, FUZZ_EDIT_BYTES = 4, FUZZ_STARTS = DESIGNFORM_KINDS + 1 };

static designform fuzz_form;
static designform fuzz_again;
static kit_text fuzz_text;
static kit_text fuzz_first;
static kit_text fuzz_second;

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
    static const char *const pieces[] = {"\n", " ", "none", "record", "yes", "no ", "not checked ", "R2", "X2", "=", ":", ", ", "..", "/", ".", "",
                                         "rule R3 a\n", "example X3 for R1\nwhen a b=1\nnever c\n", "then a b=1\n", "limit 5\n", "folder a\n",
                                         "a", "0", "\xC3\xA9"};
    core_str_t piece = core_str_from_cstr(pieces[bytes[2] % (sizeof pieces / sizeof pieces[0])]);
    size_t used = core_buf_len(&fuzz_text.buf);
    size_t place = used == 0 ? 0 : (bytes[0] * 256u + bytes[1]) % used;
    if ((bytes[3] & 1u) != 0u) {
        while (place > 0 && fuzz_text.room[place - 1u] != '\n') place--;
    }
    splice(place, bytes[3] / 8u, piece);
}

static void make_text(const uint8_t *data, size_t size) {
    (void)core_buf_init(&fuzz_text.buf, fuzz_text.room, sizeof fuzz_text.room);
    uint32_t start = data[0] % FUZZ_STARTS;
    if (start == DESIGNFORM_NO_KIND) {
        core_buf_put(&fuzz_text.buf, data + 1, size - 1u);
        return;
    }
    core_buf_put_str(&fuzz_text.buf, start == DESIGNFORM_KINDS ? designform_folders_example() : kit_example((designform_kind)start));
    for (size_t place = 1; place + FUZZ_EDIT_BYTES <= size && place < FUZZ_EDITS * FUZZ_EDIT_BYTES; place += FUZZ_EDIT_BYTES) edit(data + place);
}

static void write_into(kit_text *into, const designform *form) {
    (void)core_buf_init(&into->buf, into->room, sizeof into->room);
    require(designform_write(form, &into->buf));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    designform_refusal why;
    if (size == 0) return 0;
    make_text(data, size);
    core_str_t text = {fuzz_text.room, core_buf_len(&fuzz_text.buf)};
    if (!designform_read(text, &fuzz_form, &why)) {
        require(why.reason != DESIGNFORM_OK && fuzz_form.count == 0);
        return 0;
    }
    write_into(&fuzz_first, &fuzz_form);
    require(core_buf_len(&fuzz_first.buf) == text.len);
    require(designform_read(core_buf_str(&fuzz_first.buf), &fuzz_again, &why));
    require(fuzz_again.kind == fuzz_form.kind && fuzz_again.count == fuzz_form.count);
    require((designform_rule_without_example(&fuzz_again, NULL) == NULL) == (designform_rule_without_example(&fuzz_form, NULL) == NULL));
    write_into(&fuzz_second, &fuzz_again);
    require(core_str_eq(core_buf_str(&fuzz_first.buf), core_buf_str(&fuzz_second.buf)));
    return 0;
}
