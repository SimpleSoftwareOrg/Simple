#include "apps/club/face/evening/src/evening_internal.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"

static const rows_field evening_event_cols[] = {
    {.name = "id", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "title", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_TITLE, .kind = ROWS_COLUMN_WORDS},
    {.name = "time_words", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_SPAN, .kind = ROWS_COLUMN_WORDS},
    {.name = "line_up", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_LINE_UP, .kind = ROWS_COLUMN_WORDS},
    {.name = "beginning", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_BEGINNING, .kind = ROWS_COLUMN_WORDS},
    {.name = "dress", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_DRESS, .kind = ROWS_COLUMN_WORDS},
    {.name = "to", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_TO, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "state", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_STATE, .kind = ROWS_COLUMN_STATE,
     .label = "State", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "state_words", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_STATE_WORDS, .kind = ROWS_COLUMN_WORDS},
    {.name = "over", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_OVER, .kind = ROWS_COLUMN_SWITCH},
};

static const rows_table evening_event_table = {
    .columns = evening_event_cols,
    .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT,
    .column_count = sizeof evening_event_cols / sizeof evening_event_cols[0],
};

void evening_emit_events(rows *builder, const evening_events_ask *ask) {
    char room[EVENING_JOINED_BYTES];
    char first_digits[ROWS_DIGITS_BYTES];
    char second_digits[ROWS_DIGITS_BYTES];
    evening_work work = {.builder = builder, .ask = ask, .room = room,
                         .first_digits = first_digits, .second_digits = second_digits};
    rows_data events;
    rows_place place = {0};
    uint32_t position = 0;
    if (builder == NULL || ask == NULL || ask->cal_data == NULL) return;
    if (!evening_open_inner((evening_slot){ask->cal_data, ask->cal_root}, &evening_event_table, &events)) return;
    for (uint32_t index = 0; index < EVENING_EVENT_ROWS_MAX && rows_data_next(&events, &place); index++) {
        if (!evening_bit(ask->event_first_bits, index)) continue;
        evening_emit_one_event(&work, (evening_slot){&events, place}, position);
        position++;
    }
    rows_rest(builder, EVENING_SHAPE_EVENT, ask->cal_rest);
}

