#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/marks/marks.h"
#include "lib/view/marks/tests/marks_kit.h"

enum { FUZZ_SIDE = 64, FUZZ_BOXES = 64, FUZZ_HEAD = 2, FUZZ_BYTES = 4, FUZZ_SHIFT = 20, FUZZ_TOP = 255, FUZZ_SHOWN = 0x20, FUZZ_DELETE = 0x7F };

typedef struct fuzz_score {
    int64_t far;
    int64_t area;
} fuzz_score;

static const char fuzz_names[] = "!#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[]^_`abc";
static marks_box fuzz_boxes[FUZZ_BOXES];
static marks_parts fuzz_parts;
static marks_mark fuzz_mark;
static unsigned char fuzz_back[MARKS_LINE_MAX];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static marks_picture fuzz_draw(const uint8_t *data, size_t size) {
    marks_picture picture = {.boxes = fuzz_boxes, .width = FUZZ_SIDE, .height = FUZZ_SIDE};
    for (size_t offset = 0; offset + FUZZ_BYTES <= size && picture.count < FUZZ_BOXES; offset += FUZZ_BYTES) {
        marks_box *box = &fuzz_boxes[picture.count];
        box->part.name = (core_str_t){.ptr = &fuzz_names[picture.count], .len = 1};
        box->left = data[offset] % FUZZ_SIDE - FUZZ_SHIFT;
        box->top = data[offset + 1] % FUZZ_SIDE - FUZZ_SHIFT;
        box->width = data[offset + 2] % FUZZ_SIDE;
        box->height = data[offset + 3] % FUZZ_SIDE;
        picture.count++;
    }
    return picture;
}

static bool fuzz_has(const marks_box *box, int64_t across, int64_t down) {
    if (across < box->left || across >= (int64_t)box->left + box->width) return false;
    return down >= box->top && down < (int64_t)box->top + box->height;
}

static fuzz_score fuzz_walk(const marks_box *box, int64_t across, int64_t down) {
    fuzz_score score = {.far = INT64_MAX, .area = 0};
    for (int64_t row = -FUZZ_SHIFT; row < FUZZ_SIDE * 2; row++) {
        for (int64_t column = -FUZZ_SHIFT; column < FUZZ_SIDE * 2; column++) {
            if (!fuzz_has(box, column, row)) continue;
            int64_t far = (column - across) * (column - across) + (row - down) * (row - down);
            score.far = far < score.far ? far : score.far;
            score.area++;
        }
    }
    return score;
}

static uint32_t fuzz_nearest(const marks_picture *picture, int64_t across, int64_t down) {
    fuzz_score best = {.far = INT64_MAX, .area = 0};
    uint32_t winner = picture->count;
    for (uint32_t index = 0; index < picture->count; index++) {
        fuzz_score score = fuzz_walk(&picture->boxes[index], across, down);
        if (score.area == 0 || score.far > best.far) continue;
        if (score.far == best.far && score.area > best.area) continue;
        best = score;
        winner = index;
    }
    fuzz_require(winner == picture->count || fuzz_parts.beside == (best.far != 0));
    return winner;
}

static bool fuzz_can_hold(const marks_picture *picture, uint32_t outer, uint32_t inner) {
    const marks_box *held = &picture->boxes[inner];
    const marks_box *box = &picture->boxes[outer];
    int64_t right = (int64_t)held->left + held->width - 1;
    int64_t bottom = (int64_t)held->top + held->height - 1;
    if (outer == inner || !fuzz_has(box, held->left, held->top) || !fuzz_has(box, right, bottom)) return false;
    return box->width != held->width || box->height != held->height || outer < inner;
}

static uint32_t fuzz_index(uint32_t row) {
    ptrdiff_t index = fuzz_parts.rows[row].name.ptr - fuzz_names;
    fuzz_require(index >= 0 && index < FUZZ_BOXES);
    return (uint32_t)index;
}

static void fuzz_check_step(const marks_picture *picture, uint32_t row) {
    uint32_t inner = fuzz_index(row);
    bool last = row + 1 == fuzz_parts.count;
    uint32_t taken = last ? inner : fuzz_index(row + 1);
    uint32_t area = picture->boxes[taken].width * picture->boxes[taken].height;
    fuzz_require(last || fuzz_can_hold(picture, taken, inner));
    for (uint32_t index = 0; index < picture->count; index++) {
        if (!fuzz_can_hold(picture, index, inner)) continue;
        uint32_t other = picture->boxes[index].width * picture->boxes[index].height;
        fuzz_require(!last && (other > area || (other == area && index <= taken)));
    }
}

