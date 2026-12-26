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
           state == POSTING_COLUMNS_STATE_TAKEN_BACK || state == POSTING_COLUMNS_STATE_POSTED || state == POSTING_COLUMNS_STATE_GONE;
}

static void put_leaves(rows *builder, const posting_columns_item *item) {
    const char *label = is_past(item->state) ? "Was to go out" : "Goes out";
    if (core_str_find(item->leaves_words, core_str_from_cstr("due_utc")) == CORE_NPOS) put_fact(builder, "leaves", label, item->leaves_words);
    else put_time(builder, "leaves", label, item->leaves);
}

static const char *needs_label(uint8_t state) {
    return state == POSTING_COLUMNS_STATE_NOT_SENT ? "Why it was not sent" : "What is missing";
}

void posting_sheets_put_facts(rows *builder, const posting_columns_show *post) {
    const posting_columns_item *item = &post->item;
    if (item->has_item_id == 0u) return;
    if ((post->unread & POSTING_COLUMNS_UNREAD_LEAVES) == 0u) put_leaves(builder, item);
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
