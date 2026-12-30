#include "systems/posting/editorial/yes_sheet/yes_sheet.h"

#include "systems/posting/editorial/posting_shapes/posting_shapes.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

static const char YES_SHEET_WHY[] = "changed earlier_online rejected taken_back event_changed event_removed event_cancelled "
                                    "rule_changed channel_disabled edited not_covered old_form event_hidden event_over event_moved "
                                    "button_changed button_unusable content_changed only_a_change picture_unusable too_many_pictures "
                                    "no_route setting_changed no_brand no_event_room event_unknown unclear event_begun no_number "
                                    "no_text old_online old_came";

static const rows_field yes_sheet_columns[] = {
    {.name = "id", .shape = POSTING_SHEETS_SHAPE_APPROVAL, .key = POSTING_SHEETS_APPROVAL_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number", .fact = "Its number"},
    {.name = "yes", .shape = POSTING_SHEETS_SHAPE_APPROVAL, .key = POSTING_SHEETS_APPROVAL_KEY_YES, .kind = ROWS_COLUMN_STATE,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Yes",
     .fact = "Whether the yes for the text counts, no longer counts, or was never given", .states = "counts ended none"},
    {.name = "person", .shape = POSTING_SHEETS_SHAPE_APPROVAL, .key = POSTING_SHEETS_APPROVAL_KEY_PERSON, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Person", .fact = "The name of the person who said yes"},
    {.name = "person_gone", .shape = POSTING_SHEETS_SHAPE_APPROVAL, .key = POSTING_SHEETS_APPROVAL_KEY_PERSON_GONE, .kind = ROWS_COLUMN_SWITCH,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "No longer in the team",
     .fact = "Whether that person is no longer in the team list"},
    {.name = "yes_at", .shape = POSTING_SHEETS_SHAPE_APPROVAL, .key = POSTING_SHEETS_APPROVAL_KEY_YES_AT, .kind = ROWS_COLUMN_MOMENT,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "When", .fact = "When the yes was given"},
    {.name = "other_year", .shape = POSTING_SHEETS_SHAPE_APPROVAL, .key = POSTING_SHEETS_APPROVAL_KEY_OTHER_YEAR, .kind = ROWS_COLUMN_SWITCH,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Other year", .fact = "Whether yes_at is in another year than today"},
    {.name = "why", .shape = POSTING_SHEETS_SHAPE_APPROVAL, .key = POSTING_SHEETS_APPROVAL_KEY_WHY, .kind = ROWS_COLUMN_STATE,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Why", .fact = "What ended the yes, or that an earlier text may be online",
     .states = YES_SHEET_WHY},
};

const rows_table yes_sheet_table = {
    .columns = yes_sheet_columns,
    .shape = POSTING_SHEETS_SHAPE_APPROVAL,
    .column_count = sizeof yes_sheet_columns / sizeof yes_sheet_columns[0],
};

bool yes_sheet_parse_id(core_str_t text, uint8_t out[EDITORIAL_ID_BYTES]) {
    return posting_values_parse_hex_id(text, out);
}

static void yes_sheet_fill(rows *builder, const void *subject) {
    yes_rows_put(builder, subject);
}

bool yes_sheet_collect(const yes_rows_ask *ask, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    const rows_reply reply = {.fill = yes_sheet_fill, .subject = ask};
    if (ask == NULL) return false;
    return rows_collect(&reply, place, capacity, bytes);
}