static void fuzz_find(const uint8_t *data, size_t size) {
    const marks_place place = {.across = data[0] * MARKS_WHOLE / FUZZ_TOP, .down = data[1] * MARKS_WHOLE / FUZZ_TOP};
    marks_picture picture = fuzz_draw(data + FUZZ_HEAD, size - FUZZ_HEAD);
    int64_t across = place.across == MARKS_WHOLE ? FUZZ_SIDE - 1 : place.across * FUZZ_SIDE / MARKS_WHOLE;
    int64_t down = place.down == MARKS_WHOLE ? FUZZ_SIDE - 1 : place.down * FUZZ_SIDE / MARKS_WHOLE;
    bool found = marks_find(&picture, &place, &fuzz_parts);
    uint32_t nearest = fuzz_nearest(&picture, across, down);
    fuzz_require(found == (nearest != picture.count) && found == (fuzz_parts.count != 0));
    fuzz_require(fuzz_parts.count <= MARKS_PARTS_MAX);
    if (!found) return;
    fuzz_require(fuzz_index(0) == nearest);
    for (uint32_t row = 0; row < fuzz_parts.count; row++) {
        if (row + 1 < MARKS_PARTS_MAX) fuzz_check_step(&picture, row);
        for (uint32_t before = 0; before < row; before++) fuzz_require(fuzz_index(before) != fuzz_index(row));
    }
}

static unsigned char fuzz_digit(char digit) {
    static const char digits[] = "0123456789abcdef";
    const char *found = strchr(digits, digit);
    fuzz_require(digit != '\0' && found != NULL);
    return (unsigned char)(found - digits);
}

static size_t fuzz_sign(const char *line, unsigned char *sign) {
    static const char letters[] = "\"\\nrt";
    static const char signs[] = "\"\\\n\r\t";
    *sign = (unsigned char)line[0];
    fuzz_require(line[0] != '"' && line[0] != '\0');
    if (line[0] != '\\') return 1;
    if (line[1] == 'u') {
        fuzz_require(line[2] == '0' && line[3] == '0');
        *sign = (unsigned char)(fuzz_digit(line[4]) * 16 + fuzz_digit(line[5]));
        return 6;
    }
    const char *letter = strchr(letters, line[1]);
    fuzz_require(line[1] != '\0' && letter != NULL);
    *sign = (unsigned char)signs[letter - letters];
    return 2;
}

static const char *fuzz_check_back(const char *line, core_str_t words, size_t limit) {
    size_t most = words.len < limit ? words.len : limit;
    size_t count = 0;
    bool plain = true;
    for (size_t index = 0; index < words.len; index++) plain = plain && (unsigned char)words.ptr[index] < UTF8_ONE_BYTE_LIMIT;
    while (line[0] != '"') {
        fuzz_require(count < sizeof fuzz_back);
        line += fuzz_sign(line, &fuzz_back[count]);
        count++;
    }
    if (plain) fuzz_require(count == (words.len > most ? most + 3 : most) && memcmp(fuzz_back, words.ptr, most) == 0);
    return line + 1;
}

static const char *fuzz_skip(const char *line, const char *wanted) {
    size_t length = strlen(wanted);
    fuzz_require(strncmp(line, wanted, length) == 0);
    return line + length;
}

static void fuzz_text(core_str_t words) {
    fuzz_mark.number = 1;
    fuzz_mark.width = 1;
    fuzz_mark.screen = core_str_from_cstr("page");
    fuzz_mark.parts.rows[0] = (marks_part){.name = core_str_from_cstr("part"), .label = words};
    fuzz_mark.parts.count = 1;
    fuzz_mark.text = words;
    const char *line = marks_kit_line(&fuzz_mark);
    size_t length = strlen(line);
    fuzz_require(length <= MARKS_LINE_MAX);
    for (size_t place = 0; place < length;) {
        size_t step = json_utf8_seq_len((const unsigned char *)line + place, length - place);
        fuzz_require(step != 0 && (unsigned char)line[place] >= FUZZ_SHOWN && line[place] != FUZZ_DELETE);
        place += step;
    }
    line = fuzz_check_back(fuzz_skip(line, "1. page / part (\""), words, MARKS_LABEL_MAX);
    line = fuzz_check_back(fuzz_skip(line, "), 1 px wide, 0 across 0 down: the person wrote \""), words, MARKS_TEXT_MAX);
    fuzz_require(line[0] == '\0');
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < FUZZ_HEAD) return 0;
    fuzz_find(data, size);
    fuzz_text((core_str_t){.ptr = (const char *)data, .len = size});
    return 0;
}
