#include <string.h>

#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

static bool begin_fact(rows *builder, const char *name, core_str_t label, core_str_t words) {
    if (words.ptr == NULL || words.len == 0u || core_str_eq(words, core_str_from_cstr("none"))) return false;
    rows_begin(builder, POSTING_SHEETS_SHAPE_FACT);
    rows_text(builder, POSTING_SHEETS_FACT_KEY_ID, core_str_from_cstr(name));
    rows_text(builder, POSTING_SHEETS_FACT_KEY_LABEL, label);
    return true;
}

static void put_fact(rows *builder, const char *name, const char *label, core_str_t words) {
    if (begin_fact(builder, name, core_str_from_cstr(label), words)) rows_text(builder, POSTING_SHEETS_FACT_KEY_WORDS, words);
}

static void put_said(rows *builder, const char *name, core_str_t label, core_str_t words) {
    if (begin_fact(builder, name, label, words)) posting_sheets_put_sentence(builder, POSTING_SHEETS_FACT_KEY_WORDS, words);
}

static void put_time(rows *builder, const char *name, const char *label, int64_t moment) {
    if (moment <= 0) return;
    rows_begin(builder, POSTING_SHEETS_SHAPE_TIME);
    rows_text(builder, POSTING_SHEETS_TIME_KEY_ID, core_str_from_cstr(name));
    rows_text(builder, POSTING_SHEETS_TIME_KEY_LABEL, core_str_from_cstr(label));
    rows_signed(builder, POSTING_SHEETS_TIME_KEY_AT, moment);
}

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

static const char *leaves_label(const posting_columns_item *item, const posting_sheets_source *source) {
    const char *word = leaves_word(item, source);
    if (strcmp(word, "was") == 0) return "Was to go out";
    if (strcmp(word, "latest") == 0) return "At the latest";
    return strcmp(word, "goes") == 0 ? "Goes out" : "Planned for";
}

static bool is_to_go(uint8_t state) {
    return state == POSTING_COLUMNS_STATE_PLANNED || state == POSTING_COLUMNS_STATE_WAITS_OTHERS;
}

static bool is_only_a_time(const posting_columns_item *item, const posting_sheets_source *source) {
    if (item->leaves > 0 && (is_to_go(item->state) || is_over(item, source))) return true;
    return core_str_find(item->leaves_words, core_str_from_cstr("due_utc")) != CORE_NPOS;
}

static void put_leaves(rows *builder, const posting_columns_item *item, const posting_sheets_source *source) {
    const char *label = leaves_label(item, source);
    const shown_state_facts facts = posting_sheets_facts_of(source);
    if (item->state == POSTING_COLUMNS_STATE_PLANNED && shown_state_is_change(item, &facts)) return;
    if (is_only_a_time(item, source)) put_time(builder, "leaves", label, item->leaves);
    else put_fact(builder, "leaves", label, item->leaves_words);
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

static const char *needs_label(uint8_t state) {
    if (state == POSTING_COLUMNS_STATE_WAITS) return "Why it waits";
    return state == POSTING_COLUMNS_STATE_NOT_SENT ? "Why it was not sent" : "What is missing";
}

static void put_holding_fact(rows *builder, const posting_columns_item *item, const posting_sheets_source *source) {
    char room[POSTING_SHEETS_HELD_BYTES];
    if (!is_to_go(item->state) && item->state != POSTING_COLUMNS_STATE_SENDING && item->state != POSTING_COLUMNS_STATE_TOO_LONG) return;
    put_fact(builder, "held", posting_sheets_held_label(item, source), posting_sheets_held_words(item, source, room));
}

void posting_sheets_put_facts(rows *builder, const posting_columns_show *post, const posting_sheets_source *source) {
    const posting_columns_item *item = &post->item;
    if (item->has_item_id == 0u) return;
    put_holding_fact(builder, item, source);
    if ((post->unread & POSTING_COLUMNS_UNREAD_LEAVES) == 0u) put_leaves(builder, item, source);
    put_said(builder, "says", core_str_from_cstr("In detail"), posting_sheets_says(post->state_says, item->state));
    put_said(builder, "needs", core_str_from_cstr(needs_label(item->state)), posting_sheets_told(item->needs, item->state));
    put_fact(builder, "prices", "Prices", post->prices);
    if ((post->unread & POSTING_COLUMNS_UNREAD_BUTTON) == 0u) put_fact(builder, "button", "Button", post->button);
    if (item->test != 0u) put_fact(builder, "test", "Test", core_str_from_cstr("This channel is a test channel."));
    if ((post->unread & POSTING_COLUMNS_UNREAD_STARTS) != 0u) return;
    put_time(builder, "starts", "Begins", post->starts);
    put_time(builder, "ends", "Ends", post->ends);
}

bool posting_sheets_put_date(rows *builder, const posting_columns_show *post, int64_t start_utc) {
    if (start_utc <= 0 || post->starts > 0 || (post->unread & POSTING_COLUMNS_UNREAD_STARTS) != 0u) return false;
    put_time(builder, "date", "Date", start_utc);
    return true;
}

void posting_sheets_put_place_fact(rows *builder, const posting_columns_place *place, core_str_t said_above, uint32_t index) {
    char name[] = "place_00";
    const core_str_t words = posting_sheets_says(place->says, place->state);
    if (place->has_item_id == 0u || index >= POSTING_PAGE_PLACES_MAX || core_str_eq(words, said_above)) return;
    name[sizeof name - 3u] = "0123456789"[index / 10u];
    name[sizeof name - 2u] = "0123456789"[index % 10u];
    put_said(builder, name, place->channel, words);
}

bool posting_sheets_comes_first(const posting_columns_note *note) {
    return core_str_starts_with(note->note_id, core_str_from_cstr("look_first")) || core_str_starts_with(note->note_id, core_str_from_cstr("settle_first"));
}

void posting_sheets_put_first(rows *builder, const posting_columns_note *note) {
    const bool is_rejected = core_str_find(note->text, core_str_from_cstr("rejected")) != CORE_NPOS;
    const char *label = "Look first";
    const char *words = "A later look did not find the message of this post on the channel. Open the channel and look, then decide about the new text.";
    if (!posting_sheets_comes_first(note)) return;
    if (is_rejected) words = "The channel has rejected the message that is online. Open the channel and look, then decide about the new text.";
    if (core_str_starts_with(note->note_id, core_str_from_cstr("settle_first"))) {
        label = "Settle first";
        words = "An earlier change of this post has no answer yet. Tell Claude whether it is online.";
    }
    rows_begin(builder, POSTING_SHEETS_SHAPE_FACT);
    rows_text(builder, POSTING_SHEETS_FACT_KEY_ID, note->note_id);
    rows_text(builder, POSTING_SHEETS_FACT_KEY_LABEL, core_str_from_cstr(label));
    rows_text(builder, POSTING_SHEETS_FACT_KEY_WORDS, core_str_from_cstr(words));
}