const rows_field evening_plan_columns[EVENING_PLAN_COLUMNS] = {
    {.name = "id", .shape = EVENING_SHAPE_NIGHT, .key = EVENING_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "night", .shape = EVENING_SHAPE_NIGHT, .key = EVENING_KEY_NIGHT, .kind = ROWS_COLUMN_DAY,
     .label = "Night", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "day_words", .shape = EVENING_SHAPE_NIGHT, .key = EVENING_KEY_DAY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Day", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "count", .shape = EVENING_SHAPE_NIGHT, .key = EVENING_KEY_COUNT, .kind = ROWS_COLUMN_NUMBER,
     .label = "Events", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN},
    {.name = "earlier", .shape = EVENING_SHAPE_NIGHT, .key = EVENING_KEY_EARLIER, .kind = ROWS_COLUMN_LINK,
     .label = "Night before", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "later", .shape = EVENING_SHAPE_NIGHT, .key = EVENING_KEY_LATER, .kind = ROWS_COLUMN_LINK,
     .label = "Night after", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "earlier_words", .shape = EVENING_SHAPE_NIGHT, .key = EVENING_KEY_EARLIER_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Night before", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "later_words", .shape = EVENING_SHAPE_NIGHT, .key = EVENING_KEY_LATER_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Night after", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = EVENING_SHAPE_CALM, .key = EVENING_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "No event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = EVENING_SHAPE_TROUBLE, .key = EVENING_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = EVENING_SHAPE_TROUBLE, .key = EVENING_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Note", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = EVENING_SHAPE_BEFORE, .key = EVENING_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "to", .shape = EVENING_SHAPE_BEFORE, .key = EVENING_KEY_LINK, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "title", .shape = EVENING_SHAPE_BEFORE_HEAD, .key = EVENING_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "time_words", .shape = EVENING_SHAPE_BEFORE_HEAD, .key = EVENING_KEY_TIME_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Time", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = EVENING_SHAPE_BEFORE_LINE_UP, .key = EVENING_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Line-up", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = EVENING_SHAPE_BEFORE_MINE, .key = EVENING_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = EVENING_SHAPE_BEFORE_MINE, .key = EVENING_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Your work", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = EVENING_SHAPE_EVENT, .key = EVENING_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "to", .shape = EVENING_SHAPE_EVENT, .key = EVENING_KEY_LINK, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "time_words", .shape = EVENING_SHAPE_EVENT_FIRST, .key = EVENING_KEY_TIME_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Time", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "title", .shape = EVENING_SHAPE_EVENT_MORE, .key = EVENING_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "time_words", .shape = EVENING_SHAPE_EVENT_MORE, .key = EVENING_KEY_TIME_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Time", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = EVENING_SHAPE_STATE, .key = EVENING_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Status", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "heading", .shape = EVENING_SHAPE_WORK, .key = EVENING_KEY_HEADING, .kind = ROWS_COLUMN_WORDS,
     .label = "Heading", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = EVENING_SHAPE_WORK_LINE, .key = EVENING_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Your work", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "heading", .shape = EVENING_SHAPE_WORDS, .key = EVENING_KEY_HEADING, .kind = ROWS_COLUMN_WORDS,
     .label = "Heading", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = EVENING_SHAPE_WORDS, .key = EVENING_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Line-up, or about", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "heading", .shape = EVENING_SHAPE_DOOR, .key = EVENING_KEY_HEADING, .kind = ROWS_COLUMN_WORDS,
     .label = "Heading", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "name", .shape = EVENING_SHAPE_TICKET, .key = EVENING_KEY_NAME, .kind = ROWS_COLUMN_WORDS,
     .label = "Ticket", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "price_words", .shape = EVENING_SHAPE_TICKET, .key = EVENING_KEY_PRICE, .kind = ROWS_COLUMN_WORDS,
     .label = "Price", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = EVENING_SHAPE_DRESS, .key = EVENING_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Dress code", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = EVENING_SHAPE_WAY, .key = EVENING_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "to", .shape = EVENING_SHAPE_WAY, .key = EVENING_KEY_LINK, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
};

const rows_list evening_plan_lists[EVENING_PLAN_LISTS] = {
    {.name = "calm", .shape = EVENING_SHAPE_CALM, .parent = EVENING_SHAPE_NIGHT},
    {.name = "troubles", .shape = EVENING_SHAPE_TROUBLE, .parent = EVENING_SHAPE_NIGHT},
    {.name = "before", .shape = EVENING_SHAPE_BEFORE, .parent = EVENING_SHAPE_NIGHT},
    {.name = "head", .shape = EVENING_SHAPE_BEFORE_HEAD, .parent = EVENING_SHAPE_BEFORE},
    {.name = "djs", .shape = EVENING_SHAPE_BEFORE_LINE_UP, .parent = EVENING_SHAPE_BEFORE},
    {.name = "before_mine", .shape = EVENING_SHAPE_BEFORE_MINE, .parent = EVENING_SHAPE_BEFORE},
    {.name = "events", .shape = EVENING_SHAPE_EVENT, .parent = EVENING_SHAPE_NIGHT},
    {.name = "head_first", .shape = EVENING_SHAPE_EVENT_FIRST, .parent = EVENING_SHAPE_EVENT},
    {.name = "head_more", .shape = EVENING_SHAPE_EVENT_MORE, .parent = EVENING_SHAPE_EVENT},
    {.name = "state_rows", .shape = EVENING_SHAPE_STATE, .parent = EVENING_SHAPE_EVENT},
    {.name = "work", .shape = EVENING_SHAPE_WORK, .parent = EVENING_SHAPE_EVENT},
    {.name = "mine", .shape = EVENING_SHAPE_WORK_LINE, .parent = EVENING_SHAPE_WORK},
    {.name = "words", .shape = EVENING_SHAPE_WORDS, .parent = EVENING_SHAPE_EVENT},
    {.name = "door", .shape = EVENING_SHAPE_DOOR, .parent = EVENING_SHAPE_EVENT},
    {.name = "tickets", .shape = EVENING_SHAPE_TICKET, .parent = EVENING_SHAPE_DOOR},
    {.name = "dress", .shape = EVENING_SHAPE_DRESS, .parent = EVENING_SHAPE_DOOR},
    {.name = "ways", .shape = EVENING_SHAPE_WAY, .parent = EVENING_SHAPE_NIGHT},
};

const rows_table evening_plan_table = {
    .columns = evening_plan_columns,
    .lists = evening_plan_lists,
    .shape = EVENING_SHAPE_NIGHT,
    .column_count = EVENING_PLAN_COLUMNS,
    .list_count = EVENING_PLAN_LISTS,
};
