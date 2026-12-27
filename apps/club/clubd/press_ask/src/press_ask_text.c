#include "apps/club/clubd/press_ask/src/press_ask_internal.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/jw/jw.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"

typedef struct press_ask_cleaner {
    core_str_t source;
    char *dest;
    size_t capacity;
    size_t used;
    bool keep_lines;
    uint8_t reserved[7];
} press_ask_cleaner;

static void press_ask_put_byte(unsigned char byte, press_ask_cleaner *cleaner) {
    bool plain = byte >= 0x20u && byte != 0x7fu;
    unsigned char out = plain || (cleaner->keep_lines && byte == '\n') ? byte : (unsigned char)' ';
    memcpy(cleaner->dest + cleaner->used, &out, 1u);
    cleaner->used += 1u;
}

static void press_ask_copy_sign(press_ask_cleaner *cleaner, size_t place, size_t step) {
    const unsigned char *bytes = (const unsigned char *)cleaner->source.ptr;
    if (step == 1u) {
        press_ask_put_byte(bytes[place], cleaner);
        return;
    }
    if (json_utf8_hidden(bytes + place, step) && !json_utf8_in_emoji(bytes, cleaner->source.len, place)) {
        press_ask_put_byte((unsigned char)' ', cleaner);
        return;
    }
    memcpy(cleaner->dest + cleaner->used, bytes + place, step);
    cleaner->used += step;
}

core_str_t press_ask_clean_text(core_str_t source, char *dest, size_t capacity, bool keep_lines) {
    press_ask_cleaner cleaner = {.source = source, .dest = dest, .capacity = capacity, .keep_lines = keep_lines};
    const unsigned char *bytes = (const unsigned char *)source.ptr;
    size_t place = 0;
    while (bytes != NULL && place < source.len && cleaner.used < cleaner.capacity) {
        size_t step = json_utf8_seq_len(bytes + place, source.len - place);
        if (step == 0) {
            press_ask_put_byte((unsigned char)' ', &cleaner);
            place++;
            continue;
        }
        if (cleaner.used + step > cleaner.capacity) break;
        press_ask_copy_sign(&cleaner, place, step);
        place += step;
    }
    return (core_str_t){.ptr = dest, .len = cleaner.used};
}

void press_ask_add(press_ask_out *out, core_str_t piece) {
    if (piece.len > out->capacity - out->used) {
        out->lost = true;
        return;
    }
    out->used += press_ask_clean_text(piece, out->room + out->used, out->capacity - out->used, false).len;
}

void press_ask_add_words(press_ask_out *out, const char *words) {
    press_ask_add(out, core_str_from_cstr(words));
}

void press_ask_add_mark(press_ask_out *out, const uint8_t mark[PRESS_ASK_MARK_BYTES]) {
    static const char digits[] = "0123456789ABCDEF";
    char signs[PRESS_ASK_MARK_BYTES * 2];
    for (size_t index = 0; index < PRESS_ASK_MARK_BYTES; index++) {
        signs[index * 2u] = digits[mark[index] >> 4u];
        signs[index * 2u + 1u] = digits[mark[index] & 0x0Fu];
    }
    press_ask_add_words(out, " (mark ");
    press_ask_add(out, (core_str_t){.ptr = signs, .len = sizeof signs});
    press_ask_add_words(out, ")");
}

void press_ask_end_line(press_ask_out *out) {
    json_w_string(out->writer, (core_str_t){.ptr = out->room, .len = out->used});
    out->used = 0;
}

void press_ask_line(press_ask_out *out, const char *says, core_str_t value) {
    press_ask_add_words(out, says);
    press_ask_add(out, value);
    press_ask_end_line(out);
}

static void press_ask_put_post_text(press_ask_out *out, core_str_t text) {
    if (text.len == 0u) return;
    json_w_string(out->writer, press_ask_clean_text(text, out->room, out->capacity, true));
}

static void press_ask_put_field(json_writer_t *writer, const char *name, core_str_t value) {
    json_w_key(writer, core_str_from_cstr(name));
    json_w_string(writer, value);
}

static bool press_ask_put_lines(json_writer_t *writer, const press_ask_card *card) {
    press_ask_sheet *sheet = card->sheet;
    press_ask_out out = {.writer = writer, .room = sheet->line, .capacity = sizeof sheet->line};
    json_w_key(writer, core_str_from_cstr("lines"));
    json_w_begin_array(writer);
    press_ask_rows_first(&out, sheet->rows);
    press_ask_place(&out, card->facts, sheet);
    press_ask_put_post_text(&out, sheet->text);
    press_ask_rows(&out, sheet->rows);
    json_w_end_array(writer);
    return !out.lost;
}

static void press_ask_put_buttons(json_writer_t *writer) {
    press_ask_put_field(writer, "yes", core_str_from_cstr("Approve"));
    press_ask_put_field(writer, "no", core_str_from_cstr("Not now"));
    json_w_key(writer, core_str_from_cstr("wait_ms"));
    json_w_u64(writer, SCREENASKS_WAIT_MS);
}

bool press_ask_write_ask(press_ask_ready *ready, const press_ask_card *card) {
    core_buf_t buffer;
    json_writer_t writer;
    bool is_whole;
    if (ready == NULL || card == NULL || !core_buf_init(&buffer, ready->bytes, sizeof ready->bytes)) return false;
    if (!json_w_init(&writer, &buffer)) return false;
    json_w_begin_object(&writer);
    press_ask_put_field(&writer, "outcome", core_str_from_cstr("ask"));
    press_ask_put_field(&writer, "number", card->number);
    press_ask_put_field(&writer, "title", core_str_from_cstr("Approve this post?"));
    is_whole = press_ask_put_lines(&writer, card);
    press_ask_put_buttons(&writer);
    json_w_end_object(&writer);
    if (!is_whole || !json_w_done(&writer) || core_buf_len(&buffer) > UINT32_MAX) return false;
    ready->len = core_buf_len(&buffer) & UINT32_MAX;
    return true;
}

bool press_ask_make_args(const uint8_t post_id[EDITORIAL_ID_BYTES], const uint8_t shown[EDITORIAL_HASH_BYTES],
                         screenasks_question *question) {
    core_buf_t buffer;
    char args_buf[SCREENASKS_ARGUMENT_MAX + 1];
    char post_hex[EDITORIAL_ID_BYTES * 2];
    char hash_hex[EDITORIAL_HASH_BYTES * 2];
    size_t used;
    if (!core_buf_init(&buffer, args_buf, sizeof args_buf)) return false;
    posting_fields_format_hex(post_id, EDITORIAL_ID_BYTES, post_hex);
    posting_fields_format_hex(shown, EDITORIAL_HASH_BYTES, hash_hex);
    core_buf_put_str(&buffer, core_str_from_cstr("{\"post_id\":\""));
    core_buf_put_str(&buffer, (core_str_t){post_hex, sizeof post_hex});
    core_buf_put_str(&buffer, core_str_from_cstr("\",\"content_hash\":\""));
    core_buf_put_str(&buffer, (core_str_t){hash_hex, sizeof hash_hex});
    core_buf_put_str(&buffer, core_str_from_cstr("\"}"));
    used = core_buf_len(&buffer);
    if (core_buf_overflow(&buffer) || used != SCREENASKS_ARGUMENT_MAX) return false;
    memcpy(question->arguments, args_buf, used);
    question->argument_bytes = used & UINT8_MAX;
    return true;
}
