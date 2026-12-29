#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/screendoc/src/screendoc_internal.h"

enum { COUNT_PICTURE_LINES = 8, COUNT_PLAIN = 2, COUNT_BUTTON = 3 };

static const char *const count_drawn[] = {"text", "title", "label"};

static void count_line_end(screendoc_size *size) {
    size->lines += size->letters == 0 ? 1 : (size->letters + size->width - 1) / size->width;
    size->letters = 0;
}

static void count_words(screendoc_size *size, core_str_t words) {
    size->bytes += words.len;
    for (size_t index = 0; index < words.len; index++) {
        unsigned char byte = (unsigned char)words.ptr[index];
        if (byte == '\n') {
            count_line_end(size);
        } else if ((byte & ~(unsigned)UTF8_CONTINUATION_MASK) != UTF8_CONTINUATION) {
            size->letters++;
        }
    }
}

static void count_plain(screendoc_size *size, size_t letters) {
    size->bytes += letters;
    size->letters += letters;
}

core_str_t screendoc_value_words(const json_value_t *row, core_str_t path) {
    const json_value_t *value = json_obj_get(row, path);
    core_str_t words = {0};
    bool state = false;
    if (json_get_bool(value, &state)) return core_str_from_cstr(state ? "true" : "false");
    return json_get_str(value, &words) || json_number_text(value, &words) ? words : (core_str_t){0};
}

screendoc_size screendoc_words_size(const json_value_t *words, const json_value_t *row, size_t width) {
    screendoc_size size = {.width = width};
    screendoc_piece piece;
    core_str_t left = screendoc_pattern(words);
    count_words(&size, screendoc_text(words));
    count_words(&size, screendoc_value_words(row, screendoc_text(screendoc_get(words, "@path"))));
    while (screendoc_piece_next(&left, &piece)) {
        count_words(&size, piece.words);
        core_str_t value = screendoc_value_words(row, piece.path);
        if (piece.bound && value.ptr != NULL) count_words(&size, value);
        if (piece.bound && value.ptr == NULL) count_plain(&size, screendoc_piece_letters(piece.path));
    }
    if (left.ptr == NULL && screendoc_get(words, "@call") != NULL) count_plain(&size, screendoc_call_letters(words, row));
    if (size.bytes > 0) count_line_end(&size);
    return size;
}

static size_t count_store(const screendoc_stop *stop) {
    const json_value_t *spoken = screendoc_get(stop->part, "@accessibility");
    size_t bytes = 0;
    for (uint32_t index = 0; index < sizeof count_drawn / sizeof *count_drawn; index++) {
        bytes += screendoc_words_size(screendoc_get(stop->part, count_drawn[index]), stop->row, stop->width).bytes;
    }
    bytes *= stop->button ? COUNT_BUTTON : COUNT_PLAIN;
    bytes += screendoc_words_size(screendoc_get(stop->part, "description"), stop->row, stop->width).bytes;
    bytes += screendoc_words_size(screendoc_get(spoken, "label"), stop->row, stop->width).bytes;
    return bytes + screendoc_words_size(screendoc_get(spoken, "description"), stop->row, stop->width).bytes;
}

static size_t count_height(const screendoc_stop *stop) {
    size_t lines = 0;
    if (screendoc_is(stop->part, "Image")) return COUNT_PICTURE_LINES;
    for (uint32_t index = 0; index < sizeof count_drawn / sizeof *count_drawn; index++) {
        lines += screendoc_words_size(screendoc_get(stop->part, count_drawn[index]), stop->row, stop->width).lines;
    }
    return lines > 0 ? lines : 1;
}

static bool count_tells(const screendoc *doc, const screendoc_stop *stop, core_str_t read) {
    if (stop->hidden || stop->source == SCREENDOC_NO_SOURCE || !screendoc_is(stop->part, "Text")) return false;
    const screendoc_read *source = doc->sources[stop->source].read;
    if (source == NULL || source->says == NULL || !core_str_eq(read, core_str_from_cstr(source->name))) return false;
    core_str_t path = screendoc_text(screendoc_get(screendoc_get(stop->part, "text"), "@path"));
    return screendoc_get(stop->part, "@accessibility") == NULL && core_str_eq(path, core_str_from_cstr(source->says));
}

size_t screendoc_drawn(screendoc *doc, const screendoc_feed *feed) {
    size_t count = 0;
    screendoc_walk_begin(doc, feed);
    for (const screendoc_stop *stop = screendoc_walk_next(doc); stop != NULL; stop = screendoc_walk_next(doc)) count++;
    return count;
}

size_t screendoc_stored(screendoc *doc, const screendoc_feed *feed) {
    size_t bytes = 0;
    screendoc_walk_begin(doc, feed);
    for (const screendoc_stop *stop = screendoc_walk_next(doc); stop != NULL; stop = screendoc_walk_next(doc)) bytes += count_store(stop);
    return bytes;
}

static size_t count_computed(const screendoc_stop *stop) {
    const json_value_t *spoken = screendoc_get(stop->part, "@accessibility");
    size_t bytes = screendoc_words_size(screendoc_get(stop->part, "description"), stop->row, stop->width).bytes;
    bytes += screendoc_words_size(screendoc_get(spoken, "label"), stop->row, stop->width).bytes;
    bytes += screendoc_words_size(screendoc_get(spoken, "description"), stop->row, stop->width).bytes;
    for (uint32_t index = 0; index < sizeof count_drawn / sizeof *count_drawn; index++) {
        const json_value_t *words = screendoc_get(stop->part, count_drawn[index]);
        if (screendoc_get(words, "@call") != NULL) bytes += screendoc_words_size(words, stop->row, stop->width).bytes;
    }
    return bytes;
}

size_t screendoc_computed(screendoc *doc, const screendoc_feed *feed) {
    size_t bytes = 0;
    screendoc_walk_begin(doc, feed);
    for (const screendoc_stop *stop = screendoc_walk_next(doc); stop != NULL; stop = screendoc_walk_next(doc)) bytes += count_computed(stop);
    return bytes;
}

void screendoc_found(screendoc *doc, const screendoc_feed *feed, core_str_t read, uint64_t found[SCREENDOC_SOURCES_MAX]) {
    size_t before = 0;
    screendoc_walk_begin(doc, feed);
    for (uint32_t index = 0; index < SCREENDOC_SOURCES_MAX; index++) found[index] = 0;
    for (const screendoc_stop *stop = screendoc_walk_next(doc); stop != NULL; stop = screendoc_walk_next(doc)) {
        if (before <= SCREENDOC_LINES_BEFORE_MAX && stop->row_index < SCREENDOC_ROWS_MAX && count_tells(doc, stop, read)) {
            found[stop->source] |= UINT64_C(1) << stop->row_index;
            before = 0;
        } else {
            before += count_height(stop);
        }
    }
}
