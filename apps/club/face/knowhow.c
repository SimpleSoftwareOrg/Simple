#include "apps/club/face/looks.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { KNOWHOW_THING_BYTES = 32 };

static const face_argument knowhow_list_arguments[] = {{.name = "to_read", .least = 0, .most = 2, .kind = FACE_ARGUMENT_NUMBER}};
static const face_argument knowhow_get_arguments[] = {
    {.name = "article", .byte_limit = KNOWHOW_THING_BYTES, .kind = FACE_ARGUMENT_PICK, .required = true}};

const face_look club_look_knowhow_list = {
    .read = "knowhow.list",
    .thing = &knowhow_keep_page_table,
    .arguments = knowhow_list_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};

const face_look club_look_knowhow_get = {
    .read = "knowhow.get",
    .thing = &knowhow_keep_article_table,
    .arguments = knowhow_get_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};
