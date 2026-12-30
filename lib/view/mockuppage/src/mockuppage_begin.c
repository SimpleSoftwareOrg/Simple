#include <string.h>

#include "lib/view/mockuppage/src/mockuppage_internal.h"

enum { SECOND_VARIANT = 2, SPLIT_WINDOW_PARTS = 2 };

_Static_assert((size_t)MOCKUP_NAME_MAX <= (size_t)MARKS_NAME_MAX, "the name of a part fits a mark");

bool mockuppage_fits(const mockup_set *set, uint32_t first, uint32_t second) {
    if (first == 0 || second == 0 || first > set->variant_count || second > set->variant_count || first == second) return false;
    for (uint32_t screen = 0; screen < set->screen_count; screen++) {
        if (set->parts[first - 1][screen] + set->parts[second - 1][screen] > MOCKUPPAGE_PAIR_PARTS) return false;
        if (set->bytes[first - 1][screen] + set->bytes[second - 1][screen] > MOCKUPPAGE_PAIR_BYTES) return false;
    }
    return true;
}

uint32_t mockuppage_partner(const mockup_set *set, uint32_t variant) {
    return variant % set->variant_count + 1;
}

bool mockuppage_has_pair(const mockuppage_state *state, const mockup_set *set, uint32_t variant) {
    if (state->phone || state->agreed != 0 || variant == 0 || variant > set->variant_count) return false;
    if (variant == set->variant_count && variant == SECOND_VARIANT) return false;
    return mockuppage_fits(set, variant, mockuppage_partner(set, variant));
}

uint32_t mockuppage_seen_width(const mockuppage_state *state) {
    uint32_t half = state->window > 1 ? state->window / SPLIT_WINDOW_PARTS : 1;
    if (state->width != 0) return state->width;
    return state->second != 0 ? half : state->window;
}

bool mockuppage_shows(const mockuppage_state *state, uint32_t variant) {
    return variant != 0 && (variant == state->variant || variant == state->second);
}

bool mockuppage_is_text(core_str_t text) {
    return core_str_trim(text).len > 0 && text.len <= MOCKUPPAGE_TEXT_MAX && memchr(text.ptr, 0, text.len) == NULL;
}

bool mockuppage_set_spot(mockuppage_spot *spot, core_str_t part) {
    if (part.len > MOCKUP_NAME_MAX || (part.len > 0 && memchr(part.ptr, 0, part.len) != NULL)) return false;
    memset(spot->part, 0, sizeof spot->part);
    if (part.len > 0) memcpy(spot->part, part.ptr, part.len);
    return true;
}

static bool begin_agreed(const mockuppage_opening *opening) {
    uint8_t digest[MOCKUPPAGE_HASH_BYTES];
    if (opening->agreed == 0) return true;
    if (opening->agreed > opening->set->variant_count || opening->row_count != 0) return false;
    if (opening->files == NULL || opening->digest == NULL) return false;
    return mockuppage_digest(opening->files, digest) && memcmp(digest, opening->digest, sizeof digest) == 0;
}

static bool begin_row_sound(const mockuppage_row *row, uint32_t next) {
    if (row->number < next || row->number == UINT32_MAX || row->variant == 0 || row->variant > MOCKUP_VARIANTS_MAX) return false;
    if (row->place.across > MARKS_WHOLE || row->place.down > MARKS_WHOLE || row->width == 0 || row->width > MARKS_PIXELS_MAX) return false;
    return mockuppage_is_text(row->text) && row->fate <= MOCKUPPAGE_CHANGED;
}

static bool begin_row(mockuppage_state *state, const mockup_set *set, const mockuppage_row *row) {
    mockuppage_remark *remark = &state->rows[state->count];
    if (!begin_row_sound(row, state->next) || !mockuppage_set_spot(&remark->spot, row->part)) return false;
    memcpy(remark->text, row->text.ptr, row->text.len);
    remark->spot.place = row->place;
    remark->spot.variant = row->variant;
    remark->spot.screen = mockup_screen(set, row->screen);
    remark->spot.width = row->width;
    remark->number = row->number;
    remark->fate = row->fate;
    state->next = row->number + 1;
    state->count++;
    return true;
}

static bool begin_sound(const mockuppage_opening *opening) {
    if (opening->window == 0 || opening->window > MARKS_PIXELS_MAX || opening->row_count > MOCKUPPAGE_REMARKS_MAX) return false;
    return opening->set->variant_count > 0 && begin_agreed(opening);
}

bool mockuppage_begin(mockuppage_state *state, const mockuppage_opening *opening) {
    const mockup_set *set = opening->set;
    memset(state, 0, sizeof *state);
    if (!begin_sound(opening)) return false;
    state->next = 1;
    for (uint32_t index = 0; index < opening->row_count; index++) {
        if (!begin_row(state, set, &opening->rows[index])) {
            memset(state, 0, sizeof *state);
            return false;
        }
    }
    state->window = opening->window;
    state->phone = opening->phone;
    state->agreed = opening->agreed;
    state->variant = opening->agreed == 0 ? 1 : opening->agreed;
    state->screen = set->start;
    if (mockuppage_has_pair(state, set, 1)) state->second = mockuppage_partner(set, 1);
    return true;
}

uint32_t mockuppage_new_remarks(const mockuppage_state *state) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < state->count; index++) count += state->rows[index].fate == MOCKUPPAGE_NEW ? 1 : 0;
    return count;
}
