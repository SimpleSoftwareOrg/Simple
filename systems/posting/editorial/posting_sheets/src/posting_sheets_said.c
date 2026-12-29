#include <string.h>

#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"
#include "systems/posting/editorial/short_title/short_title.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { SAID_SENTENCE_BYTES = 256 };

typedef struct said_way {
    const char *lead;
    const char *end;
    const char *hint;
} said_way;

static const said_way SAID_WAY[POSTING_SHEETS_STEPS] = {
    [FAILED_WORDS_SEND_AGAIN] = {"To send it after all, tell Claude: \"Send the post", " after all.\"",
                                 "Claude takes it back, shows you the text again and asks for your yes."},
    [FAILED_WORDS_SEND_AGAIN_ONLINE] = {"To send the new text after all, tell Claude: \"Send the new text of the post", " after all.\"",
                                        "The old post is still online. Claude tells you what is possible, shows you the text again and asks for your yes."},
    [POSTING_SHEETS_STEP_APPROVE] = {"Read the text. If it is right, tell Claude: \"Show me the post", ", I want to approve it.\"", ""},
    [POSTING_SHEETS_STEP_LOOK] = {"Open the channel and look. Then tell Claude: \"The post", " is online.\" Or: \"It is not online.\"",
                       "Do not post it by hand before that: it would be there twice."},
    [POSTING_SHEETS_STEP_GONE] = {"Open the channel. If the post is still there, delete it. Then tell Claude: \"The post", " is gone.\"", ""},
    [POSTING_SHEETS_STEP_LOOK_NEW] = {"Open the channel and look. Then tell Claude: \"The new text of the post", " is online.\" Or: \"It is not online.\"", ""}};

static const char *const SAID_DOUBT[] = {[SHOWN_STATE_DOUBT_POST] = "Not known whether it is online. Look at the channel first.",
                                         [SHOWN_STATE_DOUBT_CHANGE] = "Not known whether the new text is online. Look at the channel first.",
                                         [SHOWN_STATE_DOUBT_DELETION] = "Taken back, but not known whether it is gone. Look at the channel first.",
                                         [SHOWN_STATE_DOUBT_OLDER] = "The old text was to be deleted, but it is not known whether it is gone. Look first."};

static core_str_t about_of(const posting_sheets_source *source, const posting_columns_waiting *row) {
    const core_str_t none = {0};
    if (posting_sheets_has_a_name(source)) return core_str_eq(row->beginning, row->item.title) ? none : row->beginning;
    if (core_str_trim(source->text).len == 0u) return none;
    return posting_approval_has_no_event(source->event_id) ? core_str_from_cstr("Without an event") : row->item.title;
}

static void put_line(rows *builder, uint16_t shape, const char *name, core_str_t text) {
    if (text.ptr == NULL || text.len == 0u) return;
    rows_begin(builder, shape);
    rows_text(builder, POSTING_SHEETS_LINE_KEY_ID, core_str_from_cstr(name));
    rows_text_masked(builder, POSTING_SHEETS_LINE_KEY_TEXT, text, ROWS_MASK_SPACE);
}

static void put_missing_right(posting_view_buf *buf, size_t way, uint8_t lacks, const posting_sheets_viewer *viewer) {
    static const char *const why[POSTING_SHEETS_STEPS] = {"For the next step", "To send it after all", "To send the new text after all", "",
                                               "To tell what you have seen", "To tell that it is gone", "To tell what you have seen"};
    if (viewer != NULL && viewer->only_looks) posting_view_buf_cstr(buf, "This login only looks.");
    else if (way == POSTING_SHEETS_STEP_APPROVE) posting_sheets_put_no_yes(buf);
    else posting_sheets_put_lacking(buf, why[way], lacks);
}

static void put_way(rows *builder, uint8_t key, const posting_columns_item *item, const posting_sheets_source *source) {
    const size_t way = posting_sheets_step_of(item, source);
    const uint8_t lacks = posting_sheets_lacks_of(way, item, source);
    char room[SAID_SENTENCE_BYTES];
    posting_view_buf buf = {.data = room, .cap = sizeof room};
    if (lacks == 0u && SAID_WAY[way].lead == NULL) {
        posting_sheets_put_sentence(builder, key, posting_sheets_or_ask(posting_sheets_told(item->step, POSTING_COLUMNS_STATE_NONE), item));
        return;
    }
    if (lacks != 0u) {
        put_missing_right(&buf, way, lacks, source->viewer);
    } else {
        posting_view_buf_cstr(&buf, SAID_WAY[way].lead);
        posting_sheets_call(&buf, item, source);
        posting_view_buf_cstr(&buf, SAID_WAY[way].end);
    }
    rows_text(builder, key, (core_str_t){room, buf.used});
}

