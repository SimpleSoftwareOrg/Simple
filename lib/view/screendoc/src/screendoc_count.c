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

static void count_bound(screendoc_size *size, screendoc_bound bound) {
    size->bytes += bound.bytes;
    size->copied += bound.copied;
    size->letters += bound.bytes + bound.breaks * size->width;
}

static void count_value(screendoc_size *size, const json_value_t *row, core_str_t path) {
    core_str_t value = screendoc_value_words(row, path);
    count_words(size, value);
    if (json_type(json_obj_get(row, path)) != JSON_STRING) size->copied += value.len;
}

static void count_template(const screendoc *doc, screendoc_size *size, core_str_t left, const json_value_t *row) {
    screendoc_piece piece;
    size_t pieces = 0;
    size_t beside = 0;
    while (screendoc_piece_next(&left, &piece)) {
        count_words(size, piece.words);
        beside += piece.words.len;
        if (!piece.bound) continue;
        pieces++;
        if (screendoc_value_words(row, piece.path).ptr != NULL) count_value(size, row, piece.path);
        else count_bound(size, screendoc_inline_bound(doc, piece.path, row));
    }
    if (pieces != 1 || beside > 0) size->copied = size->bytes;
}

screendoc_size screendoc_words_size(const screendoc *doc, const json_value_t *words, const screendoc_stop *stop) {
    screendoc_size size = {.width = stop->width};
    core_str_t left = screendoc_pattern(words);
    core_str_t path = screendoc_text(screendoc_get(words, "@path"));
    count_words(&size, screendoc_text(words));
    if (path.ptr != NULL) count_value(&size, stop->row, path);
    if (left.ptr != NULL) count_template(doc, &size, left, stop->row);
    if (left.ptr == NULL && screendoc_get(words, "@call") != NULL) count_bound(&size, screendoc_call_bound(doc, words, stop->row));
    if (size.bytes > 0) count_line_end(&size);
    return size;
}

static size_t count_store(const screendoc *doc, const screendoc_stop *stop) {
    const json_value_t *spoken = screendoc_get(stop->part, "@accessibility");
    size_t bytes = 0;
    for (uint32_t index = 0; index < sizeof count_drawn / sizeof *count_drawn; index++) {
        bytes += screendoc_words_size(doc, screendoc_get(stop->part, count_drawn[index]), stop).bytes;
    }
    bytes *= stop->button ? COUNT_BUTTON : COUNT_PLAIN;
    bytes += screendoc_words_size(doc, screendoc_get(stop->part, "description"), stop).bytes;
    bytes += screendoc_words_size(doc, screendoc_get(spoken, "label"), stop).bytes;
    return bytes + screendoc_words_size(doc, screendoc_get(spoken, "description"), stop).bytes;
}

static size_t count_height(const screendoc *doc, const screendoc_stop *stop) {
    size_t lines = 0;
    if (screendoc_is(stop->part, "Image")) return COUNT_PICTURE_LINES;
    for (uint32_t index = 0; index < sizeof count_drawn / sizeof *count_drawn; index++) {
        lines += screendoc_words_size(doc, screendoc_get(stop->part, count_drawn[index]), stop).lines;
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
    for (const screendoc_stop *stop = screendoc_walk_next(doc); stop != NULL; stop = screendoc_walk_next(doc)) bytes += count_store(doc, stop);
    return bytes;
}

static size_t count_spoken(const screendoc *doc, const screendoc_stop *stop) {
    const json_value_t *spoken = screendoc_get(stop->part, "@accessibility");
    size_t bytes = screendoc_words_size(doc, screendoc_get(stop->part, "description"), stop).bytes;
    bytes += screendoc_words_size(doc, screendoc_get(spoken, "label"), stop).bytes;
    return bytes + screendoc_words_size(doc, screendoc_get(spoken, "description"), stop).bytes;
}

static size_t count_computed(const screendoc *doc, const screendoc_stop *stop) {
    size_t bytes = 0;
    for (uint32_t index = 0; index < sizeof count_drawn / sizeof *count_drawn; index++) {
        bytes += screendoc_words_size(doc, screendoc_get(stop->part, count_drawn[index]), stop).copied;
    }
    return bytes;
}

size_t screendoc_spoken(screendoc *doc, const screendoc_feed *feed) {
    size_t bytes = 0;
    screendoc_walk_begin(doc, feed);
    for (const screendoc_stop *stop = screendoc_walk_next(doc); stop != NULL; stop = screendoc_walk_next(doc)) bytes += count_spoken(doc, stop);
    return bytes;
}

size_t screendoc_computed(screendoc *doc, const screendoc_feed *feed) {
    size_t bytes = 0;
    screendoc_walk_begin(doc, feed);
    for (const screendoc_stop *stop = screendoc_walk_next(doc); stop != NULL; stop = screendoc_walk_next(doc)) bytes += count_computed(doc, stop);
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
            before += count_height(doc, stop);
        }
    }
}
