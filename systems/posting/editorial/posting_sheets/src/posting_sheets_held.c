#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

enum { HELD_MOMENT_BYTES = 32 };

static goes_out_plan plan_of(const posting_columns_item *item, const posting_sheets_source *source) {
    return (goes_out_plan){.post_id = item->post_id, .due_utc = item->leaves, .channel = source->channel};
}

goes_out_why posting_sheets_way_out(const posting_columns_item *item, const posting_sheets_source *source) {
    const goes_out_plan plan = plan_of(item, source);
    if (source->viewer == NULL || source->viewer->goes.content == NULL || item->has_post_id == 0u) return GOES_OUT_BY_ITSELF;
    return goes_out_as_things_stand(&source->viewer->goes, &plan);
}

static const char *lead_of(goes_out_why why) {
    if (why == GOES_OUT_BY_HAND) return "Goes out by hand: somebody has to post it.";
    if (why == GOES_OUT_AT_THE_DESK) return "Goes out at the desk: somebody has to post it.";
    return why == GOES_OUT_LATER ? "Goes out later than planned: " : "Does not go out: ";
}

const char *posting_sheets_held_label(goes_out_why why) {
    return why == GOES_OUT_BY_HAND || why == GOES_OUT_AT_THE_DESK || why == GOES_OUT_LATER ? "How it goes out" : "What holds it";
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
    const goes_out_why why = posting_sheets_way_out(item, source);
    posting_view_buf buf = {.data = room, .cap = POSTING_SHEETS_HELD_BYTES};
    posting_view_buf_cstr(&buf, lead_of(why));
    if (why != GOES_OUT_BY_HAND && why != GOES_OUT_AT_THE_DESK) {
        put_named(&buf, core_str_from_cstr(goes_out_words(why)), item->channel);
        if (why == GOES_OUT_LATER) put_pause_end(&buf, item, source);
        posting_view_buf_cstr(&buf, ".");
    }
    return (core_str_t){room, buf.used};
}
