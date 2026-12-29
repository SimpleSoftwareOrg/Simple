#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

static goes_out_plan plan_of(const posting_columns_item *item, const posting_sheets_source *source) {
    return (goes_out_plan){.post_id = item->post_id, .due_utc = item->leaves, .channel = source->channel};
}

static bool has_no_facts(const posting_columns_item *item, const posting_sheets_source *source) {
    return source->viewer == NULL || source->viewer->goes.content == NULL || item->has_post_id == 0u;
}

goes_out_say posting_sheets_promise(const posting_columns_item *item, const posting_sheets_source *source) {
    const shown_state_facts facts = posting_sheets_facts_of(source);
    const goes_out_key key = has_no_facts(item, source) ? GOES_OUT_KEY_UNKNOWN : goes_out_key_of(&source->viewer->goes, source->channel);
    const goes_out_why why = shown_state_way_out(item, &facts);
    if (why != GOES_OUT_BY_ITSELF && why != GOES_OUT_LATER) return GOES_OUT_SAY_NOT;
    return key == GOES_OUT_KEY_UNKNOWN ? GOES_OUT_SAY_PLANNED : GOES_OUT_SAY_GOES;
}

static bool is_key_unknown(const posting_columns_item *item, const posting_sheets_source *source, goes_out_why why) {
    return why == GOES_OUT_BY_ITSELF && !has_no_facts(item, source) && posting_sheets_promise(item, source) == GOES_OUT_SAY_PLANNED;
}

static const char *word_of_way(const posting_columns_item *item, const posting_sheets_source *source, goes_out_why why) {
    static const char *const words[GOES_OUT_WHYS] = {"itself", "disabled", "off", "stopped", "no_place", "old_online", "quiet_day", "paused",
                                                     "no_yes", "too_long", "no_key", "by_hand", "desk", "later", "not_allowed", "handed_over"};
    const shown_state_facts facts = posting_sheets_facts_of(source);
    if (is_key_unknown(item, source, why)) return "unchecked";
    return why == GOES_OUT_BY_ITSELF && shown_state_is_change(item, &facts) ? "change" : words[why];
}

void posting_sheets_put_way_out(rows *builder, const posting_columns_item *item, const posting_sheets_source *source) {
    const shown_state_facts facts = posting_sheets_facts_of(source);
    const goes_out_why why = shown_state_way_out(item, &facts);
    const goes_out_plan plan = plan_of(item, source);
    if (has_no_facts(item, source)) return;
    rows_text(builder, POSTING_ROW_KEY_WAY_OUT, core_str_from_cstr(word_of_way(item, source, why)));
    if (why == GOES_OUT_LATER) rows_signed(builder, POSTING_ROW_KEY_PAUSE_ENDS_AT, goes_out_pause_end(&source->viewer->goes, &plan));
}
