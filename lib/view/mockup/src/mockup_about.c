#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/mockup/src/mockup_internal.h"

static const core_str_t about_none = {0};

static bool about_copy(char *room, size_t most, core_str_t text) {
    if (text.len == 0 || text.len > most || core_str_trim(text).len != text.len) return false;
    for (size_t place = 0; place < text.len;) {
        const unsigned char *bytes = (const unsigned char *)text.ptr;
        size_t size = json_utf8_seq_len(bytes + place, text.len - place);
        if (size == 0 || bytes[place] < ' ' || (size > 1 && json_utf8_hidden(bytes + place, size) && !json_utf8_in_emoji(bytes, text.len, place))) return false;
        place += size;
    }
    memcpy(room, text.ptr, text.len);
    room[text.len] = '\0';
    return true;
}

static bool about_why(mockup_set *set, mockup_work *work, const json_value_t *json) {
    static const char *const keys[MOCKUP_VARIANTS_MAX] = {"1", "2", "3"};
    const json_value_t *whys = json_obj_get(json, mockup_str("why"));
    if (json_len(whys) != set->variant_count) return mockup_refuse(work, mockup_str("why"), "needs one sentence for each variant");
    for (uint32_t index = 0; index < set->variant_count; index++) {
        if (!about_copy(set->why[index], MOCKUP_WHY_MAX, mockup_member(whys, keys[index]))) {
            return mockup_refuse(work, mockup_str("why"), "needs one sentence of 1 to 160 readable bytes for each variant");
        }
    }
    return true;
}

static bool about_start(mockup_set *set, mockup_work *work, const json_value_t *json) {
    core_str_t name = mockup_member(json, "start");
    if (json_obj_get(json, mockup_str("start")) == NULL) return true;
    set->start = mockup_screen(set, name);
    return set->start != MOCKUP_STAYS || mockup_refuse(work, name, "is not a screen, but start names it");
}

static bool about_tap(mockup_set *set, mockup_work *work, const json_value_t *json) {
    core_str_t part = mockup_member(json, "part");
    core_str_t next = mockup_member(json, "next");
    mockup_jump jump = {.screen = mockup_screen(set, mockup_member(json, "page")), .next = mockup_screen(set, next)};
    work->part = part;
    if (!mockup_sound(part, MOCKUP_NAME_MAX)) return mockup_refuse(work, mockup_str("taps"), "need page, part and next");
    if (jump.screen == MOCKUP_STAYS) return mockup_refuse(work, mockup_member(json, "page"), "is not a screen, but a tap starts there");
    if (jump.next == MOCKUP_STAYS) return mockup_refuse(work, next, "is not a screen, but a tap leads there");
    if (mockup_tap(set, jump.screen, part) != MOCKUP_STAYS) return mockup_refuse(work, about_none, "has two taps on one screen");
    memcpy(jump.part, part.ptr, part.len);
    set->jumps[set->jump_count] = jump;
    set->jump_count++;
    return true;
}

static bool about_taps(mockup_set *set, mockup_work *work, const json_value_t *json) {
    const json_value_t *taps = json_obj_get(json, mockup_str("taps"));
    if (taps == NULL) return true;
    if (json_type(taps) != JSON_ARRAY) return mockup_refuse(work, mockup_str("taps"), "must be a list");
    if (json_len(taps) > MOCKUP_TAPS_MAX) return mockup_refuse(work, mockup_str("taps"), "are more than 40");
    for (size_t index = 0; index < json_len(taps); index++) {
        if (!about_tap(set, work, json_at(taps, index))) return false;
    }
    return true;
}

bool mockup_read_about(mockup_set *set, mockup_work *work, core_str_t text) {
    static const json_limits_t limits = {MOCKUP_DEPTH_MAX, MOCKUP_ABOUT_MAX, MOCKUP_ABOUT_MAX, MOCKUP_VALUES_MAX};
    const json_value_t *json = NULL;
    work->file = mockup_str("about.json");
    work->part = about_none;
    if (!core_arena_init(&work->room->arena, work->room->bytes, sizeof work->room->bytes)) return false;
    if (json_parse(&work->room->arena, text, &limits, (json_output_t){&json, NULL}) != JSON_OK || json_type(json) != JSON_OBJECT) {
        return mockup_refuse(work, about_none, "is not one JSON object of at most 16384 bytes");
    }
    if (!about_copy(set->title, MOCKUP_TITLE_MAX, mockup_member(json, "title"))) {
        return mockup_refuse(work, mockup_str("title"), "needs 1 to 80 readable bytes");
    }
    return about_why(set, work, json) && about_start(set, work, json) && about_taps(set, work, json);
}