static void put_hint(rows *builder, const posting_columns_item *item, const posting_sheets_source *source) {
    const size_t way = posting_sheets_step_of(item, source);
    const char *hint = SAID_WAY[way].hint;
    if (posting_sheets_lacks_of(way, item, source) != 0u) return;
    if (hint == NULL) hint = item->step.len > 0u ? "These are words for Claude." : "";
    put_line(builder, POSTING_SHEETS_SHAPE_MORE, "hint", core_str_from_cstr(hint));
}

static void put_held(rows *builder, const posting_columns_item *item, const posting_sheets_source *source) {
    char room[POSTING_SHEETS_HELD_BYTES];
    put_line(builder, POSTING_SHEETS_SHAPE_MORE, "held", posting_sheets_held_words(item, source, room));
}

static bool says_no_more(core_str_t needs, uint8_t state) {
    static const uint8_t same[] = {POSTING_COLUMNS_STATE_NEEDS_YES, POSTING_COLUMNS_STATE_PLANNED, POSTING_COLUMNS_STATE_SENDING,
                                   POSTING_COLUMNS_STATE_POSTED, POSTING_COLUMNS_STATE_NOT_SENT, POSTING_COLUMNS_STATE_TOO_LATE,
                                   POSTING_COLUMNS_STATE_TAKEN_BACK, POSTING_COLUMNS_STATE_BY_HAND, POSTING_COLUMNS_STATE_NO_TEXT,
                                   POSTING_COLUMNS_STATE_QUIET_DAY};
    const char *words = posting_columns_state_waiting(state);
    return memchr(same, state, sizeof same) != NULL && words != NULL && core_str_eq(needs, core_str_from_cstr(words));
}

static void put_reason_of_not_sent(rows *builder, const posting_columns_item *item) {
    const core_str_t reason = posting_sheets_told(item->needs, POSTING_COLUMNS_STATE_NOT_SENT);
    if (reason.len == 0u || says_no_more(item->needs, POSTING_COLUMNS_STATE_NOT_SENT)) return;
    rows_begin(builder, POSTING_SHEETS_SHAPE_REASON);
    rows_text(builder, POSTING_SHEETS_LINE_KEY_ID, core_str_from_cstr("reason"));
    posting_sheets_put_sentence(builder, POSTING_SHEETS_LINE_KEY_TEXT, reason);
}

static void put_reason(rows *builder, const posting_columns_item *item) {
    const core_str_t reason = posting_sheets_or_ask(posting_sheets_told(item->needs, item->state), item);
    const bool is_warned = item->state == POSTING_COLUMNS_STATE_NOT_SURE || item->state == POSTING_COLUMNS_STATE_STILL_ONLINE;
    if (reason.len == 0u || is_warned || says_no_more(item->needs, item->state)) return;
    rows_begin(builder, POSTING_SHEETS_SHAPE_MORE);
    rows_text(builder, POSTING_SHEETS_LINE_KEY_ID, core_str_from_cstr("reason"));
    posting_sheets_put_sentence(builder, POSTING_SHEETS_LINE_KEY_TEXT, reason);
}

static void put_dropped_warning(rows *builder, const posting_columns_item *item, const posting_sheets_source *source, bool has_look) {
    const shown_state_facts facts = posting_sheets_facts_of(source);
    const bool needs_doubt = item->state != POSTING_COLUMNS_STATE_NOT_SURE && (source->dropped_warnings & POSTING_PAGE_DROPPED_DOUBT) != 0u;
    const bool needs_online = item->state != POSTING_COLUMNS_STATE_STILL_ONLINE && !shown_state_old_is_online(item, source->content) &&
                              !shown_state_unwanted_online(item, &facts) && (source->dropped_warnings & POSTING_PAGE_DROPPED_ONLINE) != 0u;
    if (needs_doubt) {
        put_line(builder, POSTING_SHEETS_SHAPE_WARNING, has_look ? "doubt" : "look", core_str_from_cstr(SAID_DOUBT[SHOWN_STATE_DOUBT_POST]));
        has_look = true;
    }
    if (needs_online) {
        put_line(builder, POSTING_SHEETS_SHAPE_WARNING, has_look ? "online" : "look", core_str_from_cstr("The old text is still online."));
    }
}

