#include <string.h>

#include "lib/fmt/jdom/jdom.h"
#include "lib/view/screenframe/src/screenframe_internal.h"

enum {
    SIGNS_DEPTH = 8,
    SIGNS_NAME_BYTES = 64,
    SIGNS_VALUES = 32768,
    SIGNS_UNITS_LEAST = 16,
    SIGNS_UNITS_MOST = 16384,
    SIGNS_WIDEST = 4,
    SIGNS_SMALLEST_LETTER = 8,
    SIGNS_STEPS_OF_A_PIXEL = 64,
    SIGNS_ROUNDING = SCREENFRAME_LETTER_UNITS / (SIGNS_SMALLEST_LETTER * SIGNS_STEPS_OF_A_PIXEL) + 1,
    SIGNS_WIDEST_LISTED = SIGNS_WIDEST * SCREENFRAME_LETTER_UNITS + SIGNS_ROUNDING,
    SIGNS_PAIR = 2,
    SIGNS_HALVES = 2
};

_Static_assert((SIGNS_WIDEST_LISTED + SCREENFRAME_LETTER_UNITS) * SCREENFRAME_LINE_WHOLE <=
                   SCREENFRAME_LINE_LEAST * SCREENFRAME_LETTER_UNITS * SCREENFRAME_LINE_USED,
               "the widest sign and its kerning fit into the shortest line");

static const json_value_t *signs_get(const json_value_t *object, const char *name) {
    return json_obj_get(object, core_str_from_cstr(name));
}

static bool signs_number(const json_value_t *value, uint64_t most, uint64_t *number) {
    return json_get_u64(value, number) && *number <= most;
}

static uint64_t signs_scaled(uint64_t width, uint64_t units) {
    return (width * SCREENFRAME_LETTER_UNITS + units - 1) / units;
}

static bool signs_widths(screenframe_signs *signs, const json_value_t *widths, uint64_t units) {
    size_t count = json_len(widths);
    if (count > SCREENFRAME_WIDTHS_MAX - signs->width_count) return false;
    for (size_t index = 0; index < count; index++) {
        uint64_t width = 0;
        if (!signs_number(json_at(widths, index), units * SIGNS_WIDEST, &width)) return false;
        signs->widths[signs->width_count] = width == 0 ? 0 : signs_scaled(width, units) + SIGNS_ROUNDING;
        signs->width_count++;
    }
    return true;
}

static uint64_t signs_free_from(const screenframe_signs *signs, const screenframe_face *face) {
    if (face->span_count == 0) return 0;
    const screenframe_span *last = &signs->spans[signs->span_count - 1];
    return last->first + last->count;
}

static bool signs_span(screenframe_signs *signs, screenframe_face *face, const json_value_t *value, uint64_t units) {
    const json_value_t *widths = signs_get(value, "advances");
    size_t count = json_len(widths);
    uint64_t first = 0;
    if (json_type(widths) != JSON_ARRAY || count == 0 || signs->span_count == SCREENFRAME_SPANS_MAX) return false;
    if (!signs_number(signs_get(value, "first"), SCREENFRAME_POINT_LAST, &first)) return false;
    if (first < signs_free_from(signs, face) || count > SCREENFRAME_POINT_LAST + 1u - first) return false;
    screenframe_span span = {.first = first, .count = count, .start = signs->width_count};
    if (!signs_widths(signs, widths, units)) return false;
    signs->spans[signs->span_count] = span;
    signs->span_count++;
    face->span_count++;
    return true;
}

static bool signs_same_face(const screenframe_face *face, core_str_t family, core_str_t weight) {
    return core_str_eq((core_str_t){.ptr = face->family, .len = face->family_bytes}, family) &&
           core_str_eq((core_str_t){.ptr = face->weight, .len = face->weight_bytes}, weight);
}

static bool signs_name(const json_value_t *value, core_str_t *name) {
    return json_get_str(value, name) && name->len > 0 && name->len <= SCREENFRAME_NAME_MAX;
}

static bool signs_named(screenframe_signs *signs, screenframe_face *face, const json_value_t *value) {
    core_str_t family = {0};
    core_str_t weight = {0};
    if (!signs_name(signs_get(value, "family"), &family) || !signs_name(signs_get(value, "weight"), &weight)) return false;
    for (uint32_t index = 0; index < signs->face_count; index++) {
        if (signs_same_face(&signs->faces[index], family, weight)) return false;
    }
    memcpy(face->family, family.ptr, family.len);
    memcpy(face->weight, weight.ptr, weight.len);
    face->family_bytes = family.len;
    face->weight_bytes = weight.len;
    face->span_start = signs->span_count;
    return true;
}

static uint64_t *signs_width(screenframe_signs *signs, const screenframe_face *face, uint64_t point) {
    for (uint32_t index = face->span_start; index < face->span_start + face->span_count; index++) {
        const screenframe_span *span = &signs->spans[index];
        if (point >= span->first && point - span->first < span->count) return &signs->widths[span->start + (point - span->first)];
    }
    return NULL;
}

static bool signs_kerning(screenframe_signs *signs, const screenframe_face *face, const json_value_t *pairs, uint64_t units) {
    if (json_type(pairs) != JSON_ARRAY) return false;
    for (size_t index = 0; index < json_len(pairs); index++) {
        const json_value_t *pair = json_at(pairs, index);
        uint64_t point = 0;
        uint64_t more = 0;
        if (json_type(pair) != JSON_ARRAY || json_len(pair) != SIGNS_PAIR) return false;
        if (!signs_number(json_at(pair, 0), SCREENFRAME_POINT_LAST, &point) || !signs_number(json_at(pair, 1), units, &more)) return false;
        uint64_t *width = signs_width(signs, face, point);
        if (width == NULL || *width > SIGNS_WIDEST_LISTED) return false;
        if (*width > 0) *width += signs_scaled(more, units);
    }
    return true;
}

