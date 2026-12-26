#include "apps/club/face/looks.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"

enum { POSTS_THING_BYTES = 32 };

static const face_argument posts_list_arguments[] = {{.name = "limit", .least = 1, .most = ROWS_PAGE_ROWS, .kind = FACE_ARGUMENT_NUMBER}};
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
