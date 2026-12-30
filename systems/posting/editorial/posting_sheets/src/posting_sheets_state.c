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
