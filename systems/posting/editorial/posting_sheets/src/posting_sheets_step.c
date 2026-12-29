#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

static bool is_for_a_yes(const posting_columns_item *item) {
    return item->can_approve != 0u && (item->state == POSTING_COLUMNS_STATE_NEEDS_YES || item->state == POSTING_COLUMNS_STATE_NEEDS_NEW_YES);
}

static bool waits_for_a_look(const posting_columns_item *item) {
    if (item->state != POSTING_COLUMNS_STATE_NOT_SURE) return false;
    return item->step.len == 0u || core_str_find(item->step, core_str_from_cstr("resolve")) != CORE_NPOS;
}

static size_t way_to_look(const posting_columns_item *item, const posting_sheets_source *source) {
    static const uint8_t ways[] = {[SHOWN_STATE_DOUBT_POST] = POSTING_SHEETS_STEP_LOOK,
                                   [SHOWN_STATE_DOUBT_CHANGE] = POSTING_SHEETS_STEP_LOOK_NEW,
                                   [SHOWN_STATE_DOUBT_DELETION] = POSTING_SHEETS_STEP_GONE,
                                   [SHOWN_STATE_DOUBT_OLDER] = POSTING_SHEETS_STEP_GONE};
    const shown_state_facts facts = posting_sheets_facts_of(source);
    return ways[shown_state_doubt_of(item, &facts)];
}

size_t posting_sheets_step_of(const posting_columns_item *item, const posting_sheets_source *source) {
    if (is_for_a_yes(item)) return POSTING_SHEETS_STEP_APPROVE;
    if (waits_for_a_look(item)) return way_to_look(item, source);
    if (item->state == POSTING_COLUMNS_STATE_STILL_ONLINE) return POSTING_SHEETS_STEP_GONE;
    if (item->state != POSTING_COLUMNS_STATE_NOT_SENT || item->has_post_id == 0u || source->content == NULL) return FAILED_WORDS_OTHER_WAY;
    return (size_t)failed_words_way_of(source->content, item->post_id, source->post_state, item->step);
}

uint8_t posting_sheets_lacks_of(size_t way, const posting_columns_item *item, const posting_sheets_source *source) {
    if (way == POSTING_SHEETS_STEP_APPROVE) return posting_sheets_lacks_to_approve(source->viewer);
    if (way >= POSTING_SHEETS_STEP_LOOK) return posting_sheets_lacks_for_step(source->viewer, core_str_from_cstr("resolve"));
    if (way == FAILED_WORDS_OTHER_WAY) return posting_sheets_lacks_for_step(source->viewer, item->step);
    return posting_sheets_lacks_to_send_again(source->viewer);
}

bool posting_sheets_has_a_step(const posting_columns_item *item, const posting_sheets_source *source) {
    return posting_sheets_step_of(item, source) != FAILED_WORDS_OTHER_WAY || item->step.len > 0u || posting_sheets_is_to_ask(item->step, item);
}

static const char *step_word(size_t way, core_str_t told) {
    static const char *const words[POSTING_SHEETS_STEPS] = {"said", "send_again", "send_again_online", "approve", "look", "gone", "look_new"};
    return way == FAILED_WORDS_OTHER_WAY && told.len == 0u ? "ask" : words[way];
}

static const char *lacks_word(uint8_t lacks, const posting_sheets_viewer *viewer) {
    static const char *const words[] = {"nothing", "role", "approver", "both"};
    if (lacks != 0u && viewer != NULL && viewer->only_looks) return "look_only";
    return words[lacks % (sizeof words / sizeof words[0])];
}

void posting_sheets_put_next_step(rows *builder, const posting_columns_item *item, const posting_sheets_source *source) {
    static const posting_sheets_said_keys keys = {POSTING_ROW_KEY_STEP_SAID, POSTING_ROW_KEY_STEP_UNSAID};
    const size_t way = posting_sheets_step_of(item, source);
    const uint8_t lacks = posting_sheets_lacks_of(way, item, source);
    if (!posting_sheets_has_a_step(item, source)) return;
    rows_text(builder, POSTING_ROW_KEY_STEP, core_str_from_cstr(step_word(way, item->step)));
    if (way == FAILED_WORDS_OTHER_WAY && lacks == 0u) posting_sheets_put_said(builder, keys, item->step, POSTING_COLUMNS_STATE_NONE);
    rows_text(builder, POSTING_ROW_KEY_LACKS, core_str_from_cstr(lacks_word(lacks, source->viewer)));
}
