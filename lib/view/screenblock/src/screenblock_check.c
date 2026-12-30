#include <stddef.h>
#include <string.h>

#include "lib/view/screenblock/src/screenblock_internal.h"
#include "lib/view/screenline/screenline.h"

static bool screenblock_words_there(const char *words, size_t most) {
    size_t length = core_str_from_cstr(words).len;
    return length > 0 && length <= most;
}

static bool screenblock_settings_sound(const screenblock_row *row) {
    if (row->settings == NULL) return row->setting_count == 0;
    for (uint32_t index = 0; index < row->setting_count; index++) {
        if (!screenblock_setting_sound(&row->settings[index])) return false;
        for (uint32_t other = 0; other < index; other++) {
            if (strcmp(row->settings[other].key, row->settings[index].key) == 0) return false;
        }
    }
    return true;
}

static bool screenblock_leads_sound(const screenblock_row *row) {
    if (row->leads[0] == NULL && row->leads[1] == NULL) return true;
    if (!row->card || row->self_titled) return false;
    return screenblock_words_there(row->leads[0], SCREENBLOCK_LEADS_BYTES) && screenblock_words_there(row->leads[1], SCREENBLOCK_LEADS_BYTES);
}

screenblock_fault screenblock_words_check(const screenblock_row *row) {
    if (row == NULL || row->number == 0 || !screenline_is_name(core_str_from_cstr(row->name))) return SCREENBLOCK_WORDS_BROKEN;
    if (!screenblock_words_there(row->title, SCREENBLOCK_TITLE_BYTES)) return SCREENBLOCK_WORDS_BROKEN;
    if (!screenblock_words_there(row->says, SCREENBLOCK_SAYS_BYTES)) return SCREENBLOCK_WORDS_BROKEN;
    if (!screenblock_leads_sound(row)) return SCREENBLOCK_WORDS_BROKEN;
    if (row->reads > SCREENBLOCK_SOURCES || !screenblock_need_sound(&row->need)) return SCREENBLOCK_WORDS_BROKEN;
    return screenblock_settings_sound(row) ? SCREENBLOCK_SOUND : SCREENBLOCK_SETTING_BROKEN;
}

static bool screenblock_gives_itself(const screenblock_drawn *drawn) {
    for (uint32_t index = 0; index < drawn->source_count; index++) {
        if (drawn->sources[index].given_count > 0) return true;
    }
    return false;
}

static bool screenblock_join_sound(const screenblock_drawn *drawn) {
    if (drawn->join == NULL) return drawn->joined == NULL && !screenblock_gives_itself(drawn);
    return drawn->source_count > 0 && rows_table_told(drawn->joined);
}

screenblock_fault screenblock_halves_check(const screenblock_row *row, const screenblock_drawn *drawn) {
    const char *where = NULL;
    screenblock_fault fault = screenblock_words_check(row);
    if (fault != SCREENBLOCK_SOUND) return fault;
    if (drawn == NULL || drawn->number != row->number || drawn->source_count != row->reads) return SCREENBLOCK_HALVES_DIFFER;
    if (!core_str_eq(core_str_from_cstr(drawn->name), core_str_from_cstr(row->name))) return SCREENBLOCK_HALVES_DIFFER;
    if (core_str_from_cstr(drawn->document).len == 0) return SCREENBLOCK_DOCUMENT_MISSING;
    if (face_sources_check(drawn->sources, drawn->source_count, &where) != FACE_SOUND) return SCREENBLOCK_SOURCES_BROKEN;
    return screenblock_join_sound(drawn) ? SCREENBLOCK_SOUND : SCREENBLOCK_JOIN_BROKEN;
}
