#include "apps/club/face/keycard/keycard.h"
#include "apps/club/face/looks.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/posting/editorial/yes_sheet/yes_sheet.h"

enum { POSTS_THING_BYTES = 32, POSTS_COUNT_COLUMNS = 3 };

static const rows_field posts_waiting_count_columns[POSTS_COUNT_COLUMNS] = {
    {.name = "id", .shape = POSTING_WAITING_COUNT_SHAPE, .key = POSTING_WAITING_COUNT_KEY_ID, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .fact = "The one row of this read"},
    {.name = "count", .shape = POSTING_WAITING_COUNT_SHAPE, .key = POSTING_WAITING_COUNT_KEY_COUNT, .kind = ROWS_COLUMN_NUMBER,
     .label = "Count", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .fact = "Posts that wait for the yes of this person"},
    {.name = "text", .shape = POSTING_WAITING_COUNT_SHAPE, .key = POSTING_WAITING_COUNT_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Waiting", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
};

const rows_table posting_waiting_count_table = {
    .columns = posts_waiting_count_columns,
    .shape = POSTING_WAITING_COUNT_SHAPE,
    .column_count = POSTS_COUNT_COLUMNS,
};

static const face_argument posts_list_arguments[] = {{.name = "limit", .least = 1, .most = ROWS_PAGE_ROWS, .kind = FACE_ARGUMENT_NUMBER}};
static const face_argument posts_keys_arguments[] = {{.name = "show", .least = KEYCARD_SHOW_WRONG, .most = KEYCARD_SHOW_NOW, .kind = FACE_ARGUMENT_NUMBER}};
static const face_argument posts_one_arguments[] = {{.name = "post", .byte_limit = POSTS_THING_BYTES, .kind = FACE_ARGUMENT_PICK, .required = true}};

const face_look club_look_posting_not_sent_posts = {
    .read = "posting.not_sent_posts",
    .thing = &posting_sheets_not_sent_table,
    .arguments = posts_list_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_posting_waiting_posts = {
    .read = "posting.waiting_posts",
    .thing = &posting_sheets_waiting_table,
    .arguments = posts_list_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_posting_waiting_count = {
    .read = "posting.waiting_count",
    .thing = &posting_waiting_count_table,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_posting_key_store = {
    .read = "posting.key_store",
    .thing = &keycard_table,
    .arguments = posts_keys_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_posting_planned_posts = {
    .read = "posting.planned_posts",
    .thing = &posting_sheets_planned_table,
    .arguments = posts_list_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_posting_one_post = {
    .read = "posting.one_post",
    .thing = &posting_sheets_post_table,
    .arguments = posts_one_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_posting_one_yes = {
    .read = "posting.one_yes",
    .thing = &yes_sheet_table,
    .arguments = posts_one_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};
