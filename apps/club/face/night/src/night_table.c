#include "apps/club/face/night/src/night_internal.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum {
    NIGHT_TABLE_COLUMNS = 50,
    NIGHT_PLAN_COLUMNS = 53,
    NIGHT_TABLE_LISTS = 21,
    NIGHT_PLAN_LISTS = 22,
    NIGHT_CAL_ROOT_COLUMNS = 10,
    NIGHT_CAL_CALM_COLUMNS = 1,
    NIGHT_CAL_EVENT_COLUMNS = 11,
    NIGHT_CAL_TICKET_COLUMNS = 3,
    NIGHT_CAL_NOTE_COLUMNS = 1,
    NIGHT_SHIFT_COLUMNS = 6,
    NIGHT_SHIFT_NOTE_COLUMNS = 1
};

static const rows_field night_table_columns[NIGHT_PLAN_COLUMNS] = {
    {.name = "id", .shape = NIGHT_SHAPE_NIGHT, .key = NIGHT_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "night", .shape = NIGHT_SHAPE_NIGHT, .key = NIGHT_KEY_NIGHT, .kind = ROWS_COLUMN_DAY,
     .label = "Night", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "day_words", .shape = NIGHT_SHAPE_NIGHT, .key = NIGHT_KEY_DAY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Day", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "count", .shape = NIGHT_SHAPE_NIGHT, .key = NIGHT_KEY_COUNT, .kind = ROWS_COLUMN_NUMBER,
     .label = "Events", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN},
    {.name = "earlier", .shape = NIGHT_SHAPE_NIGHT, .key = NIGHT_KEY_EARLIER, .kind = ROWS_COLUMN_LINK,
     .label = "Night before", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "later", .shape = NIGHT_SHAPE_NIGHT, .key = NIGHT_KEY_LATER, .kind = ROWS_COLUMN_LINK,
     .label = "Night after", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "earlier_words", .shape = NIGHT_SHAPE_NIGHT, .key = NIGHT_KEY_EARLIER_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Night before", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "later_words", .shape = NIGHT_SHAPE_NIGHT, .key = NIGHT_KEY_LATER_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Night after", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = NIGHT_SHAPE_CALM, .key = NIGHT_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "No event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = NIGHT_SHAPE_TROUBLE, .key = NIGHT_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = NIGHT_SHAPE_TROUBLE, .key = NIGHT_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Note", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = NIGHT_SHAPE_BEFORE, .key = NIGHT_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "title", .shape = NIGHT_SHAPE_BEFORE, .key = NIGHT_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "time_words", .shape = NIGHT_SHAPE_BEFORE, .key = NIGHT_KEY_TIME_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Time", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "title", .shape = NIGHT_SHAPE_BEFORE_HEAD, .key = NIGHT_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "time_words", .shape = NIGHT_SHAPE_BEFORE_HEAD, .key = NIGHT_KEY_TIME_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Time", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = NIGHT_SHAPE_BEFORE_LINE_UP, .key = NIGHT_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Line-up", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "to", .shape = NIGHT_SHAPE_BEFORE, .key = NIGHT_KEY_LINK, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "id", .shape = NIGHT_SHAPE_BEFORE_MINE, .key = NIGHT_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = NIGHT_SHAPE_BEFORE_MINE, .key = NIGHT_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Your work", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = NIGHT_SHAPE_EVENT, .key = NIGHT_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "title", .shape = NIGHT_SHAPE_EVENT, .key = NIGHT_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "time_words", .shape = NIGHT_SHAPE_EVENT, .key = NIGHT_KEY_TIME_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Time", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "title", .shape = NIGHT_SHAPE_EVENT_HEAD, .key = NIGHT_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "time_words", .shape = NIGHT_SHAPE_EVENT_HEAD, .key = NIGHT_KEY_TIME_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Time", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = NIGHT_SHAPE_FACT, .key = NIGHT_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "About", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = NIGHT_SHAPE_LINE_UP_MISS, .key = NIGHT_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Line-up", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = NIGHT_SHAPE_BEGINNING, .key = NIGHT_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "About", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "to", .shape = NIGHT_SHAPE_EVENT, .key = NIGHT_KEY_LINK, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "id", .shape = NIGHT_SHAPE_TICKET, .key = NIGHT_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "name", .shape = NIGHT_SHAPE_TICKET, .key = NIGHT_KEY_NAME, .kind = ROWS_COLUMN_WORDS,
     .label = "Ticket", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "price_words", .shape = NIGHT_SHAPE_TICKET, .key = NIGHT_KEY_PRICE_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Price", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = NIGHT_SHAPE_NOTE, .key = NIGHT_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Note", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = NIGHT_SHAPE_STATE, .key = NIGHT_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Status", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = NIGHT_SHAPE_MINE, .key = NIGHT_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = NIGHT_SHAPE_MINE, .key = NIGHT_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Your work", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = NIGHT_SHAPE_MINE_NOTE, .key = NIGHT_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Note", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = NIGHT_SHAPE_WAY, .key = NIGHT_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "to", .shape = NIGHT_SHAPE_WAY, .key = NIGHT_KEY_LINK, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "id", .shape = NIGHT_SHAPE_LEAD, .key = NIGHT_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = NIGHT_SHAPE_LEAD_OPEN, .key = NIGHT_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "when", .shape = NIGHT_SHAPE_LEAD_OPEN, .key = NIGHT_KEY_WHEN, .kind = ROWS_COLUMN_WORDS,
     .label = "When", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "title", .shape = NIGHT_SHAPE_LEAD_OPEN, .key = NIGHT_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "opens", .shape = NIGHT_SHAPE_LEAD_OPEN, .key = NIGHT_KEY_OPENS, .kind = ROWS_COLUMN_WORDS,
     .label = "Opens", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "to", .shape = NIGHT_SHAPE_LEAD_OPEN, .key = NIGHT_KEY_LINK, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "id", .shape = NIGHT_SHAPE_LEAD_PLAIN, .key = NIGHT_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "when", .shape = NIGHT_SHAPE_LEAD_PLAIN, .key = NIGHT_KEY_WHEN, .kind = ROWS_COLUMN_WORDS,
     .label = "When", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "title", .shape = NIGHT_SHAPE_LEAD_PLAIN, .key = NIGHT_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "opens", .shape = NIGHT_SHAPE_LEAD_PLAIN, .key = NIGHT_KEY_OPENS, .kind = ROWS_COLUMN_WORDS,
     .label = "Opens", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = NIGHT_SHAPE_LEAD_LINE, .key = NIGHT_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "About", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = NIGHT_SHAPE_SIDE, .key = NIGHT_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "to", .shape = NIGHT_SHAPE_SIDE, .key = NIGHT_KEY_LINK, .kind = ROWS_COLUMN_LINK,
     .label = "Night", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "text", .shape = NIGHT_SHAPE_SIDE, .key = NIGHT_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Day", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
};

static const rows_list night_table_lists[NIGHT_PLAN_LISTS] = {
    {.name = "calm", .shape = NIGHT_SHAPE_CALM, .parent = NIGHT_SHAPE_NIGHT},
    {.name = "troubles", .shape = NIGHT_SHAPE_TROUBLE, .parent = NIGHT_SHAPE_NIGHT},
    {.name = "before", .shape = NIGHT_SHAPE_BEFORE, .parent = NIGHT_SHAPE_NIGHT},
    {.name = "head", .shape = NIGHT_SHAPE_BEFORE_HEAD, .parent = NIGHT_SHAPE_BEFORE},
    {.name = "djs", .shape = NIGHT_SHAPE_BEFORE_LINE_UP, .parent = NIGHT_SHAPE_BEFORE},
    {.name = "before_mine", .shape = NIGHT_SHAPE_BEFORE_MINE, .parent = NIGHT_SHAPE_BEFORE},
    {.name = "events", .shape = NIGHT_SHAPE_EVENT, .parent = NIGHT_SHAPE_NIGHT},
    {.name = "head", .shape = NIGHT_SHAPE_EVENT_HEAD, .parent = NIGHT_SHAPE_EVENT},
    {.name = "facts", .shape = NIGHT_SHAPE_FACT, .parent = NIGHT_SHAPE_EVENT},
    {.name = "miss", .shape = NIGHT_SHAPE_LINE_UP_MISS, .parent = NIGHT_SHAPE_EVENT},
    {.name = "about", .shape = NIGHT_SHAPE_BEGINNING, .parent = NIGHT_SHAPE_EVENT},
    {.name = "tickets", .shape = NIGHT_SHAPE_TICKET, .parent = NIGHT_SHAPE_EVENT},
    {.name = "notes", .shape = NIGHT_SHAPE_NOTE, .parent = NIGHT_SHAPE_EVENT},
    {.name = "state_rows", .shape = NIGHT_SHAPE_STATE, .parent = NIGHT_SHAPE_EVENT},
    {.name = "mine", .shape = NIGHT_SHAPE_MINE, .parent = NIGHT_SHAPE_EVENT},
    {.name = "mine_notes", .shape = NIGHT_SHAPE_MINE_NOTE, .parent = NIGHT_SHAPE_EVENT},
    {.name = "ways", .shape = NIGHT_SHAPE_WAY, .parent = NIGHT_SHAPE_NIGHT},
    {.name = "lead", .shape = NIGHT_SHAPE_LEAD, .parent = NIGHT_SHAPE_NIGHT},
    {.name = "open_rows", .shape = NIGHT_SHAPE_LEAD_OPEN, .parent = NIGHT_SHAPE_LEAD},
    {.name = "plain", .shape = NIGHT_SHAPE_LEAD_PLAIN, .parent = NIGHT_SHAPE_LEAD},
    {.name = "lines", .shape = NIGHT_SHAPE_LEAD_LINE, .parent = NIGHT_SHAPE_LEAD},
    {.name = "sides", .shape = NIGHT_SHAPE_SIDE, .parent = NIGHT_SHAPE_NIGHT},
};

const rows_table night_table = {
    .columns = night_table_columns,
    .lists = night_table_lists,
    .shape = NIGHT_SHAPE_NIGHT,
    .column_count = NIGHT_TABLE_COLUMNS,
    .list_count = NIGHT_TABLE_LISTS,
};

const rows_table night_plan_table = {
    .columns = night_table_columns,
    .lists = night_table_lists,
    .shape = NIGHT_SHAPE_NIGHT,
    .column_count = NIGHT_PLAN_COLUMNS,
    .list_count = NIGHT_PLAN_LISTS,
};

static const rows_field night_cal_root_columns[NIGHT_CAL_ROOT_COLUMNS] = {
    {.name = "id", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "night", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_NIGHT, .kind = ROWS_COLUMN_DAY,
     .label = "Night", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "day_words", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_DAY_WORDS,
     .kind = ROWS_COLUMN_WORDS},
    {.name = "count", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_COUNT, .kind = ROWS_COLUMN_NUMBER,
     .label = "Events", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN},
    {.name = "earlier", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_EARLIER, .kind = ROWS_COLUMN_LINK,
     .label = "Night before", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "later", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_LATER, .kind = ROWS_COLUMN_LINK,
     .label = "Night after", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "earlier_words", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_EARLIER_WORDS,
     .kind = ROWS_COLUMN_WORDS},
    {.name = "later_words", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_LATER_WORDS,
     .kind = ROWS_COLUMN_WORDS},
    {.name = "found_earlier", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_FOUND_EARLIER, .kind = ROWS_COLUMN_LINK,
     .label = "Night before", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "found_later", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_FOUND_LATER, .kind = ROWS_COLUMN_LINK,
     .label = "Night after", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .thing = "night"},
};

const rows_table night_cal_root_table = {
    .columns = night_cal_root_columns,
    .shape = CALENDAR_VIEW_SHAPE_NIGHT,
    .column_count = NIGHT_CAL_ROOT_COLUMNS,
};

static const rows_field night_cal_calm_columns[NIGHT_CAL_CALM_COLUMNS] = {
    {.name = "text", .shape = CALENDAR_VIEW_SHAPE_NIGHT_CALM, .key = CALENDAR_VIEW_KEY_TEXT, .kind = ROWS_COLUMN_WORDS},
};

const rows_table night_cal_calm_table = {
    .columns = night_cal_calm_columns,
    .shape = CALENDAR_VIEW_SHAPE_NIGHT_CALM,
    .column_count = NIGHT_CAL_CALM_COLUMNS,
};

static const rows_field night_cal_event_columns[NIGHT_CAL_EVENT_COLUMNS] = {
    {.name = "id", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "title", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_TITLE,
     .kind = ROWS_COLUMN_WORDS},
    {.name = "time_words", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_SPAN,
     .kind = ROWS_COLUMN_WORDS},
    {.name = "line_up", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_LINE_UP,
     .kind = ROWS_COLUMN_WORDS},
    {.name = "beginning", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_BEGINNING,
     .kind = ROWS_COLUMN_WORDS},
    {.name = "dress", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_DRESS,
     .kind = ROWS_COLUMN_WORDS},
    {.name = "to", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_TO, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "state", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_STATE, .kind = ROWS_COLUMN_STATE,
     .label = "State", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "state_words", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_STATE_WORDS,
     .kind = ROWS_COLUMN_WORDS},
    {.name = "over", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_OVER, .kind = ROWS_COLUMN_SWITCH},
    {.name = "start", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_START, .kind = ROWS_COLUMN_CLOCK,
     .label = "From", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN},
};

const rows_table night_cal_event_table = {
    .columns = night_cal_event_columns,
    .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT,
    .column_count = NIGHT_CAL_EVENT_COLUMNS,
};

static const rows_field night_cal_ticket_columns[NIGHT_CAL_TICKET_COLUMNS] = {
    {.name = "id", .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET, .key = CALENDAR_VIEW_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "name", .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET, .key = CALENDAR_VIEW_KEY_NAME,
     .kind = ROWS_COLUMN_WORDS},
    {.name = "price_words", .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET, .key = CALENDAR_VIEW_KEY_PRICE_WORDS,
     .kind = ROWS_COLUMN_WORDS},
};

const rows_table night_cal_ticket_table = {
    .columns = night_cal_ticket_columns,
    .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET,
    .column_count = NIGHT_CAL_TICKET_COLUMNS,
};

static const rows_field night_cal_note_columns[NIGHT_CAL_NOTE_COLUMNS] = {
    {.name = "text", .shape = CALENDAR_VIEW_SHAPE_NIGHT_NOTE, .key = CALENDAR_VIEW_KEY_TEXT, .kind = ROWS_COLUMN_WORDS},
};

const rows_table night_cal_note_table = {
    .columns = night_cal_note_columns,
    .shape = CALENDAR_VIEW_SHAPE_NIGHT_NOTE,
    .column_count = NIGHT_CAL_NOTE_COLUMNS,
};

static const rows_field night_shift_columns[NIGHT_SHIFT_COLUMNS] = {
    {.name = "id", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "event", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_EVENT, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "title", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_TITLE, .kind = ROWS_COLUMN_WORDS},
    {.name = "state", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_STATE, .kind = ROWS_COLUMN_STATE,
     .label = "State", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "work_words", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_WORK_WORDS,
     .kind = ROWS_COLUMN_WORDS},
    {.name = "night", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_NIGHT, .kind = ROWS_COLUMN_DAY,
     .label = "Night", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
};

const rows_table night_shift_table = {
    .columns = night_shift_columns,
    .shape = VIEW_SHIFTS_SHAPE_MINE,
    .column_count = NIGHT_SHIFT_COLUMNS,
};

static const rows_field night_shift_note_columns[NIGHT_SHIFT_NOTE_COLUMNS] = {
    {.name = "text", .shape = VIEW_SHIFTS_SHAPE_MINE_NOTE, .key = VIEW_SHIFTS_KEY_NOTE_TEXT, .kind = ROWS_COLUMN_WORDS},
};

const rows_table night_shift_note_table = {
    .columns = night_shift_note_columns,
    .shape = VIEW_SHIFTS_SHAPE_MINE_NOTE,
    .column_count = NIGHT_SHIFT_NOTE_COLUMNS,
};
