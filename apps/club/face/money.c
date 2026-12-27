#include "apps/club/face/looks.h"
#include "systems/money/money/view_money/view_money_night_sheet.h"

static const face_argument money_night_arguments[] = {{.name = "night", .kind = FACE_ARGUMENT_NIGHT, .required = true}};

const face_look club_look_money_night = {
    .read = "money.night",
    .thing = &view_money_sheet_night_table,
    .arguments = money_night_arguments,
    .argument_count = 1,
    .way = FACE_COLLECT,
    .class = FACE_QUIET,
};
