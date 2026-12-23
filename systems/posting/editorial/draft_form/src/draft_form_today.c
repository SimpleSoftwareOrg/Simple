#include "systems/posting/editorial/draft_form/src/draft_form_internal.h"

bool draft_form_hash_language(const draft_form_request *request, bool bulgarian, uint8_t out[EDITORIAL_HASH_BYTES]) {
    static const char languages[2][EDITORIAL_LANG_BYTES] = {{'e', 'n'}, {'b', 'g'}};
    bool route = drafting_is_bg(request->lang) == bulgarian;
    draft_text_input event = *request->event;
    event.cut_mask = draft_form_language_cut(event.cut_mask, bulgarian);
    return draft_text_source_hash(&event, route ? request->lang : languages[bulgarian ? 1 : 0], out);
}

uint16_t draft_form_text_of_today(const draft_form_request *request, draft_form_room *room) {
    draft_text_input event = *request->event;
    event.cut_mask = draft_form_language_cut(event.cut_mask, drafting_is_bg(request->lang));
    return draft_text_assemble(&event, request->lang, room->text, room->suffix);
}

static uint32_t draft_form_used_words(const draft_text_input *event) {
    uint32_t used = 0;
    if (event->djs.len > 0) used |= POST_CUT_DJS;
    if (event->description_en.len > 0) used |= POST_CUT_DESC_EN;
    if (event->description_bg.len > 0) used |= POST_CUT_DESC_BG;
    if (event->short_description_en.len > 0) used |= POST_CUT_SHORT_EN;
    if (event->short_description_bg.len > 0) used |= POST_CUT_SHORT_BG;
    if (event->dress_code.len > 0) used |= POST_CUT_DRESS_EN;
    if (event->dress_code_bg.len > 0) used |= POST_CUT_DRESS_BG;
    return used;
}

uint16_t draft_form_used_today(const draft_text_input *event, bool bulgarian) {
    uint32_t used = event->has_content != 0 ? draft_form_used_words(event) : 0;
    if (event->has_tickets != 0 && event->ticket_count > 0) used |= POST_CUT_TICKETS;
    return draft_form_language_cut(drafting_u16_of(used), bulgarian);
}
