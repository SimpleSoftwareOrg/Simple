#include "lib/fmt/gitrows/tests/gitrows_kit.h"

#include <stdlib.h>
#include <string.h>

#include "lib/fmt/gitrows/long_contents.h"
#include "lib/fmt/gitrows/long_listing.h"
#include "lib/fmt/gitrows/short_contents.h"
#include "lib/fmt/gitrows/short_listing.h"

enum { ROW_ROOM = 6000, SPOILED = 0x5A };

static char g_row_text[ROW_ROOM];
static char g_piece[GITROWS_KIT_PIECE];
static char g_spelled[GITROWS_KIT_PIECE + 1];
static char g_texts[2][GITROWS_KIT_TEXT];
static gitrows_listing g_listing;
static gitrows_contents g_contents;

core_str_t gitrows_kit_short_listing(void) {
    return (core_str_t){(const char *)gitrows_short_listing, gitrows_short_listing_len};
}

core_str_t gitrows_kit_short_contents(void) {
    return (core_str_t){(const char *)gitrows_short_contents, gitrows_short_contents_len};
}

core_str_t gitrows_kit_long_listing(void) {
    return (core_str_t){(const char *)gitrows_long_listing, gitrows_long_listing_len};
}

core_str_t gitrows_kit_long_contents(void) {
    return (core_str_t){(const char *)gitrows_long_contents, gitrows_long_contents_len};
}

void gitrows_kit_require(bool holds) {
    if (!holds) abort();
}

static void put_word(core_buf_t *into, const char *word, const char *usual, char stop) {
    core_buf_put_str(into, core_str_from_cstr(word == NULL ? usual : word));
    core_buf_put_char(into, stop);
}

core_str_t gitrows_kit_row(const gitrows_kit_words *words) {
    core_buf_t into;
    gitrows_kit_require(core_buf_init(&into, g_row_text, sizeof g_row_text));
    put_word(&into, words->mode, "100644", ' ');
    put_word(&into, words->type, "blob", ' ');
    put_word(&into, words->object, GITROWS_KIT_OBJECT, ' ');
    put_word(&into, words->size, "      5", '\t');
    put_word(&into, words->path, "p", '\0');
    gitrows_kit_require(!core_buf_overflow(&into));
    return core_buf_str(&into);
}

static core_str_t next_piece(core_str_t *text, size_t length) {
    memset(g_piece, SPOILED, sizeof g_piece);
    if (length > text->len) length = text->len;
    gitrows_kit_require(length <= sizeof g_piece);
    if (length != 0) memcpy(g_piece, text->ptr, length);
    text->ptr = length == 0 ? text->ptr : text->ptr + length;
    text->len -= length;
    return (core_str_t){g_piece, length};
}

static void spoil_before(const core_str_t *rest) {
    memset(g_piece, SPOILED, (size_t)(rest->ptr - g_piece));
}

static void put_number(core_buf_t *into, uint64_t number) {
    core_buf_put_u64(into, number);
    core_buf_put_char(into, ' ');
}

static void put_row(core_buf_t *into, gitrows_answer answer, const gitrows_row *row) {
    put_number(into, answer);
    put_number(into, row->number);
    put_number(into, row->mode);
    put_number(into, row->size);
    core_buf_put_str(into, row->object);
    core_buf_put_char(into, ' ');
    put_number(into, row->path.len);
    core_buf_put_str(into, row->path);
    core_buf_put_char(into, '\n');
}

static void put_piece(core_buf_t *into, gitrows_answer answer, const gitrows_piece *piece) {
    if (answer == GITROWS_BYTES) {
        core_buf_put_str(into, piece->bytes);
        return;
    }
    put_number(into, answer);
    put_number(into, piece->number);
    put_number(into, piece->type);
    put_number(into, piece->size);
    core_buf_put_str(into, piece->object);
    core_buf_put_char(into, '\n');
}

bool gitrows_kit_read_listing(core_str_t text, size_t first, size_t step, core_buf_t *into) {
    core_str_t rest = next_piece(&text, first);
    gitrows_answer answer = GITROWS_MORE;
    memset(&g_listing, 0, sizeof g_listing);
    while (answer < GITROWS_BAD_ROW) {
        gitrows_row row;
        answer = gitrows_listing_next(&g_listing, &rest, &row);
        if (answer != GITROWS_MORE) {
            spoil_before(&rest);
            put_row(into, answer, &row);
            continue;
        }
        if (text.len == 0) break;
        rest = next_piece(&text, step);
    }
    return gitrows_listing_over(&g_listing);
}

bool gitrows_kit_read_contents(core_str_t text, size_t first, size_t step, core_buf_t *into) {
    core_str_t rest = next_piece(&text, first);
    gitrows_answer answer = GITROWS_MORE;
    memset(&g_contents, 0, sizeof g_contents);
    while (answer < GITROWS_BAD_ROW) {
        gitrows_piece piece;
        answer = gitrows_contents_next(&g_contents, &rest, &piece);
        if (answer != GITROWS_MORE) {
            if (answer != GITROWS_BYTES) spoil_before(&rest);
            put_piece(into, answer, &piece);
            continue;
        }
        if (text.len == 0) break;
        rest = next_piece(&text, step);
    }
    return gitrows_contents_over(&g_contents);
}

bool gitrows_kit_same(gitrows_kit_reader *reader, core_str_t text, size_t first, size_t step) {
    core_buf_t whole;
    core_buf_t cut;
    bool whole_over;
    bool cut_over;
    gitrows_kit_require(core_buf_init(&whole, g_texts[0], sizeof g_texts[0]));
    gitrows_kit_require(core_buf_init(&cut, g_texts[1], sizeof g_texts[1]));
    whole_over = reader(text, GITROWS_KIT_PIECE, GITROWS_KIT_PIECE, &whole);
    cut_over = reader(text, first, step, &cut);
    gitrows_kit_require(!core_buf_overflow(&whole) && !core_buf_overflow(&cut));
    return whole_over == cut_over && core_str_eq(core_buf_str(&whole), core_buf_str(&cut));
}

core_str_t gitrows_kit_spell(const gitrows_kit_parts *from, const uint8_t *data, size_t size) {
    core_buf_t into;
    gitrows_kit_require(core_buf_init(&into, g_spelled, sizeof g_spelled));
    for (size_t place = 0; place < size && !core_buf_overflow(&into); place++) {
        core_buf_put_str(&into, from->parts[data[place] % from->count]);
    }
    return core_buf_str(&into);
}