static bool signs_face(screenframe_signs *signs, const json_value_t *value) {
    screenframe_face *face = &signs->faces[signs->face_count];
    const json_value_t *ranges = signs_get(value, "ranges");
    uint64_t units = 0;
    if (!signs_named(signs, face, value) || json_type(ranges) != JSON_ARRAY || json_len(ranges) == 0) return false;
    if (!signs_number(signs_get(value, "unitsPerEm"), SIGNS_UNITS_MOST, &units) || units < SIGNS_UNITS_LEAST) return false;
    for (size_t index = 0; index < json_len(ranges); index++) {
        if (!signs_span(signs, face, json_at(ranges, index), units)) return false;
    }
    signs->face_count++;
    return signs_kerning(signs, face, signs_get(value, "maxKerning"), units);
}

static bool signs_faces(screenframe_signs *signs, const json_value_t *faces) {
    size_t count = json_len(faces);
    if (json_type(faces) != JSON_ARRAY || count == 0 || count > SCREENFRAME_FACES_MAX) return false;
    for (size_t index = 0; index < count; index++) {
        if (!signs_face(signs, json_at(faces, index))) return false;
    }
    return true;
}

static bool signs_listed(screenframe_range *list, uint32_t *used, uint32_t most, const json_value_t *ranges) {
    size_t count = json_len(ranges);
    if (json_type(ranges) != JSON_ARRAY || count > most - *used) return false;
    for (size_t index = 0; index < count; index++) {
        const json_value_t *pair = json_at(ranges, index);
        screenframe_range range = {0};
        if (json_type(pair) != JSON_ARRAY || json_len(pair) != SIGNS_PAIR) return false;
        if (!signs_number(json_at(pair, 0), SCREENFRAME_POINT_LAST, &range.first)) return false;
        if (!signs_number(json_at(pair, 1), SCREENFRAME_POINT_LAST, &range.last) || range.last < range.first) return false;
        list[*used] = range;
        *used += 1;
    }
    return true;
}

static bool signs_without_drawing(screenframe_signs *signs, const json_value_t *root) {
    return signs_listed(signs->spaces, &signs->space_count, SCREENFRAME_SPACES_MAX, signs_get(root, "drawnAsSpace")) &&
           signs_listed(signs->blanks, &signs->blank_count, SCREENFRAME_BLANKS_MAX, signs_get(root, "drawnAsNothing")) &&
           signs_listed(signs->blanks, &signs->blank_count, SCREENFRAME_BLANKS_MAX, signs_get(root, "drawnOnlyAtBreaks"));
}

static bool signs_parsed(screenframe_signs *signs, core_str_t file, core_arena_t *arena) {
    static const json_limits_t limits = {
        .max_depth = SIGNS_DEPTH, .max_input = SCREENFRAME_SIGNS_BYTES_MAX, .max_string = SIGNS_NAME_BYTES, .max_elements = SIGNS_VALUES};
    const json_value_t *root = NULL;
    uint64_t version = 0;
    if (json_parse(arena, file, &limits, (json_output_t){&root, NULL}) != JSON_OK) return false;
    if (!signs_number(signs_get(root, "version"), UINT64_MAX, &version) || version != SCREENFRAME_SIGNS_VERSION) return false;
    return signs_without_drawing(signs, root) && signs_faces(signs, signs_get(root, "faces"));
}

bool screenframe_signs_read(screenframe_signs *signs, core_str_t file, core_arena_t *arena) {
    size_t mark = core_arena_mark(arena);
    memset(signs, 0, sizeof *signs);
    bool good = signs_parsed(signs, file, arena);
    if (!good) memset(signs, 0, sizeof *signs);
    return core_arena_reset_to(arena, mark) && good;
}

const screenframe_face *screenframe_face_of(const screenframe_letters *letters) {
    if (letters->signs == NULL || !letters->of_this_page || !letters->as_they_stand) return NULL;
    for (uint32_t index = 0; index < letters->signs->face_count; index++) {
        if (signs_same_face(&letters->signs->faces[index], letters->family, letters->weight)) return &letters->signs->faces[index];
    }
    return NULL;
}

bool screenframe_letters_known(const screenframe_letters *letters) {
    return screenframe_face_of(letters) != NULL;
}

static bool signs_within(const screenframe_range *list, uint32_t count, uint32_t point) {
    for (uint32_t index = 0; index < count; index++) {
        if (point >= list[index].first && point <= list[index].last) return true;
    }
    return false;
}

bool screenframe_blank(const screenframe_signs *signs, uint32_t point) {
    return signs_within(signs->blanks, signs->blank_count, point);
}

bool screenframe_like_space(const screenframe_signs *signs, uint32_t point) {
    return signs_within(signs->spaces, signs->space_count, point);
}

uint64_t screenframe_width(const screenframe_signs *signs, const screenframe_face *face, uint32_t point) {
    uint32_t low = face->span_start;
    uint32_t high = low + face->span_count;
    while (low < high) {
        uint32_t middle = low + (high - low) / SIGNS_HALVES;
        const screenframe_span *span = &signs->spans[middle];
        if (point >= span->first && point - span->first < span->count) return signs->widths[span->start + (point - span->first)];
        if (point < span->first) {
            high = middle;
        } else {
            low = middle + 1;
        }
    }
    return 0;
}
