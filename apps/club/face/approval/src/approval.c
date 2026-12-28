#include "apps/club/face/approval/approval.h"

#include "lib/base/core/buf.h"
#include "lib/base/core/parse.h"
#include "lib/view/face/face_words.h"
#include "lib/view/screenblock/screenblock_drawn.h"
#include "lib/view/words/words.h"
#include "systems/posting/editorial/yes_sheet/yes_sheet.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum {
    FACE_APPROVAL_SHAPE_CARD = 1,
    FACE_APPROVAL_SHAPE_WHO = 2,
    FACE_APPROVAL_SHAPE_WHY = 3,
    FACE_APPROVAL_KEY_ID = 1,
    FACE_APPROVAL_KEY_YES_WORDS = 2,
    FACE_APPROVAL_KEY_TEXT = 1,
    FACE_APPROVAL_WHO_BYTES = 160
};

static const rows_field face_approval_columns[] = {
    {.name = "id", .shape = FACE_APPROVAL_SHAPE_CARD, .key = FACE_APPROVAL_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .label = "Number"},
    {.name = "yes_words", .shape = FACE_APPROVAL_SHAPE_CARD, .key = FACE_APPROVAL_KEY_YES_WORDS, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Approval"},
    {.name = "text", .shape = FACE_APPROVAL_SHAPE_WHO, .key = FACE_APPROVAL_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Who"},
    {.name = "text", .shape = FACE_APPROVAL_SHAPE_WHY, .key = FACE_APPROVAL_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .whole = 1u, .label = "Why"},
};

static const rows_list face_approval_lists[] = {
    {.name = "who", .shape = FACE_APPROVAL_SHAPE_WHO, .parent = FACE_APPROVAL_SHAPE_CARD},
    {.name = "why", .shape = FACE_APPROVAL_SHAPE_WHY, .parent = FACE_APPROVAL_SHAPE_CARD},
};

const rows_table face_approval_table = {
    .columns = face_approval_columns,
    .lists = face_approval_lists,
    .shape = FACE_APPROVAL_SHAPE_CARD,
    .column_count = sizeof face_approval_columns / sizeof face_approval_columns[0],
    .list_count = sizeof face_approval_lists / sizeof face_approval_lists[0],
};

typedef struct face_approval_parts {
    core_str_t yes_words;
    core_str_t person;
    core_str_t why_text;
    int64_t moment;
    bool has_moment;
    bool has_person;
    uint8_t reserved[6];
} face_approval_parts;

static bool face_approval_parse_signed(core_str_t text, int64_t *out) {
    uint64_t magnitude = 0;
    size_t start = 0;
    bool negative = false;
    if (text.ptr == NULL || text.len == 0u) return false;
    if (text.ptr[0] == '-') {
        negative = true;
        start = 1u;
    }
    if (start >= text.len || !core_parse_u64((core_str_t){text.ptr + start, text.len - start}, &magnitude)) return false;
    if (negative) {
        if (magnitude > (uint64_t)INT64_MAX + 1u) return false;
        *out = magnitude == (uint64_t)INT64_MAX + 1u ? INT64_MIN : -(int64_t)magnitude;
        return true;
    }
    if (magnitude > (uint64_t)INT64_MAX) return false;
    *out = (int64_t)magnitude;
    return true;
}

static void face_approval_read_words(const rows_data *source, rows_place row, face_approval_parts *parts,
                                     char digits[ROWS_DIGITS_BYTES]) {
    const core_str_t yes = rows_data_text(source, row, core_str_from_cstr("yes"), digits);
    const core_str_t words = rows_data_text(source, row, core_str_from_cstr("yes_words"), digits);
    parts->yes_words = words.ptr != NULL && words.len > 0u ? words : yes_sheet_words_of(yes);
}

static void face_approval_read_parts(const rows_data *source, rows_place row, face_approval_parts *parts,
                                     char digits[ROWS_DIGITS_BYTES]) {
    const core_str_t moment_text = rows_data_text(source, row, core_str_from_cstr("at"), digits);
    const core_str_t why_text = rows_data_text(source, row, core_str_from_cstr("why"), digits);
    face_approval_read_words(source, row, parts, digits);
    parts->person = rows_data_text(source, row, core_str_from_cstr("person"), digits);
    parts->has_person = parts->person.ptr != NULL && parts->person.len > 0u;
    if (moment_text.ptr != NULL && moment_text.len > 0u) parts->has_moment = face_approval_parse_signed(moment_text, &parts->moment);
    parts->why_text = why_text.ptr != NULL && why_text.len > 0u ? why_text : (core_str_t){0};
}

static core_str_t face_approval_when(const face_approval_parts *parts, const screenblock_joining *joining,
                                     char room[FACE_APPROVAL_WHO_BYTES]) {
    face_words words = {.today = words_shown_day(joining->now_utc, VENUE_CALENDAR_UTC_OFFSET_S),
                        .base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S};
    const core_str_t moment = parts->has_moment ? face_words_moment(&words, parts->moment) : (core_str_t){0};
    core_buf_t buffer;
    if (!core_buf_init(&buffer, room, FACE_APPROVAL_WHO_BYTES)) return (core_str_t){0};
    if (parts->has_person) core_buf_put_str(&buffer, parts->person);
    if (parts->has_person && moment.len > 0u) core_buf_put_str(&buffer, core_str_from_cstr(", "));
    if (moment.len > 0u) core_buf_put_str(&buffer, moment);
    return core_buf_overflow(&buffer) ? (core_str_t){0} : core_buf_str(&buffer);
}

static void face_approval_put(rows *builder, const face_approval_parts *parts, const screenblock_joining *joining) {
    char room[FACE_APPROVAL_WHO_BYTES];
    const core_str_t who = face_approval_when(parts, joining, room);
    rows_begin(builder, FACE_APPROVAL_SHAPE_CARD);
    rows_text(builder, FACE_APPROVAL_KEY_ID, core_str_from_cstr("approval"));
    rows_text(builder, FACE_APPROVAL_KEY_YES_WORDS, parts->yes_words);
    if (who.len > 0u) {
        rows_begin(builder, FACE_APPROVAL_SHAPE_WHO);
        rows_text(builder, FACE_APPROVAL_KEY_TEXT, who);
    }
    if (parts->why_text.len > 0u) {
        rows_begin(builder, FACE_APPROVAL_SHAPE_WHY);
        rows_text(builder, FACE_APPROVAL_KEY_TEXT, parts->why_text);
    }
}

void face_approval_fill(rows *builder, const void *subject) {
    const screenblock_joining *joining = subject;
    face_approval_parts parts = {0};
    char digits[ROWS_DIGITS_BYTES];
    rows_place row = {0};
    if (builder == NULL || joining == NULL || !joining->read[0] || joining->sources[0].table == NULL) return;
    if (!rows_data_next(&joining->sources[0], &row)) return;
    face_approval_read_parts(&joining->sources[0], row, &parts, digits);
    face_approval_put(builder, &parts, joining);
}
