#include <string.h>

#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

shown_state_facts posting_sheets_facts_of(const posting_sheets_source *source) {
    return (shown_state_facts){.goes = source->viewer == NULL ? NULL : &source->viewer->goes,
                               .content = source->content,
                               .post_state = source->post_state,
                               .channel = source->channel};
}

bool posting_sheets_note_state(posting_columns_item *item, const posting_sheets_source *source) {
    const shown_state_facts facts = posting_sheets_facts_of(source);
    return shown_state_note(item, &facts);
}

uint8_t posting_sheets_state_of_call(const posting_content_pub *pub, bool is_online) {
    return shown_state_of_call(pub, is_online);
}

const char *posting_sheets_left_there(const posting_columns_item *item, const posting_sheets_source *source) {
    const shown_state_facts facts = posting_sheets_facts_of(source);
    uint8_t state;
    if (item->has_post_id == 0u || source->content == NULL || !shown_state_is_taken_back(item, &facts)) return NULL;
    state = shown_state_left(source->content, item->post_id, facts.goes);
    if (state == POSTING_COLUMNS_STATE_POSTED) return "old_online";
    return state == POSTING_COLUMNS_STATE_TAKEN_BACK ? "deleting" : NULL;
}

const char *posting_sheets_says_left(const posting_columns_item *item, const posting_sheets_source *source) {
    uint8_t state;
    const shown_state_facts facts = posting_sheets_facts_of(source);
    if (item->has_post_id == 0u || source->content == NULL || !shown_state_is_taken_back(item, &facts)) return "";
    state = shown_state_left(source->content, item->post_id, facts.goes);
    if (state == POSTING_COLUMNS_STATE_POSTED) return "The old text is online. The new text was not approved.";
    return state == POSTING_COLUMNS_STATE_TAKEN_BACK ? "Its message is still on the channel until the channel has deleted it." : "";
}

_Static_assert(POSTING_COLUMNS_STATE_COUNT == 26, "every posting_columns state has a tone shape");

uint16_t posting_sheets_state_shape(uint8_t state) {
    static const uint8_t bad[] = {POSTING_COLUMNS_STATE_NOT_SURE, POSTING_COLUMNS_STATE_NOT_SENT, POSTING_COLUMNS_STATE_STOPPED,
                                  POSTING_COLUMNS_STATE_TOO_LATE, POSTING_COLUMNS_STATE_NEEDS_HELP, POSTING_COLUMNS_STATE_STILL_ONLINE};
    static const uint8_t asks[] = {POSTING_COLUMNS_STATE_NEEDS_YES, POSTING_COLUMNS_STATE_BY_HAND, POSTING_COLUMNS_STATE_NO_ADDRESS,
                                   POSTING_COLUMNS_STATE_NEEDS_NEW_YES, POSTING_COLUMNS_STATE_NO_TEXT, POSTING_COLUMNS_STATE_TOO_LONG,
                                   POSTING_COLUMNS_STATE_NO_KEY};
    if (state == POSTING_COLUMNS_STATE_NONE || state > POSTING_COLUMNS_STATE_COUNT) return 0u;
    if (memchr(bad, state, sizeof bad) != NULL) return POSTING_SHEETS_SHAPE_STATE_BAD;
    if (memchr(asks, state, sizeof asks) != NULL) return POSTING_SHEETS_SHAPE_STATE_ASKS;
    return POSTING_SHEETS_SHAPE_STATE_CALM;
}

void posting_sheets_put_state_row(rows *builder, uint8_t state) {
    const uint16_t shape = posting_sheets_state_shape(state);
    const char *word = posting_columns_state_word(state);
    const char *shown = posting_columns_state_short(state);
    if (shape == 0u || word == NULL || shown == NULL) return;
    rows_begin(builder, shape);
    rows_text(builder, POSTING_SHEETS_LINE_KEY_ID, core_str_from_cstr(word));
    rows_text(builder, POSTING_SHEETS_LINE_KEY_TEXT, core_str_from_cstr(shown));
}
