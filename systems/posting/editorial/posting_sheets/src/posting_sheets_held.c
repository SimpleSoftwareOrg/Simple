#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

enum { HELD_MOMENT_BYTES = 32 };

static const char HELD_KEY_NOT_KNOWN[] = "It is not known here whether the key for the channel is there.";
static const char HELD_IN_THE_AIR[] = "It is being sent now. The channel has not answered yet, so it is not known whether it is online.";
static const char HELD_CHANGE[] = "Goes out by itself: it changes the message that is online.";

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

static const char *lead_of(goes_out_why why) {
    if (why == GOES_OUT_BY_HAND) return "Goes out by hand: somebody has to post it.";
    if (why == GOES_OUT_AT_THE_DESK) return "Goes out at the desk: somebody has to post it.";
    return why == GOES_OUT_LATER ? "Goes out later than planned: " : "Does not go out: ";
}

const char *posting_sheets_held_label(const posting_columns_item *item, const posting_sheets_source *source) {
    const shown_state_facts facts = posting_sheets_facts_of(source);
    const goes_out_why why = shown_state_way_out(item, &facts);
    if (item->state == POSTING_COLUMNS_STATE_SENDING || is_key_unknown(item, source, why)) return "What is not known";
    return why == GOES_OUT_BY_ITSELF || why == GOES_OUT_BY_HAND || why == GOES_OUT_AT_THE_DESK || why == GOES_OUT_LATER ? "How it goes out" : "What holds it";
}

static void put_named(posting_view_buf *buf, core_str_t words, core_str_t channel) {
    const core_str_t general = core_str_from_cstr("the channel");
    const size_t start = channel.len == 0u ? CORE_NPOS : core_str_find(words, general);
    if (start == CORE_NPOS) {
        posting_view_buf_plain(buf, words.ptr, words.len);
        return;
    }
    posting_view_buf_plain(buf, words.ptr, start);
    posting_view_buf_plain(buf, channel.ptr, channel.len);
    posting_view_buf_plain(buf, words.ptr + start + general.len, words.len - start - general.len);
}

static void put_pause_end(posting_view_buf *buf, const posting_columns_item *item, const posting_sheets_source *source) {
    const goes_out_plan plan = plan_of(item, source);
    const int64_t end_utc = goes_out_pause_end(&source->viewer->goes, &plan);
    char words[HELD_MOMENT_BYTES];
    posting_view_buf_cstr(buf, " until ");
    posting_view_buf_plain(buf, words, words_day_text(eutime_local_day(end_utc, source->base_offset_s), words, sizeof words));
    posting_view_buf_cstr(buf, ", ");
    posting_view_buf_plain(buf, words, words_clock_text(end_utc, source->base_offset_s, words, sizeof words));
}

core_str_t posting_sheets_held_words(const posting_columns_item *item, const posting_sheets_source *source, char room[POSTING_SHEETS_HELD_BYTES]) {
    const shown_state_facts facts = posting_sheets_facts_of(source);
    const goes_out_why why = shown_state_way_out(item, &facts);
    posting_view_buf buf = {.data = room, .cap = POSTING_SHEETS_HELD_BYTES};
    if (item->state == POSTING_COLUMNS_STATE_SENDING) return core_str_from_cstr(HELD_IN_THE_AIR);
    if (is_key_unknown(item, source, why)) {
        put_named(&buf, core_str_from_cstr(HELD_KEY_NOT_KNOWN), item->channel);
        return (core_str_t){room, buf.used};
    }
    if (why == GOES_OUT_BY_ITSELF) return shown_state_is_change(item, &facts) ? core_str_from_cstr(HELD_CHANGE) : (core_str_t){0};
    posting_view_buf_cstr(&buf, lead_of(why));
    if (why != GOES_OUT_BY_HAND && why != GOES_OUT_AT_THE_DESK) {
        put_named(&buf, core_str_from_cstr(goes_out_words(why)), item->channel);
        if (why == GOES_OUT_LATER) put_pause_end(&buf, item, source);
        posting_view_buf_cstr(&buf, ".");
    }
    return (core_str_t){room, buf.used};
}
