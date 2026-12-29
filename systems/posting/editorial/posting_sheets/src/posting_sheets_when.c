#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

static bool is_past(uint8_t state) {
    return state == POSTING_COLUMNS_STATE_NOT_SENT || state == POSTING_COLUMNS_STATE_TOO_LATE || state == POSTING_COLUMNS_STATE_HAS_BEGUN ||
           state == POSTING_COLUMNS_STATE_TAKEN_BACK || state == POSTING_COLUMNS_STATE_POSTED || state == POSTING_COLUMNS_STATE_GONE ||
           state == POSTING_COLUMNS_STATE_STILL_ONLINE;
}

static bool is_over(const posting_columns_item *item, const posting_sheets_source *source) {
    if (item->state != POSTING_COLUMNS_STATE_NOT_SURE || source->viewer == NULL) return is_past(item->state);
    return item->leaves > 0 && item->leaves <= source->viewer->goes.held.now_utc;
}

static const char *leaves_word(const posting_columns_item *item, const posting_sheets_source *source) {
    const shown_state_facts facts = posting_sheets_facts_of(source);
    if (is_over(item, source)) return "was";
    if (item->state == POSTING_COLUMNS_STATE_WAITS_OTHERS && shown_state_way_out(item, &facts) == GOES_OUT_BY_ITSELF) return "latest";
    if (item->state != POSTING_COLUMNS_STATE_PLANNED || shown_state_way_out(item, &facts) != GOES_OUT_BY_ITSELF) return "planned";
    return posting_sheets_promise(item, source) == GOES_OUT_SAY_GOES ? "goes" : "planned";
}

static bool is_to_go(uint8_t state) {
    return state == POSTING_COLUMNS_STATE_PLANNED || state == POSTING_COLUMNS_STATE_WAITS_OTHERS;
}

static bool is_only_a_time(const posting_columns_item *item, const posting_sheets_source *source) {
    if (item->leaves > 0 && (is_to_go(item->state) || is_over(item, source))) return true;
    return core_str_find(item->leaves_words, core_str_from_cstr("due_utc")) != CORE_NPOS;
}

static bool has_leaves_words(const posting_columns_item *item) {
    if (item->leaves_words.len == 0u || core_str_eq(item->leaves_words, core_str_from_cstr("none"))) return false;
    return posting_sheets_unsaid(item->leaves_words, item->state) == NULL;
}

void posting_sheets_put_when(rows *builder, const posting_columns_show *post, const posting_sheets_source *source) {
    const posting_columns_item *item = &post->item;
    const shown_state_facts facts = posting_sheets_facts_of(source);
    const bool is_time = is_only_a_time(item, source);
    if ((post->unread & POSTING_COLUMNS_UNREAD_LEAVES) != 0u) return;
    if (item->state == POSTING_COLUMNS_STATE_PLANNED && shown_state_is_change(item, &facts)) return;
    if (is_time ? item->leaves <= 0 : !has_leaves_words(item)) return;
    rows_text(builder, POSTING_ROW_KEY_LEAVES, core_str_from_cstr(leaves_word(item, source)));
    if (!is_time) posting_sheets_put_words(builder, POSTING_ROW_KEY_LEAVES_SAID, item->leaves_words);
}

uint8_t posting_sheets_other_year(int64_t day, const posting_sheets_viewer *viewer) {
    char year[WORDS_YEAR_BYTES];
    if (viewer == NULL) return 0u;
    return words_other_year(day, words_shown_day(viewer->goes.held.now_utc, viewer->base_offset_s), year, sizeof year) > 0u ? 1u : 0u;
}

void posting_sheets_put_moment(rows *builder, posting_sheets_moment_keys keys, int64_t moment, const posting_sheets_viewer *viewer) {
    if (moment <= 0) return;
    rows_signed(builder, keys.moment, moment);
    rows_unsigned(builder, keys.other_year, viewer == NULL ? 0u : posting_sheets_other_year(eutime_local_day(moment, viewer->base_offset_s), viewer));
}