static void put_warning(rows *builder, const posting_columns_item *item, const posting_sheets_source *source) {
    const char *words = posting_columns_state_long(item->state);
    bool has_look = false;
    const shown_state_facts facts = posting_sheets_facts_of(source);
    if (shown_state_old_is_online(item, source->content)) words = "The old text is still online.";
    else if (item->state == POSTING_COLUMNS_STATE_NOT_SURE) words = SAID_DOUBT[shown_state_doubt_of(item, &facts)];
    else if (shown_state_unwanted_online(item, &facts)) words = posting_columns_state_long(POSTING_COLUMNS_STATE_STILL_ONLINE);
    else if (item->state != POSTING_COLUMNS_STATE_STILL_ONLINE) words = NULL;
    if (words != NULL) {
        put_line(builder, POSTING_SHEETS_SHAPE_WARNING, "look", core_str_from_cstr(words));
        has_look = true;
    }
    put_dropped_warning(builder, item, source, has_look);
}

static bool tells_what_holds(uint16_t shape, uint8_t state) {
    static const uint8_t told[] = {POSTING_COLUMNS_STATE_SENDING, POSTING_COLUMNS_STATE_WAITS_OTHERS, POSTING_COLUMNS_STATE_PLANNED,
                                   POSTING_COLUMNS_STATE_TOO_LONG};
    if (state == POSTING_COLUMNS_STATE_NOT_SURE || shape == POSTING_SHEETS_SHAPE_POST) return false;
    return shape == POSTING_SHEETS_SHAPE_PLANNED || memchr(told, state, sizeof told) != NULL;
}

void posting_sheets_put_channel_line(rows *builder, core_str_t channel, bool show) {
    if (show && channel.len > 0u) put_line(builder, POSTING_SHEETS_SHAPE_CHANNEL, "channel", channel);
}

static void posting_sheets_say_details(rows *builder, uint16_t shape, const posting_columns_waiting *row, const posting_sheets_source *source) {
    const shown_state_facts facts = posting_sheets_facts_of(source);
    const bool wants_warning = shape != POSTING_SHEETS_SHAPE_PLANNED || row->item.state == POSTING_COLUMNS_STATE_NOT_SURE ||
                               shown_state_unwanted_online(&row->item, &facts);
    put_line(builder, POSTING_SHEETS_SHAPE_ABOUT, "about", about_of(source, row));
    if (shape == POSTING_SHEETS_SHAPE_NOT_SENT) {
        put_hint(builder, &row->item, source);
        put_reason_of_not_sent(builder, &row->item);
    }
    if (wants_warning) put_warning(builder, &row->item, source);
    if (shape == POSTING_SHEETS_SHAPE_WAITING) put_reason(builder, &row->item);
    if (tells_what_holds(shape, row->item.state)) put_held(builder, &row->item, source);
}

void posting_sheets_say_row(rows *builder, uint16_t shape, const posting_columns_waiting *row, const posting_sheets_source *source) {
    char room[POSTING_SHEETS_TITLE_BYTES];
    char short_room[SHORT_TITLE_BYTES];
    core_str_t title;
    if (row->item.has_item_id == 0u) return;
    title = posting_sheets_title(source, row->item.title, room);
    if (title.len > 0u) rows_text_masked(builder, POSTING_SHEETS_KEY_HEADING, title, ROWS_MASK_SPACE);
    if (shape != POSTING_SHEETS_SHAPE_POST && title.len > 0u)
        rows_text_masked(builder, POSTING_SHEETS_KEY_TITLE_SHORT, short_title(title, short_room), ROWS_MASK_SPACE);
    if (shape == POSTING_SHEETS_SHAPE_NOT_SENT || (shape == POSTING_SHEETS_SHAPE_POST && posting_sheets_has_a_step(&row->item, source)))
        put_way(builder, POSTING_SHEETS_KEY_WAY, &row->item, source);
    if (shape == POSTING_SHEETS_SHAPE_NOT_SENT) posting_sheets_put_state_row(builder, POSTING_COLUMNS_STATE_NOT_SENT);
    else if (shape != POSTING_SHEETS_SHAPE_PLANNED) posting_sheets_put_state_row(builder, row->item.state);
    posting_sheets_say_details(builder, shape, row, source);
}

void posting_sheets_put_step(rows *builder, const posting_columns_item *item, const posting_sheets_source *source) {
    if (item->has_item_id == 0u || !posting_sheets_has_a_step(item, source)) return;
    rows_begin(builder, POSTING_SHEETS_SHAPE_FACT);
    rows_text(builder, POSTING_SHEETS_FACT_KEY_ID, core_str_from_cstr("step"));
    rows_text(builder, POSTING_SHEETS_FACT_KEY_LABEL, core_str_from_cstr("Next step, through Claude"));
    put_way(builder, POSTING_SHEETS_FACT_KEY_WORDS, item, source);
    put_hint(builder, item, source);
}
